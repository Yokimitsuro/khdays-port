// The game's own places of a room drawn as a KINGDOM HEARTS II map, moved onto the map (kh2_placements.h,
// docs/KH2_MAP_ROOMS.md).
#include "kh2_placements.h"
#include "kh2_collision.h"

#include "khdays/assets/days_step_places.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

extern "C" {
#include "../core/game_memory.h"
#include "../core/rom.h"
#include "../core/session_log.h"
#include "kh2_collision_cast.h"
#include "kh2_maps_switch.h"
int khdays_room_slot(int room);         // rooms/slots.c
KhdaysRef GetTrackEntryBase(int index); // a slot's ModelGroup (gEntityMgr + 4 + index * 8)
int Ov022_GetEntryField66(int peer);    // a player's slot
int QueryActiveStateOrDelegate(void);   // the local player
int khdays_overlay_loaded(int id);      // core/overlays.c
}

namespace khdays::kh2_placements {
namespace {

namespace days = khdays::assets::days;

// data_ov002_0207f0a4: the worlds in Ov002_LoadWorldLinkResources's order (studio command_meanings.cpp world_code)
constexpr const char *kWorlds[] = {"tt", "aw", "he", "al", "eh", "nm", "hb", "zz", "pp", "bb", "tw", "pi"};
constexpr int kRooms = 64; // more than any world holds, its added rooms too
constexpr int kSlots = 8;  // gEntityMgr's model groups

std::mutex lock;
using Move = std::shared_ptr<const days::RoomMove>;
std::map<std::string, std::map<int, Move>> fits; // by world code, room index
int world_held = -1;

constexpr int kBattleOverlay = 22; // ov022: the players' actors

// The local player's slot; slot 0 before the battle overlay is loaded (a mission's opening steps place the players
// then, and its data is another overlay's: QueryActiveStateOrDelegate reads garbage)
int local_slot()
{
    if (khdays_overlay_loaded(kBattleOverlay) == 0)
        return 0;
    return Ov022_GetEntryField66(QueryActiveStateOrDelegate());
}

// How what slot `slot` holds is moved: known by its collision (rooms/kh2_collision.cpp), so a scene's stage is too
Move slot_fit(int slot)
{
    if (slot < 0 || slot >= kSlots)
        return nullptr;
    return khdays::kh2_collision::held_move(GetTrackEntryBase(slot));
}

// How room `room` of the world held is moved: the slot it is loaded in, else the world's table; of `world`'s table
// alone when given (the world the field's mission loads)
Move room_fit(int room, int world = -1)
{
    if (room < 0)
        return nullptr;
    if (world < 0) {
        if (Move m = slot_fit(khdays_room_slot(room)))
            return m;
    }
    // the world's table: the held world's as its archive was served, a world still to load's as it will be
    if (world < 0 ? !khdays_kh2_maps_live() : !khdays_kh2_maps_wanted())
        return nullptr;
    if (world < 0)
        world = world_held;
    if (world < 0 || world >= static_cast<int>(std::size(kWorlds)))
        return nullptr;
    std::lock_guard<std::mutex> hold(lock);
    const auto w = fits.find(kWorlds[world]);
    if (w == fits.end())
        return nullptr;
    const auto r = w->second.find(room);
    return r == w->second.end() ? nullptr : r->second;
}

std::array<double, 3> units(const int *xyz)
{
    return {xyz[0] / 4096.0, xyz[1] / 4096.0, xyz[2] / 4096.0};
}

void store(const std::array<double, 3> &p, int *xyz)
{
    for (std::size_t k = 0; k < 3; ++k)
        xyz[k] = static_cast<int>(std::lround(p[k] * 4096.0));
}

// a point moved, its height over the ground kept; what its height gained beyond the fit's (for heights given alone)
double place(const days::RoomMove &m, int *xyz)
{
    const auto at = units(xyz);
    const auto p = m.apply(at);
    const double rise = p[1] - m.apply_flat(at)[1];
    store(p, xyz);
    return rise;
}

int turned_degrees(const days::RoomMove &m, int degrees, double x, double z)
{
    // a heading of the game's (0 faces -z, -90 +x: func_02020400(deg << 16, 360)) turns with the room there
    return static_cast<int>(std::lround(degrees + m.turn_at(x, z) * 180.0 / 3.14159265358979323846));
}

// --- the steps that put something at a point (Game_RunActionScript's operand slots: {s16 mode, s16 sel, s32 value},
// mode 1 an integer, 0x10 a 20.12, 0 none; ScriptVm_ReadOperandFx32 takes either as a coordinate) ---

using FrameBy = days::StepFrame;
using StepLayout = days::StepPlaces;
constexpr int kNone = days::kNoOperand;

struct Slot final {
    std::int16_t mode;
    std::int16_t sel;
    std::int32_t value;
};

// a step moved: its touched slots as they were and as moved (a step run again, or resumed, is moved once; a step
// whose words changed, a script loaded again at the same place, is moved again)
struct Moved final {
    std::vector<std::pair<int, Slot>> before, after;
};
std::unordered_map<const void *, Moved> moved_steps;

Slot read_slot(const unsigned char *args, int k)
{
    Slot s;
    std::memcpy(&s, args + 8 * k, sizeof(s));
    return s;
}

void write_slot(unsigned char *args, int k, const Slot &s)
{
    std::memcpy(args + 8 * k, &s, sizeof(s));
}

bool literal(const Slot &s)
{
    return s.mode == 1 || s.mode == 0x10;
}

std::int32_t fx(const Slot &s)
{
    return s.mode == 1 ? s.value * 4096 : s.value;
}

// The world the field's mission loads (its archive's step 2.25, Ov002_ScriptCmd_LoadWorldLinkResources: operand 0
// the world, a literal; Ov002_LoadWorldLinkResources). A fresh load's opening script spawns its rooms' pieces before
// any world is loaded, the mission already named: the field record data_0204c240 +2, the archive mi/mi/%04d
// Ov002_ConstructGameplayScene opens. Read from the card once per mission; -1 none found, or two worlds named.
int mission_world()
{
    const int mission = rd16(0x0204c242);
    static std::map<int, int> known;
    if (const auto f = known.find(mission); f != known.end())
        return f->second;
    char path[16];
    std::snprintf(path, sizeof(path), "mi/mi/%04d", mission);
    static KhdaysRomReader *reader = khdays_rom_reader_new();
    int found = -1;
    bool two = false;
    for (int e = 0; reader != nullptr && e < 0x200 && !two; ++e) {
        u8 *data = nullptr;
        u32 size = 0;
        if (khdays_rom_file_data(reader, path, e, &data, &size) == 0)
            break;
        for (u32 i = 0; i + 4 + sizeof(Slot) <= size; i += 4) {
            const u8 *at = data + i;
            if (at[0] != 2 || at[1] != 25 || ((at[2] | (at[3] << 8)) & 0x7ff) != 5) // (its header, two operands)
                continue;
            Slot world;
            std::memcpy(&world, at + 4, sizeof(world));
            if (world.mode != 1 || world.value < 0 || world.value >= static_cast<int>(std::size(kWorlds)))
                continue;
            two = found >= 0 && found != world.value;
            found = world.value;
        }
        std::free(data);
    }
    known[mission] = two ? -1 : found;
    return known[mission];
}

bool same(const Slot &a, const Slot &b)
{
    return a.mode == b.mode && a.sel == b.sel && a.value == b.value;
}

// 2.8's lengths by its kind (operand 8: days::path_task_lengths)
std::array<int, 3> task_lengths(const unsigned char *args, int slots)
{
    if (slots <= 8)
        return {kNone, kNone, kNone};
    const Slot kind = read_slot(args, 8);
    return days::path_task_lengths(kind.mode == 1 ? kind.value : -1);
}

} // namespace

void fit_room(const std::string &code, int room, std::shared_ptr<const days::RoomMove> move)
{
    std::lock_guard<std::mutex> hold(lock);
    fits[code][room] = std::move(move);
}

} // namespace khdays::kh2_placements

