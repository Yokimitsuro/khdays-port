// The game's own places of a room drawn as a KINGDOM HEARTS II map, moved onto the map (kh2_placements.h,
// docs/KH2_MAP_ROOMS.md).
#include "kh2_placements.h"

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
std::map<std::string, std::map<int, days::Similarity>> fits; // by world code, room index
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

// The fit of what slot `slot` holds: known by its collision (rooms/kh2_collision.cpp), so a scene's stage is too
bool slot_fit(int slot, days::Similarity &out)
{
    if (slot < 0 || slot >= kSlots)
        return false;
    double f[5];
    if (khdays_kh2_collision_world_fit(GetTrackEntryBase(slot), f) == 0)
        return false;
    out.scale = f[0];
    out.turn = f[1];
    out.shift = {f[2], f[3], f[4]};
    return true;
}

// The fit of room `room` of the world held: the slot it is loaded in, else the world's table; of `world`'s table alone
// when given (the world the field's mission loads)
bool room_fit(int room, days::Similarity &out, int world = -1)
{
    if (room < 0)
        return false;
    if (world < 0 && slot_fit(khdays_room_slot(room), out))
        return true;
    // the world's table: the held world's as its archive was served, a world still to load's as it will be
    if (world < 0 ? !khdays_kh2_maps_live() : !khdays_kh2_maps_wanted())
        return false;
    if (world < 0)
        world = world_held;
    if (world < 0 || world >= static_cast<int>(std::size(kWorlds)))
        return false;
    std::lock_guard<std::mutex> hold(lock);
    const auto w = fits.find(kWorlds[world]);
    if (w == fits.end())
        return false;
    const auto r = w->second.find(room);
    if (r == w->second.end())
        return false;
    out = r->second;
    return true;
}

void place(const days::Similarity &f, int *xyz)
{
    const auto p = f.apply({xyz[0] / 4096.0, xyz[1] / 4096.0, xyz[2] / 4096.0});
    for (int k = 0; k < 3; ++k)
        xyz[k] = static_cast<int>(std::lround(p[static_cast<std::size_t>(k)] * 4096.0));
}

int turned_degrees(const days::Similarity &f, int degrees)
{
    // a heading of the game's (0 faces -z, -90 +x: func_02020400(deg << 16, 360)) turns with the room
    return static_cast<int>(std::lround(degrees + f.turn * 180.0 / 3.14159265358979323846));
}

// --- the steps that put something at a point (Game_RunActionScript's operand slots: {s16 mode, s16 sel, s32 value},
// mode 1 an integer, 0x10 a 20.12, 0 none; ScriptVm_ReadOperandFx32 takes either as a coordinate) ---

enum class FrameBy : std::uint8_t {
    room,  // the operand is a room index of the world (a field piece's +0x10)
    slot,  // the operand is a slot (the room loaded there: an actor's +0x66, a scene's container)
    slot0, // slot 0's (a scene's stage)
    local, // the local player's slot (the commands that move or aim every player, a sound)
};

constexpr int kNone = -1;

struct StepLayout final {
    std::uint8_t group, command;
    FrameBy by;
    int frame;         // the room's or slot's operand
    int given = kNone; // the point is the room's only while this operand's mode is 0 (no marker, no anchor named)
    std::array<int, 2> points{kNone, kNone};         // a point's first operand (x, then y, z): moved
    std::array<int, 2> offsets{kNone, kNone};        // an offset from a marker or an anchor named: scaled only
    int degrees = kNone;                             // a heading in degrees (an integer)
    std::array<int, 3> lengths{kNone, kNone, kNone}; // radii, spreads, half sizes, speeds: scaled
    std::array<int, 2> heights{kNone, kNone};        // absolute heights (a lift's top and bottom): moved as y
    int list = kNone; // a list of points: its count's operand, the points after it (2.82)
};