namespace kp = khdays::kh2_placements;

extern "C" void khdays_kh2_world_loaded(int world)
{
    kp::world_held = world;
    kp::moved_steps.clear(); // (the field's scripts are loaded again with the world)
    if (world < 0 || world >= static_cast<int>(std::size(kp::kWorlds)))
        return;
    std::lock_guard<std::mutex> hold(kp::lock);
    const auto w = kp::fits.find(kp::kWorlds[world]);
    if (w == kp::fits.end())
        return;
    std::string rooms;
    for (const auto &[room, move] : w->second)
        rooms += (rooms.empty() ? "" : ", ") + std::to_string(room) + " (x " + std::to_string(move->fit().scale) +
                 ", " + std::to_string(move->pins().size()) + " pins)";
    khdays_log("kh2 placements: wd_%s held; its rooms %s moved onto their maps as the game reads their places",
               kp::kWorlds[world], rooms.c_str());
}

extern "C" int khdays_kh2_room_fitted(int room)
{
    return kp::room_fit(room) != nullptr ? 1 : 0;
}

extern "C" void khdays_kh2_room_place(int room, int *xyz, int *degrees, int *facing)
{
    const kp::Move m = kp::room_fit(room);
    if (m == nullptr)
        return;
    // (a heading turns as the floor plan does where the point is: before it moves)
    const double x = xyz != nullptr ? xyz[0] / 4096.0 : 0.0, z = xyz != nullptr ? xyz[2] / 4096.0 : 0.0;
    if (degrees != nullptr)
        *degrees = kp::turned_degrees(*m, *degrees, x, z);
    if (facing != nullptr)
        *facing = m->apply_facing(*facing, x, z);
    if (xyz != nullptr)
        kp::place(*m, xyz);
}