// Each read from its handler (docs/KH2_MAP_ROOMS.md, "The steps"); operand indices count 8-byte slots. A class's
// extents (4.0, 4.2 ...) are its pieces' in every room: not scaled. 2.8's lengths go by its kind (task_lengths).
const StepLayout kLayouts[] = {
    // group 2 (ov002)
    {2, 8, FrameBy::slot, 3, 4, {5, kNone}},                          // Ov002_ScriptSubmitPathTask: a place to reach
    {2, 11, FrameBy::slot0, kNone, 1, {2, kNone}, {kNone, kNone}, 5}, // Ov002_ScriptPlaceSlot (its places slot 0's)
    {2, 12, FrameBy::room, 1, 2, {3, kNone}, {kNone, kNone}, 6},      // Ov002_ScriptMoveSlot: a start
    {2, 32, FrameBy::slot, 1, kNone, {5, 12}, {kNone, kNone}, kNone, {8, 11, 15}}, // Ov002_ScriptCreateSpawner
    {2, 54, FrameBy::local, kNone, kNone, {0, kNone}, {kNone, kNone}, 3},          // Ov002_ScriptCmdAimRosterSlots
    {2,
     82,
     FrameBy::local,
     kNone,
     kNone,
     {kNone, kNone},
     {kNone, kNone},
     kNone,
     {kNone, kNone, kNone},
     {kNone, kNone},
     3},                                               // Ov002_ScriptWalkPath
    {2, 89, FrameBy::local, kNone, kNone, {2, kNone}}, // Ov002_ScriptSpawnAtPoint (a sound)
    // group 4 (ov002's field pieces)
    {4, 1, FrameBy::room, 2, kNone, {4, kNone}, {kNone, kNone}, 7},  // Ov002_ScriptCmdSpawnElement
    {4, 3, FrameBy::room, 2, kNone, {4, kNone}, {kNone, kNone}, 7},  // Ov002_ScriptCmdSpawnTimedElement
    {4, 10, FrameBy::room, 2, 5, {6, kNone}, {kNone, kNone}, 9},     // Ov002_ScriptCmdSpawnActorElement (no marker)
    {4, 14, FrameBy::room, 2, kNone, {4, kNone}, {kNone, kNone}, 7}, // Ov002_ScriptCmdSpawnPlacedPiece
    {4, 17, FrameBy::room, 2, kNone, {12, kNone}, {kNone, kNone}, kNone, {8, 9, kNone}}, // SpawnSpareEntry: examine
    {4, 19, FrameBy::room, 2, kNone, {4, kNone}, {kNone, kNone}, 7}, // Ov002_ScriptCmdSpawnLineElement
    {4, 23, FrameBy::room, 2, kNone, {3, kNone}},                    // Ov002_ScriptCmdPublishSpawnRequest (a drop)
    {4, 27, FrameBy::room, 2, kNone, {4, kNone}, {kNone, kNone}, 7}, // Ov002_ScriptCmdSpawnTravelElement
    // group 6 (ov014)
    {6, 1, FrameBy::room, 2, kNone, {4, kNone}, {kNone, kNone}, 7}, // Ov014_MarshalFxAndDispatch4 (Ov014_SpawnElement)
    {6, 5, FrameBy::room, 2, kNone, {4, kNone}, {kNone, kNone}, 7}, // Ov014_MarshalFxAndDispatch (Ov014_SpawnMarker)
    // group 8 (ov016)
    {8, 3, FrameBy::room, 2, kNone, {5, kNone}, {kNone, kNone}, 8, {11, kNone, kNone}, {9, 10}}, // a lift
    {8, 5, FrameBy::room, 2, kNone, {kNone, kNone}, {kNone, kNone}, kNone, {5, kNone, kNone}},   // a follower's range
    {8, 7, FrameBy::room, 2, kNone, {4, kNone}, {kNone, kNone}, 7},  // Ov016_ScriptOpCreateBreakable
    {8, 9, FrameBy::room, 2, kNone, {4, kNone}, {kNone, kNone}, 7},  // Ov016_ScriptOpCreateKickable
    {8, 11, FrameBy::room, 2, kNone, {4, kNone}, {kNone, kNone}, 7}, // Ov016_ScriptOpCreateHazard
    // group 10 (ov015)
    {10, 1, FrameBy::room, 2, kNone, {5, kNone}, {kNone, kNone}, 8},                  // a pickup
    {10, 3, FrameBy::room, 2, kNone, {5, kNone}, {kNone, kNone}, kNone, {9, 10, 11}}, // a trigger box
    {10, 7, FrameBy::room, 2, kNone, {4, kNone}, {kNone, kNone}, 7},                  // Ov015_SpawnChest
    // group 13 (ov017)
    {13, 1, FrameBy::room, 2, kNone, {6, kNone}, {kNone, kNone}, 9}, // Ov017_DepositCreate
    {13, 6, FrameBy::room, 2, kNone, {6, kNone}, {kNone, kNone}, 9}, // Ov017_ItemCreate
    // group 17 (ov021)
    {17, 1, FrameBy::room, 2, kNone, {4, kNone}, {kNone, kNone}, 7}, // Ov021_PrizeBoxCreate
    {17, 3, FrameBy::room, 2, kNone, {4, kNone}, {kNone, kNone}, 7}, // Ov021_EmblemCreate
    // group 1 (ov023, a scene's): its stage's slot; a point named after an anchor or a marker is an offset
    {1, 2, FrameBy::slot0, kNone, 2, {3, kNone}, {kNone, kNone}, 6},  // Ov023_CmdPlaceActor (operand 1 a draw mode)
    {1, 37, FrameBy::slot0, kNone, 2, {3, kNone}, {kNone, kNone}, 6}, // Ov023_CmdSetAnchor
    {1, 53, FrameBy::slot0, kNone, 2, {3, kNone}, {kNone, kNone}, 6}, // Ov023_CmdWarpActor
};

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

// 2.8's lengths by its kind (operand 8): 0 a sphere's radius (9), 1 a flat radius and a height (9, 10), 2 a flat
// radius (9), 3 a box's half sizes (9-11), 4 a flat box's (9, 10) -- Ov002_NodeWalkPlayersPhase
std::array<int, 3> task_lengths(const unsigned char *args, int slots)
{
    if (slots <= 8)
        return {kNone, kNone, kNone};
    const Slot kind = read_slot(args, 8);
    switch (kind.mode == 1 ? kind.value : -1) {
    case 0:
    case 2: return {9, kNone, kNone};
    case 1:
    case 4: return {9, 10, kNone};
    case 3: return {9, 10, 11};
    default: return {kNone, kNone, kNone};
    }
}

} // namespace

void fit_room(const std::string &code, int room, const days::Similarity &fit)
{
    std::lock_guard<std::mutex> hold(lock);
    fits[code][room] = fit;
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
    for (const auto &[room, fit] : w->second)
        rooms += (rooms.empty() ? "" : ", ") + std::to_string(room) + " (x " + std::to_string(fit.scale) + ")";
    khdays_log("kh2 placements: wd_%s held; its rooms %s moved onto their maps as the game reads their places",
               kp::kWorlds[world], rooms.c_str());
}

extern "C" int khdays_kh2_room_fitted(int room)
{
    khdays::assets::days::Similarity f;
    return kp::room_fit(room, f) ? 1 : 0;
}

extern "C" void khdays_kh2_room_place(int room, int *xyz, int *degrees, int *facing)
{
    khdays::assets::days::Similarity f;
    if (!kp::room_fit(room, f))
        return;
    if (xyz != nullptr)
        kp::place(f, xyz);
    if (degrees != nullptr)
        *degrees = kp::turned_degrees(f, *degrees);
    if (facing != nullptr)
        *facing = f.apply_facing(*facing);
}

extern "C" int khdays_kh2_room_length(int room, int length)
{
    khdays::assets::days::Similarity f;
    return kp::room_fit(room, f) ? static_cast<int>(std::lround(length * f.scale)) : length;
}