extern "C" int khdays_kh2_room_length(int room, int length)
{
    const kp::Move m = kp::room_fit(room);
    return m != nullptr ? static_cast<int>(std::lround(length * m->fit().scale)) : length;
}

extern "C" void khdays_kh2_room_unplace(int room, int *xyz)
{
    const kp::Move m = kp::room_fit(room);
    if (xyz == nullptr || m == nullptr)
        return;
    kp::store(m->unapply(kp::units(xyz)), xyz);
}

// A gate part's descriptor (the world's entry 1, Ov002_BuildModelSlot: +0 kind, +1 entry, +2 its turn in 65536ths,
// +4 its place, +0x10 its scale on each axis, fx32; 0x1c bytes) for the room in `slot`, into `out`: moved onto the
// room's map by its fit, turned with it and scaled by it (the thorn barring a room, a fight's light wall, a shutter)
extern "C" void khdays_kh2_gate_part(int slot, const void *desc, void *out)
{
    std::memcpy(out, desc, 0x1c);
    const kp::Move m = kp::room_fit(khdays_kh2_slot_room(slot));
    if (m == nullptr)
        return;
    auto *bytes = static_cast<unsigned char *>(out);
    std::int32_t xyz[3], scale[3];
    std::uint16_t turn = 0;
    std::memcpy(&turn, bytes + 2, 2);
    std::memcpy(xyz, bytes + 4, sizeof(xyz));
    std::memcpy(scale, bytes + 0x10, sizeof(scale));
    const double x = xyz[0] / 4096.0, z = xyz[2] / 4096.0;
    turn = static_cast<std::uint16_t>(m->apply_facing(turn, x, z));
    const double grown = m->scale_at(x, z);
    for (std::int32_t &s : scale)
        s = static_cast<std::int32_t>(std::lround(s * grown));
    kp::place(*m, xyz);
    std::memcpy(bytes + 2, &turn, 2);
    std::memcpy(bytes + 4, xyz, sizeof(xyz));
    std::memcpy(bytes + 0x10, scale, sizeof(scale));
}

extern "C" int khdays_kh2_slot_room(int slot)
{
    for (int r = 0; r < kp::kRooms; ++r) {
        if (khdays_room_slot(r) == slot)
            return r;
    }
    return -1;
}

extern "C" int khdays_kh2_local_room(void)
{
    return khdays_kh2_slot_room(kp::local_slot());
}

extern "C" void khdays_kh2_script_step(void *machine, void *step)
{
    (void)machine;
    if (step == nullptr)
        return;
    const auto *cmd = static_cast<const unsigned char *>(step);
    const kp::StepLayout *layout = khdays::assets::days::step_places(cmd[0], cmd[1]);
    if (layout == nullptr)
        return;
    // KHDAYS_TRACE_KH2_PLACES: each step of the table met, and why one is left as it is
    static const bool trace = std::getenv("KHDAYS_TRACE_KH2_PLACES") != nullptr;
    const auto skip = [&](const char *why, int value) {
        if (trace)
            khdays_log("kh2 placements: step %u.%u at %p left as it is: %s (%d)", cmd[0], cmd[1], step, why, value);
    };
    auto *args = static_cast<unsigned char *>(step) + 4;
    const int words = (cmd[2] | (cmd[3] << 8)) & 0x7ff; // the step's length in words, its header's too
    const int slots = (words - 1) / 2;
    const auto in_step = [&](int k) { return k >= 0 && k < slots; };
    // the frame: a room, or a slot (the room or the scene's stage loaded there)
    kp::Move move;
    if (layout->by == kp::FrameBy::slot0) {
        move = kp::slot_fit(0);
    } else if (layout->by == kp::FrameBy::local) {
        move = kp::slot_fit(kp::local_slot());
    } else if (in_step(layout->frame)) {
        const kp::Slot r = kp::read_slot(args, layout->frame);
        if (r.mode != 1) {
            skip("its room or slot reckoned by the script, mode", r.mode);
            return; // (a room the script reckons: not moved)
        }
        // (a room of the world the field's mission loads: that world's, not the one loaded before)
        const int world = layout->by == kp::FrameBy::room ? kp::mission_world() : -1;
        move = layout->by == kp::FrameBy::room ? kp::room_fit(r.value, world) : kp::slot_fit(r.value);
        if (move == nullptr) {
            skip(layout->by == kp::FrameBy::room ? "no fit known for room" : "no fit known for slot", r.value);
            skip("(the world its mission loads)", world);
        }
    } else {
        skip("no frame operand in the step", slots);
    }
    if (move == nullptr) {
        if (layout->by != kp::FrameBy::room && layout->by != kp::FrameBy::slot)
            skip("no fit known for the local or first slot", kp::local_slot());
        return;
    }
    // once: the slots as moved last time are kept as they are
    auto &record = kp::moved_steps[step];
    bool moved = !record.after.empty();
    for (const auto &[k, s] : record.after)
        moved = moved && kp::same(kp::read_slot(args, k), s);
    if (moved) {
        skip("moved before", 0);
        return;
    }
    bool as_read = !record.before.empty();
    for (const auto &[k, s] : record.before)
        as_read = as_read && kp::same(kp::read_slot(args, k), s);
    if (as_read) { // its words written again as they were: as moved before
        for (const auto &[k, s] : record.after)
            kp::write_slot(args, k, s);
        return;
    }
    record = {};
    const auto keep = [&](int k, const kp::Slot &now) {
        record.before.emplace_back(k, kp::read_slot(args, k));
        record.after.emplace_back(k, now);
        kp::write_slot(args, k, now);
    };
    const khdays::assets::days::RoomMove &fit = *move;
    const bool given = layout->given < 0 || (in_step(layout->given) && kp::read_slot(args, layout->given).mode == 0);
    // the step's first point as the room had it (where its heading turns and its lengths grow) and what its height
    // gained over the ground beyond the fit's (its heights given alone gain it too)
    bool first = true;
    double at_x = 0, at_z = 0, rise = 0;
    const auto triple = [&](int p, bool whole) {
        if (p < 0 || !in_step(p + 2))
            return;
        const kp::Slot x = kp::read_slot(args, p), y = kp::read_slot(args, p + 1), z = kp::read_slot(args, p + 2);
        if (!kp::literal(x) || !kp::literal(y) || !kp::literal(z))
            return;
        int xyz[3] = {kp::fx(x), kp::fx(y), kp::fx(z)};
        if (whole) {
            const double was_x = xyz[0] / 4096.0, was_z = xyz[2] / 4096.0;
            const double gained = kp::place(fit, xyz);
            if (first) {
                at_x = was_x;
                at_z = was_z;
                rise = gained;
                first = false;
            }
        } else { // an offset: its length the room's, its way turned
            khdays::assets::days::Similarity turn_only = fit.fit();
            turn_only.shift = {};
            kp::store(turn_only.apply(kp::units(xyz)), xyz);
        }
        keep(p, {0x10, x.sel, xyz[0]});
        keep(p + 1, {0x10, y.sel, xyz[1]});
        keep(p + 2, {0x10, z.sel, xyz[2]});
    };
    for (const int p : layout->points)
        triple(p, given);
    for (const int p : layout->offsets)
        triple(p, false);
    if (layout->list >= 0 && in_step(layout->list)) {
        const kp::Slot n = kp::read_slot(args, layout->list);
        for (int i = 0; n.mode == 1 && i < n.value && i < 128; ++i)
            triple(layout->list + 1 + 3 * i, true);
    }
    if (given && in_step(layout->degrees)) {
        const kp::Slot d = kp::read_slot(args, layout->degrees);
        if (d.mode == 1)
            keep(layout->degrees, {1, d.sel, kp::turned_degrees(fit, d.value, at_x, at_z)});
    }
    std::array<int, 3> lengths = layout->lengths;
    if (layout->group == 2 && layout->command == 8)
        lengths = kp::task_lengths(args, slots);
    const double grown = first ? fit.fit().scale : fit.scale_at(at_x, at_z);
    for (const int l : lengths) {
        if (!in_step(l))
            continue;
        const kp::Slot s = kp::read_slot(args, l);
        if (kp::literal(s) && s.value != 0)
            keep(l, {0x10, s.sel, static_cast<std::int32_t>(std::lround(kp::fx(s) * grown))});
    }
    for (const int h : layout->heights) {
        if (!in_step(h))
            continue;
        const kp::Slot s = kp::read_slot(args, h);
        if (kp::literal(s))
            keep(h, {0x10, s.sel,
                     static_cast<std::int32_t>(
                         std::lround((kp::fx(s) / 4096.0 * fit.fit().scale + fit.fit().shift[1] + rise) * 4096.0))});
    }
    static int told;
    if (!record.after.empty() && told++ < 64)
        khdays_log("kh2 placements: step %u.%u moved onto its room's map (%zu operands)", cmd[0], cmd[1],
                   record.after.size());
}