extern "C" void khdays_kh2_room_unplace(int room, int *xyz)
{
    khdays::assets::days::Similarity f;
    if (xyz == nullptr || !kp::room_fit(room, f))
        return;
    const double c = std::cos(f.turn), s = std::sin(f.turn);
    const double x = (xyz[0] / 4096.0 - f.shift[0]) / f.scale, y = (xyz[1] / 4096.0 - f.shift[1]) / f.scale,
                 z = (xyz[2] / 4096.0 - f.shift[2]) / f.scale;
    xyz[0] = static_cast<int>(std::lround((c * x - s * z) * 4096.0));
    xyz[1] = static_cast<int>(std::lround(y * 4096.0));
    xyz[2] = static_cast<int>(std::lround((s * x + c * z) * 4096.0));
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
    const kp::StepLayout *layout = nullptr;
    for (const kp::StepLayout &l : kp::kLayouts) {
        if (l.group == cmd[0] && l.command == cmd[1])
            layout = &l;
    }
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
    khdays::assets::days::Similarity fit;
    bool known = false;
    if (layout->by == kp::FrameBy::slot0) {
        known = kp::slot_fit(0, fit);
    } else if (layout->by == kp::FrameBy::local) {
        known = kp::slot_fit(kp::local_slot(), fit);
    } else if (in_step(layout->frame)) {
        const kp::Slot r = kp::read_slot(args, layout->frame);
        if (r.mode != 1) {
            skip("its room or slot reckoned by the script, mode", r.mode);
            return; // (a room the script reckons: not moved)
        }
        // (a room of the world the field's mission loads: that world's, not the one loaded before)
        const int world = layout->by == kp::FrameBy::room ? kp::mission_world() : -1;
        known = layout->by == kp::FrameBy::room ? kp::room_fit(r.value, fit, world) : kp::slot_fit(r.value, fit);
        if (!known) {
            skip(layout->by == kp::FrameBy::room ? "no fit known for room" : "no fit known for slot", r.value);
            skip("(the world its mission loads)", world);
        }
    } else {
        skip("no frame operand in the step", slots);
    }
    if (!known) {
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
    const bool given = layout->given < 0 || (in_step(layout->given) && kp::read_slot(args, layout->given).mode == 0);
    const auto triple = [&](int p, bool whole) {
        if (p < 0 || !in_step(p + 2))
            return;
        const kp::Slot x = kp::read_slot(args, p), y = kp::read_slot(args, p + 1), z = kp::read_slot(args, p + 2);
        if (!kp::literal(x) || !kp::literal(y) || !kp::literal(z))
            return;
        int xyz[3] = {kp::fx(x), kp::fx(y), kp::fx(z)};
        if (whole) {
            kp::place(fit, xyz);
        } else { // an offset: its length the room's, its way turned
            khdays::assets::days::Similarity turn_only = fit;
            turn_only.shift = {};
            kp::place(turn_only, xyz);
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
            keep(layout->degrees, {1, d.sel, kp::turned_degrees(fit, d.value)});
    }
    std::array<int, 3> lengths = layout->lengths;
    if (layout->group == 2 && layout->command == 8)
        lengths = kp::task_lengths(args, slots);
    for (const int l : lengths) {
        if (!in_step(l))
            continue;
        const kp::Slot s = kp::read_slot(args, l);
        if (kp::literal(s) && s.value != 0)
            keep(l, {0x10, s.sel, static_cast<std::int32_t>(std::lround(kp::fx(s) * fit.scale))});
    }
    for (const int h : layout->heights) {
        if (!in_step(h))
            continue;
        const kp::Slot s = kp::read_slot(args, h);
        if (kp::literal(s))
            keep(h, {0x10, s.sel,
                     static_cast<std::int32_t>(std::lround((kp::fx(s) / 4096.0 * fit.scale + fit.shift[1]) * 4096.0))});
    }
    static int told;
    if (!record.after.empty() && told++ < 64)
        khdays_log("kh2 placements: step %u.%u moved onto its room's map (%zu operands)", cmd[0], cmd[1],
                   record.after.size());
}
