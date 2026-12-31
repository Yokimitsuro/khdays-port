#include "core/rooms/room_places.h"

#include "core/files/paths.h"
#include "core/missions/command_meanings.h"
#include "core/missions/enemy_names.h"
#include "core/missions/mission_edit.h"
#include "core/missions/missions.h"

#include "khdays/assets/days_collision_build.h"
#include "khdays/assets/days_step_places.h"

#include <algorithm>
#include <cstdio>
#include <cmath>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <tuple>

namespace studio {

namespace fs = std::filesystem;
namespace days = khdays::assets::days;

namespace {

constexpr double kFx = 4096.0;
constexpr int kNo = days::kNoOperand;

bool literal(const OperandSlot& o) {
    return o.mode == 1 || o.mode == 0x10;
}
double units(const OperandSlot& o) {
    return o.mode == 1 ? static_cast<double>(o.value) : o.value / kFx;
}
OperandSlot slot_of(const ScriptStep& s, int k) {
    return operand_at(s, 2 * static_cast<std::size_t>(k));
}
bool literal_int(const ScriptStep& s, int k, int* value) {
    if (k < 0)
        return false;
    const OperandSlot o = slot_of(s, k);
    if (o.mode != 1)
        return false;
    *value = o.value;
    return true;
}

// The room a player's start naming `room` is placed in (days::StepFrame::marker), of an area loading `loaded` (slot ->
// room): `room` while loaded, else the one room loaded, else `room`
template <typename Loaded> int marker_room(int room, const Loaded& loaded) {
    std::set<int> rooms;
    for (const auto& load : loaded)
        rooms.insert(load.second);
    return rooms.count(room) != 0 || rooms.size() != 1 ? room : *rooms.begin();
}

std::vector<std::uint8_t> read_file(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// The world a mission loads: its first 2.25 step's world (Ov002_ScriptCmd_LoadWorldLinkResources), "" none
std::string mission_world(const MissionFile& m) {
    for (const MissionEntry& e : m.entries) {
        if (e.kind != MissionEntry::script_archive)
            continue;
        for (const Script& s : e.archive.scripts)
            for (const ScriptStep& st : s.steps) {
                int w = 0;
                if (st.group == 2 && st.command == 25 && literal_int(st, 0, &w)) {
                    const char* code = world_code(w);
                    return code != nullptr ? code : "";
                }
            }
    }
    return {};
}

// The rooms a mission area's script archive names itself (its steps that name a room: its starts, its pieces ...) and
// the room its players are first moved into (2.12). A step that names a slot (a spawner -- Ov002_CreateSpawner's
// nRegion indexes the slots' sources and their rooms at the link context's +0x2f --, a task) is in the room loaded
// there as it runs: an area's `_i` loads its room with 2.26 (Ov002_ScriptCmd_LoadPeerIntoSlot -> Ov002_LoadPeerIntoSlot
// (nSlot, nPeer)). (2.53, Ov002_ScriptCmd_SetWorldSlotPair, is not that: Ov002_World_SetSlotPair keeps a byte and a
// halfword per index in the field's state, +0x8c94, read by the pause, score and clock code.)
struct AreaRooms {
    std::set<int> named;
    int players = -1;
    std::map<int, int> first_loads;  // slot -> the room the area's first 2.26 for it loads
    // the points of its steps that name their room (a sound of a switch at the switch's own place), to the room
    std::map<std::array<long, 3>, int> points;
};

AreaRooms area_rooms(const ScriptArchive& a) {
    AreaRooms r;
    for (const Script& s : a.scripts)
        for (const ScriptStep& st : s.steps) {
            int slot = 0, peer = 0;
            if (st.group == 2 && st.command == 26 && literal_int(st, 0, &slot) && literal_int(st, 1, &peer))
                r.first_loads.emplace(slot, peer);
        }
    for (const Script& s : a.scripts)
        for (const ScriptStep& st : s.steps) {
            const days::StepPlaces* l = days::step_places(st.group, st.command);
            int room = 0;
            const bool by_room = l != nullptr && (l->by == days::StepFrame::room || l->by == days::StepFrame::marker);
            if (by_room && literal_int(st, l->frame, &room)) {
                if (l->by == days::StepFrame::marker)
                    room = marker_room(room, r.first_loads);
                r.named.insert(room);
                const int p0 = l->points[0];
                if (p0 != kNo && literal(slot_of(st, p0)) && literal(slot_of(st, p0 + 1)) &&
                    literal(slot_of(st, p0 + 2)))
                    r.points[{std::lround(units(slot_of(st, p0)) * kFx), std::lround(units(slot_of(st, p0 + 1)) * kFx),
                              std::lround(units(slot_of(st, p0 + 2)) * kFx)}] = room;
                if (st.group == 2 && st.command == 12 && r.players < 0)
                    r.players = room;
            }
        }
    return r;
}

// Of `rooms`' floors, the room standing under (x, z) at about height y (3 units), the nearest such; -1 none. `several`
// when more than one stands there.
int room_under(const std::vector<days::GroundTriangles>& grounds, const std::set<int>& rooms,
               const std::array<double, 3>& at, bool* several) {
    // (a point may hang high over its floor: a shadow glob on a wall, 6.5 up)
    constexpr double kAbove = 30.0, kUnder = 3.0;
    int best = -1;
    double nearest = kAbove;
    int found = 0;
    for (const int r : rooms) {
        if (r < 0 || r >= static_cast<int>(grounds.size()))
            continue;
        double g = 0;
        if (!days::ground_below(grounds[static_cast<std::size_t>(r)], at[0], at[2], at[1], &g) || at[1] - g > kAbove ||
            g - at[1] > kUnder)
            continue;
        ++found;
        if (std::fabs(g - at[1]) < nearest) {
            nearest = std::fabs(g - at[1]);
            best = r;
        }
    }
    *several = found > 1;
    return best;
}

// A class's model name (a step's text operand) as the dump's files: "1:NN" entry NN of the field objects' archive
// (resource slot 1: mo/mo, ParseSlotQuantityId -- "1:102" mo/mo#102, Twilight Town's chest), a file named whole
// ("mi/ob/7E.z", "mi/ch/4F.z"); empty for anything else (an effect's name: "dg")
std::string model_files(const std::string& name) {
    if (name.size() > 2 && name[0] == '1' && name[1] == ':' &&
        name.find_first_not_of("0123456789", 2) == std::string::npos)
        return "mo/mo#" + std::to_string(std::stoi(name.substr(2))) + "/mdl/";
    if (name.rfind("mi/", 0) == 0 || name.rfind("ba/", 0) == 0)
        return name + "/mdl/";
    return {};
}

// The models a mission's class steps put in its module slots (operand 0, a step's text operands naming models:
// 4.0, 4.13, 4.16, 4.18, 6.0, 8.6, 10.0, 17.0 ...), in step order (a later one takes the slot); the chests' (2.76:
// its model, operand 1) and the emblems' (2.83: operands 2 and 3)
struct MissionModels {
    std::map<int, std::string> slots;
    std::string chest;
    std::vector<std::string> emblems;
};

MissionModels mission_models(const MissionFile& m) {
    MissionModels out;
    for (const MissionEntry& e : m.entries) {
        if (e.kind != MissionEntry::script_archive)
            continue;
        for (const Script& sc : e.archive.scripts)
            for (const ScriptStep& st : sc.steps) {
                std::vector<std::string> names;
                for (std::size_t k = 0; 2 * k + 1 < st.words.size(); ++k) {
                    const OperandSlot o = slot_of(st, static_cast<int>(k));
                    if (o.mode != 2)
                        continue;
                    const std::string files = model_files(script_string(sc, static_cast<std::uint32_t>(o.value)));
                    if (!files.empty())
                        names.push_back(files);
                }
                if (names.empty())
                    continue;
                int slot = 0;
                if (st.group == 2 && st.command == 76)
                    out.chest = names.front();
                else if (st.group == 2 && st.command == 83)
                    out.emblems = names;
                else if (literal_int(st, 0, &slot))
                    out.slots[slot] = names.front();
            }
    }
    return out;
}

std::string enemy_files(int id) {
    char b[24];
    std::snprintf(b, sizeof(b), "Ms/%02X.p#0/mdl/", id);
    return b;
}

std::string enemies_text(const EnemyTable& t, int group) {
    if (group < 0 || group >= static_cast<int>(t.groups.size()))
        return {};
    std::string out;
    for (const EnemyGroupPart& part : t.groups[static_cast<std::size_t>(group)].parts) {
        if (part.row >= t.kinds.size())
            continue;
        const char* name = enemy_name(t.kinds[part.row].id());
        out += (out.empty() ? "" : ", ") + std::string(name != nullptr ? name : "?") + " x" +
               std::to_string(part.spawned());
    }
    return out;
}

std::string gate_part_what(const GateModelPart& p) {
    if (p.member == 45)
        return "thorn";  // gate_lock2: the thorn that bars a room
    if (p.member == 46)
        return "light wall";  // lightwall: a scripted fight's
    if (p.kind == 4)
        return "shutter";
    return "gate part";
}

// A box for what a step puts there, from its lengths where it has them
std::array<double, 3> step_box(const days::StepPlaces& l, const ScriptStep& st) {
    std::array<double, 3> half{0.35, 0.35, 0.35};
    std::array<int, 3> lengths = l.lengths;
    if (l.group == 2 && l.command == 8) {
        int kind = -1;
        literal_int(st, 8, &kind);
        lengths = days::path_task_lengths(kind);
    }
    const auto len = [&](int k, double* v) {
        if (k < 0)
            return false;
        const OperandSlot o = slot_of(st, k);
        if (!literal(o) || o.value == 0)
            return false;
        *v = std::fabs(units(o));
        return *v > 0.05 && *v < 60;
    };
    double a = 0, b = 0, c = 0;
    const std::string what = l.what;
    if (what == "trigger" && len(lengths[0], &a) && len(lengths[1], &b) && len(lengths[2], &c))
        return {a, b, c};
    if ((what == "task" || what == "examine") && len(lengths[0], &a)) {
        half = {a, len(lengths[1], &b) ? b : 0.25, a};
        return half;
    }
    if (what == "spawner")
        return {0.45, 0.6, 0.45};
    if (what == "start")
        return {0.3, 0.8, 0.3};
    return half;
}

}  // namespace

bool collect_room_places(const fs::path& nitrofs, const fs::path& mod_dir, const std::string& code, int room,
                         RoomPlaces* out, std::string* why) {
    *out = {};
    out->world = code;
    out->room = room;
    // the world: the mod's own file when it has one
    World w;
    std::error_code ec;
    const fs::path own = mod_dir.empty() ? fs::path() : mod_dir / "files" / path_u8(world_path(code));
    if (!(own.empty() || !fs::is_regular_file(own, ec) ? load_world(nitrofs, code, &w, why)
                                                       : parse_world(read_file(own), code, &w, why)))
        return false;
    if (room < 0 || room >= static_cast<int>(w.rooms.size())) {
        if (why != nullptr)
            *why = "wd_" + code + " has no room " + std::to_string(room);
        return false;
    }
    const WorldRoom& wr = w.rooms[static_cast<std::size_t>(room)];
    out->collision_member = wr.collision_member;
    {
        std::string problem;
        const auto& data = w.archive.entries[static_cast<std::size_t>(wr.collision_member)].data;
        out->has_collision = !data.empty() && parse_collision(data, &out->collision, &problem);
        if (!out->has_collision)
            out->notes.push_back("the room's collision: " + problem);
    }
    // every room's floors: which a step naming a slot stands on
    std::vector<days::GroundTriangles> grounds(w.rooms.size());
    std::set<int> every_room;
    for (std::size_t r = 0; r < w.rooms.size(); ++r) {
        every_room.insert(static_cast<int>(r));
        RoomCollision c;
        const auto& data = w.archive.entries[static_cast<std::size_t>(w.rooms[r].collision_member)].data;
        if (data.empty() || !parse_collision(data, &c, nullptr))
            continue;
        for (const RoomFace& f : c.faces[kGround])
            for (std::size_t k = 2; k < f.corners && k < f.v.size(); ++k)
                grounds[r].push_back({std::array<double, 3>{f.v[0][0] / kFx, f.v[0][1] / kFx, f.v[0][2] / kFx},
                                      {f.v[k - 1][0] / kFx, f.v[k - 1][1] / kFx, f.v[k - 1][2] / kFx},
                                      {f.v[k][0] / kFx, f.v[k][1] / kFx, f.v[k][2] / kFx}});
    }
    std::set<int> missions;
    // the exits' flags each mission sets (2.39, Ov002_ScriptDriveFourOperands -> Ov002_StampEntry: slot, exit key,
    // flags, state; slot -1: the room owning the key, Ov002_FindCodeOwner): by mission, (room, key), the flags (-1 one
    // the script reckons)
    std::map<int, std::map<std::pair<int, int>, std::set<int>>> exit_flags;
    std::map<int, int> key_owner;  // an exit key's room
    for (std::size_t r = 0; r < w.rooms.size(); ++r)
        for (const LinkRow& link : w.rooms[r].links)
            key_owner.emplace(link.key, static_cast<int>(r));
    // the missions' steps, chests and emblems
    for (const int n : mission_numbers(nitrofs)) {
        MissionEdit e;
        std::string problem;
        if (!load_mission_edit(nitrofs, mod_dir, n, &e, &problem)) {
            out->notes.push_back("mission " + std::to_string(n) + ": " + problem);
            continue;
        }
        // (an area may load another world than the mission's first: its own 2.25 says which)
        const std::string first_world = mission_world(e.mission);
        const MissionModels models = mission_models(e.mission);
        EnemyTable enemies;
        const int em = e.mission.entry("em0");
        if (em >= 0)
            parse_enemy_table(e.mission.p2.entries[static_cast<std::size_t>(em)].data, &enemies, nullptr);
        for (std::size_t en = 0; en < e.mission.entries.size(); ++en) {
            const MissionEntry& entry = e.mission.entries[en];
            if (entry.kind != MissionEntry::script_archive)
                continue;
            std::string area_world = first_world;
            for (const Script& sc : entry.archive.scripts)
                for (const ScriptStep& st : sc.steps) {
                    int loads = 0;
                    if (st.group == 2 && st.command == 25 && literal_int(st, 0, &loads) &&
                        world_code(loads) != nullptr) {
                        area_world = world_code(loads);
                        break;
                    }
                }
            if (area_world != code)
                continue;
            const AreaRooms area = area_rooms(entry.archive);
            // the rooms the area loads into its slots (2.26, Ov002_ScriptCmd_LoadPeerIntoSlot: slot, room), as its
            // steps run: a step naming a slot is in the room loaded there last (before the first load, the area's
            // first: its `_i` loads its room before the scripts its events queue run)
            std::map<int, int> loaded = area.first_loads;
            for (std::size_t sc = 0; sc < entry.archive.scripts.size(); ++sc) {
                const Script& script = entry.archive.scripts[sc];
                for (std::size_t si = 0; si < script.steps.size(); ++si) {
                    const ScriptStep& st = script.steps[si];
                    {
                        int slot = 0, peer = 0;
                        if (st.group == 2 && st.command == 26 && literal_int(st, 0, &slot) && literal_int(st, 1, &peer))
                            loaded[slot] = peer;
                        int key = 0, flags = -1;
                        if (st.group == 2 && st.command == 39 && literal_int(st, 0, &slot) &&
                            literal_int(st, 1, &key)) {
                            if (!literal_int(st, 2, &flags))
                                flags = -1;
                            int owner = -1;
                            if (slot < 0) {
                                if (const auto o = key_owner.find(key); o != key_owner.end())
                                    owner = o->second;
                            } else if (const auto f = loaded.find(slot); f != loaded.end()) {
                                owner = f->second;
                            }
                            if (owner >= 0)
                                exit_flags[n][{owner, key}].insert(flags);
                        }
                    }
                    const days::StepPlaces* l = days::step_places(st.group, st.command);
                    if (l == nullptr || (l->by == days::StepFrame::local && l->points[0] == kNo))
                        continue;  // (a list of points the local player walks: no place of its own)
                    // its room
                    int in_room = -1;
                    bool guessed = false;
                    if (l->by == days::StepFrame::room || l->by == days::StepFrame::marker) {
                        if (!literal_int(st, l->frame, &in_room))
                            continue;  // a room the script reckons
                        if (l->by == days::StepFrame::marker)
                            in_room = marker_room(in_room, loaded);
                    } else {
                        int slot = 0;  // (slot 0's: a scene's stage; the players' room for the local player's steps)
                        if (l->by == days::StepFrame::slot && !literal_int(st, l->frame, &slot))
                            continue;
                        if (const auto f = loaded.find(slot); f != loaded.end()) {
                            in_room = f->second;
                        } else {
                            // an area that loads nothing into that slot (none of the game's in tt): the room whose
                            // floor stands under its point, of the area's own rooms (else of the world's), marked
                            const int p0 = l->points[0];
                            if (p0 == kNo || !literal(slot_of(st, p0)) || !literal(slot_of(st, p0 + 1)) ||
                                !literal(slot_of(st, p0 + 2)))
                                continue;
                            const std::array<double, 3> at{units(slot_of(st, p0)), units(slot_of(st, p0 + 1)),
                                                           units(slot_of(st, p0 + 2))};
                            // at the very place a step of its own names a room for: that room; else marked
                            const auto same = area.points.find(
                                {std::lround(at[0] * kFx), std::lround(at[1] * kFx), std::lround(at[2] * kFx)});
                            if (same != area.points.end()) {
                                in_room = same->second;
                            } else {
                                bool several = false;
                                in_room =
                                    room_under(grounds, area.named.empty() ? every_room : area.named, at, &several);
                                if (in_room < 0 && !area.named.empty())
                                    in_room = room_under(grounds, every_room, at, &several);
                                guessed = in_room >= 0;
                            }
                        }
                    }
                    if (in_room != room)
                        continue;
                    if (l->given != kNo && slot_of(st, l->given).mode != 0)
                        continue;  // a point after a marker or an anchor: not the room's own
                    if (std::string(l->what) == "task") {
                        int kind = -1;
                        literal_int(st, 8, &kind);
                        const int radius = days::path_task_lengths(kind)[0];
                        if (radius < 0 || !literal(slot_of(st, radius)) || slot_of(st, radius).value <= 0)
                            continue;  // a task with no place to reach
                    }
                    const std::size_t first_new = out->places.size();
                    for (const int p : l->points) {
                        if (p == kNo)
                            continue;
                        const OperandSlot x = slot_of(st, p), y = slot_of(st, p + 1), z = slot_of(st, p + 2);
                        if (!literal(x) || !literal(y) || !literal(z))
                            continue;
                        RoomPlace place;
                        place.what = l->what;
                        place.at = {units(x), units(y), units(z)};
                        int degrees = 0;
                        if (literal_int(st, l->degrees, &degrees)) {
                            place.turns = true;
                            place.heading = degrees;
                        }
                        place.half = step_box(*l, st);
                        place.room_guessed = guessed;
                        // what the game draws there, its lengths
                        const auto length = [&](const char* name, int k, bool whole = false) {
                            const OperandSlot o = slot_of(st, k);
                            if (k < 0 || !literal(o))
                                return;
                            PlaceLength len;
                            len.name = name;
                            len.value = len.was = whole ? static_cast<double>(o.value) : units(o);
                            len.operand = k;
                            len.whole = whole;
                            place.lengths.push_back(len);
                        };
                        int module = 0;
                        if (place.what == "spawner") {
                            int group_of = -1;
                            literal_int(st, 0, &group_of);
                            if (group_of >= 0 && group_of < static_cast<int>(enemies.groups.size()))
                                for (const EnemyGroupPart& part :
                                     enemies.groups[static_cast<std::size_t>(group_of)].parts)
                                    if (part.row < enemies.kinds.size()) {
                                        const int id = enemies.kinds[part.row].id();
                                        const char* name = enemy_name(id);
                                        place.figures.push_back(
                                            {enemy_files(id), part.spawned(), true, name != nullptr ? name : "?"});
                                    }
                            length("layout", 9, true);
                            length("layout size", 10);
                            length("spread", 8);
                            length("keep near", 11);
                            length("trigger radius", 15);
                        } else if (place.what == "start" || place.what == "actor" || place.what == "scene actor") {
                            if (place.what == "start")
                                place.figures.push_back({"ba/ch/ro/def.p.z/mdl/", 1, true, "player"});
                        } else {
                            if (l->group != 2 && l->group != 1 && literal_int(st, 0, &module))
                                if (const auto f = models.slots.find(module); f != models.slots.end())
                                    place.figures.push_back({f->second, 1, false, ""});
                            std::array<int, 3> lens = l->lengths;
                            if (l->group == 2 && l->command == 8) {
                                int kind = -1;
                                literal_int(st, 8, &kind);
                                lens = days::path_task_lengths(kind);
                                length("shape", 8, true);
                            }
                            static const char* const names3[] = {"radius", "height", "depth"};
                            static const char* const box3[] = {"half width", "half height", "half depth"};
                            for (std::size_t k = 0; k < 3; ++k)
                                if (lens[k] >= 0)
                                    length(place.what == "trigger" ? box3[k]
                                           : place.what == "lift"  ? "speed"  // (Ov016_ScriptOpCreateLift)
                                                                   : names3[k],
                                           lens[k]);
                            for (std::size_t k = 0; k < 2; ++k)
                                if (l->heights[k] >= 0)
                                    length(k == 0 ? "top" : "bottom", l->heights[k]);
                        }
                        place.label = place.what + " (" + std::to_string(st.group) + "." + std::to_string(st.command) +
                                      "), mission " + std::to_string(n);
                        if (place.at == std::array<double, 3>{})
                            place.label += ", at the room's origin: placed later by its script";
                        int group = -1;
                        if (place.what == "spawner" && literal_int(st, 0, &group)) {
                            const std::string who = enemies_text(enemies, group);
                            place.label = "spawner, group " + std::to_string(group) + (who.empty() ? "" : ": " + who) +
                                          ", mission " + std::to_string(n);
                        }
                        if (p != l->points[0] && out->places.size() > first_new) {
                            // a second point (a spawner's): moved with its first, its offset kept
                            PlaceRef second;
                            second.source = PlaceRef::Source::step;
                            second.mission = n;
                            second.entry = static_cast<int>(en);
                            second.script = static_cast<int>(sc);
                            second.step = static_cast<int>(si);
                            second.point = p;
                            RoomPlace& first = out->places[first_new];
                            for (std::size_t k = 0; k < 3; ++k)
                                second.offset[k] = place.at[k] - first.at[k];
                            first.also.push_back(second);
                            continue;
                        }
                        place.ref.source = PlaceRef::Source::step;
                        place.ref.mission = n;
                        place.ref.entry = static_cast<int>(en);
                        place.ref.script = static_cast<int>(sc);
                        place.ref.step = static_cast<int>(si);
                        place.ref.point = p;
                        place.ref.degrees = place.turns ? l->degrees : -1;
                        place.ref.heights = l->heights;
                        place.was = place.at;
                        place.was_heading = place.heading;
                        out->places.push_back(place);
                        missions.insert(n);
                    }
                }
            }
        }
        // its chests (trbox: +1 room, +6 degrees, +8 point) and emblems (evi: +1 room, +8 point)
        const auto rows = [&](const std::vector<PlacedSet>& sets, PlaceRef::Source source, const char* what) {
            const PlacedSet* set = placed_set(sets, n);
            if (set == nullptr)
                return;
            for (std::size_t r = 0; r < set->rows.size(); ++r) {
                const PlacedRow& row = set->rows[r];
                if (row.b1 != room)
                    continue;
                RoomPlace place;
                place.what = what;
                place.at = {row.at[0] / kFx, row.at[1] / kFx, row.at[2] / kFx};
                place.turns = source == PlaceRef::Source::chest;
                place.heading = place.turns ? row.h6 : 0;
                place.half = source == PlaceRef::Source::chest ? std::array<double, 3>{0.45, 0.35, 0.3}
                                                               : std::array<double, 3>{0.3, 0.3, 0.3};
                place.label = std::string(what) + " " + std::to_string(r + 1) + ", mission " + std::to_string(n);
                if (source == PlaceRef::Source::chest && !models.chest.empty())
                    place.figures.push_back({models.chest, 1, false, ""});
                if (source == PlaceRef::Source::emblem && !models.emblems.empty())
                    place.figures.push_back({models.emblems.front(), 1, false, ""});
                place.ref.source = source;
                place.ref.mission = n;
                place.ref.row = static_cast<int>(r);
                place.was = place.at;
                place.was_heading = place.heading;
                out->places.push_back(place);
                missions.insert(n);
            }
        };
        if (first_world == code)
            rows(e.trbox_sets, PlaceRef::Source::chest, "chest");
        if (first_world == code)
            rows(e.evi_sets, PlaceRef::Source::emblem, "emblem");
    }
    // the same thing written in several of a mission's scripts (a step repeated for a retry): one place, every copy
    // written with it
    {
        std::vector<RoomPlace> merged;
        std::map<std::tuple<int, std::string, long, long, long, long>, std::size_t> seen;
        for (RoomPlace& place : out->places) {
            const auto key = std::make_tuple(place.ref.mission, place.what, std::lround(place.at[0] * kFx),
                                             std::lround(place.at[1] * kFx), std::lround(place.at[2] * kFx),
                                             std::lround(place.heading));
            const auto found = seen.find(key);
            if (found == seen.end() || place.ref.source != PlaceRef::Source::step) {
                seen.emplace(key, merged.size());
                merged.push_back(std::move(place));
                continue;
            }
            RoomPlace& first = merged[found->second];
            first.also.push_back(place.ref);
            for (const PlaceRef& r : place.also)
                first.also.push_back(r);
            first.room_guessed = first.room_guessed && place.room_guessed;
        }
        out->places = std::move(merged);
        for (RoomPlace& place : out->places)
            if (place.also.size() > 1 || (place.also.size() == 1 && place.also[0].offset == std::array<double, 3>{}))
                place.label += " (" + std::to_string(place.also.size() + 1) + " steps)";
    }
    // the room's own: its gate parts, as Ov002_ConfigureGateFromPeerRow builds them for each exit row: part 1 (the
    // thorn) with flags 0x8, part 2 (the light wall) with 0x10, parts 3 and 4 (a shutter) unless their mode (flags
    // bits 5-6, 7-8) is 3; none with 0x8000. A row's flags are the world's, or what a mission's 2.39 makes them.
    const auto builds = [](int flags, std::size_t part) {
        if (flags < 0)
            return false;  // (flags the script reckons -- 8000's and 10001's from state 8841, 8853 --: not known)
        if ((flags & 0x8000) != 0)
            return false;
        switch (part) {
        case 1: return (flags & 0x8) != 0;
        case 2: return (flags & 0x10) != 0;
        case 3: return ((flags >> 5) & 3) != 3;
        case 4: return ((flags >> 7) & 3) != 3;
        default: return false;
        }
    };
    for (const LinkRow& link : wr.links) {
        for (std::size_t g = 0; g < w.gate_models.size(); ++g) {
            if (w.gate_models[g].key != link.key)
                continue;
            for (std::size_t k = 1; k < w.gate_models[g].parts.size(); ++k) {
                const GateModelPart& part = w.gate_models[g].parts[k];
                if (part.member == 0 || part.member == 255)
                    continue;
                // the missions that build it: those setting its exit's flags so; every other mission, by the world's
                RoomPlace place;
                place.built_always = builds(link.flags, k);
                for (const auto& [mission, rows] : exit_flags) {
                    const auto set = rows.find({room, link.key});
                    if (set == rows.end())
                        continue;
                    bool any = false, known = false;
                    for (const int f : set->second) {
                        any = any || builds(f, k);
                        known = known || f >= 0;
                    }
                    if (any && !place.built_always)
                        place.built_in.push_back(mission);
                    if (!any && known && place.built_always)
                        place.unbuilt_in.push_back(mission);
                }
                if (!place.built_always && place.built_in.empty())
                    continue;  // built in no mission (a light wall with no place of its own, a thorn none asks for)
                place.what = gate_part_what(part);
                place.figures.push_back({world_path(code) + "#" + std::to_string(part.member) + "/mdl/", 1, false, "",
                                         std::max(0.01, part.scale[0] / kFx)});
                place.at = {part.position[0] / kFx, part.position[1] / kFx, part.position[2] / kFx};
                place.turns = true;
                place.heading = part.turn * 360.0 / 65536.0;
                if (place.heading > 180)
                    place.heading -= 360;
                const double sc = std::max(0.1, part.scale[0] / kFx);
                place.half = {1.5 * sc, 1.5 * sc, 0.25 * sc};
                place.label = place.what + " (exit " + std::to_string(link.key) + ", part " + std::to_string(k) +
                              ", entry " + std::to_string(part.member) + ")";
                if (!place.built_in.empty()) {
                    std::string which;
                    for (const int m : place.built_in)
                        which += (which.empty() ? "" : ", ") + std::to_string(m);
                    place.label += ", missions " + which;
                }
                place.ref.source = PlaceRef::Source::gate_part;
                place.ref.gate = static_cast<int>(g);
                place.ref.part = static_cast<int>(k);
                place.was = place.at;
                place.was_heading = place.heading;
                out->places.push_back(place);
            }
        }
    }
    if (out->has_collision) {
        const auto m = markers(out->collision);
        for (std::size_t i = 0; i < m.size(); ++i) {
            RoomPlace place;
            place.what = m[i].name.rfind("pent", 0) == 0 ? "arrival" : "named point";
            place.at = {m[i].place[0] / kFx, m[i].place[1] / kFx, m[i].place[2] / kFx};
            place.turns = true;
            place.heading = (m[i].extra & 0xffff) * 360.0 / 65536.0;
            if (place.heading > 180)
                place.heading -= 360;
            place.half = {0.25, 0.5, 0.25};
            place.label = m[i].name + " (the room's " + place.what + ")";
            place.ref.source = PlaceRef::Source::marker;
            place.ref.member = wr.collision_member;
            place.ref.marker = static_cast<int>(i);
            place.was = place.at;
            place.was_heading = place.heading;
            out->places.push_back(place);
        }
    }
    out->missions.assign(missions.begin(), missions.end());
    return true;
}

void spread_places(std::vector<RoomPlace>& places, const std::vector<std::size_t>& chosen, double factor,
                   bool heights) {
    if (chosen.empty())
        return;
    std::array<double, 3> middle{0, 0, 0};
    for (const std::size_t i : chosen)
        for (std::size_t k = 0; k < 3; ++k)
            middle[k] += places[i].at[k] / static_cast<double>(chosen.size());
    for (const std::size_t i : chosen)
        for (std::size_t k = 0; k < 3; ++k)
            if (k != 1 || heights)
                places[i].at[k] = middle[k] + (places[i].at[k] - middle[k]) * factor;
}

std::vector<std::array<double, 3>> spawn_spots(const RoomPlace& spawner, int count) {
    std::vector<std::array<double, 3>> out;
    const PlaceLength* layout = spawner.length("layout");
    const PlaceLength* size = spawner.length("layout size");
    const int mode = layout != nullptr ? static_cast<int>(std::lround(layout->value)) : 0;
    const double l = size != nullptr ? size->value : 0.0;
    for (int i = 0; i < count; ++i) {
        std::array<double, 3> p = spawner.at;
        const double step = count > 0 ? l / count : 0.0;
        switch (mode) {
        case 1: {  // a square that wide: the game's places are random in it; these, a grid's middles
            const int n = std::max(1, static_cast<int>(std::ceil(std::sqrt(static_cast<double>(count)))));
            p[0] += -l / 2 + (i % n + 0.5) * l / n;
            p[2] += -l / 2 + (i / n + 0.5) * l / n;
            break;
        }
        case 2: p[0] += -l / 2 + i * step; break;
        case 3: p[1] += i * step; break;
        case 4: p[2] += -l / 2 + i * step; break;
        case 5: {  // evenly on a circle that wide
            const double a = 2 * 3.14159265358979323846 * i / std::max(1, count);
            p[0] += std::sin(a) * l / 2;
            p[2] += std::cos(a) * l / 2;
            break;
        }
        default: break;
        }
        out.push_back(p);
    }
    return out;
}

std::vector<int> changed_missions(const RoomPlaces& p) {
    std::set<int> out;
    for (const RoomPlace& place : p.places)
        if (place.changed() && place.ref.mission >= 0)
            out.insert(place.ref.mission);
    return {out.begin(), out.end()};
}

bool room_own_changed(const RoomPlaces& p) {
    for (const RoomPlace& place : p.places)
        if (place.changed() && place.ref.mission < 0)
            return true;
    return false;
}

bool save_room_places(const fs::path& nitrofs, const fs::path& mod_dir, const RoomPlaces& p,
                      std::vector<std::string>* written, std::string* why) {
    const auto fx = [](double v) { return static_cast<std::int32_t>(std::lround(v * kFx)); };
    const auto whole = [](double degrees) { return static_cast<int>(std::lround(degrees)); };
    // each mission by itself
    for (const int n : changed_missions(p)) {
        MissionEdit e;
        if (!load_mission_edit(nitrofs, mod_dir, n, &e, why))
            return false;
        PlacedSet* chests = placed_set_of(e.trbox_sets, n);
        PlacedSet* emblems = placed_set_of(e.evi_sets, n);
        for (const RoomPlace& place : p.places) {
            if (!place.changed() || place.ref.mission != n)
                continue;
            std::vector<PlaceRef> refs{place.ref};
            refs.insert(refs.end(), place.also.begin(), place.also.end());
            for (const PlaceRef& r : refs) {
                const std::array<double, 3> at{place.at[0] + r.offset[0], place.at[1] + r.offset[1],
                                               place.at[2] + r.offset[2]};
                if (r.source == PlaceRef::Source::step) {
                    if (r.entry < 0 || r.entry >= static_cast<int>(e.mission.entries.size()))
                        continue;
                    auto& scripts = e.mission.entries[static_cast<std::size_t>(r.entry)].archive.scripts;
                    if (r.script < 0 || r.script >= static_cast<int>(scripts.size()))
                        continue;
                    auto& steps = scripts[static_cast<std::size_t>(r.script)].steps;
                    if (r.step < 0 || r.step >= static_cast<int>(steps.size()))
                        continue;
                    ScriptStep& st = steps[static_cast<std::size_t>(r.step)];
                    for (std::size_t k = 0; k < 3; ++k)
                        set_fx(st, static_cast<std::size_t>(r.point) + k, fx(at[k]));
                    if (r.degrees >= 0)
                        set_int(st, static_cast<std::size_t>(r.degrees), whole(place.heading));
                    // heights given alone (a lift's top and bottom) rise with it
                    const double rise = place.at[1] - place.was[1];
                    for (const int h : r.heights) {
                        if (h < 0 || rise == 0)
                            continue;
                        // (from where it was read: another place of the same step would raise it twice)
                        const auto was = std::find_if(place.lengths.begin(), place.lengths.end(),
                                                      [h](const PlaceLength& len) { return len.operand == h; });
                        if (const OperandSlot o = slot_of(st, h); literal(o))
                            set_fx(st, static_cast<std::size_t>(h),
                                   fx((was != place.lengths.end() ? was->was : units(o)) + rise));
                    }
                    // its lengths and layout as changed (after the heights' rise: a height given by hand is the user's)
                    if (r.offset == std::array<double, 3>{})
                        for (const PlaceLength& len : place.lengths) {
                            if (len.value == len.was || len.operand < 0)
                                continue;
                            if (len.whole)
                                set_int(st, static_cast<std::size_t>(len.operand), whole(len.value));
                            else
                                set_fx(st, static_cast<std::size_t>(len.operand), fx(len.value));
                        }
                } else if (r.source == PlaceRef::Source::chest || r.source == PlaceRef::Source::emblem) {
                    PlacedSet* set = r.source == PlaceRef::Source::chest ? chests : emblems;
                    if (set == nullptr || r.row < 0 || r.row >= static_cast<int>(set->rows.size()))
                        continue;
                    PlacedRow& row = set->rows[static_cast<std::size_t>(r.row)];
                    row.at = {fx(at[0]), fx(at[1]), fx(at[2])};
                    if (r.source == PlaceRef::Source::chest)
                        row.h6 = static_cast<std::int16_t>(whole(place.heading));
                }
            }
        }
        if ((chests != nullptr && !write_placed_set_over(e.trbox, *chests, why)) ||
            (emblems != nullptr && !write_placed_set_over(e.evi, *emblems, why)))
            return false;
        if (!save_mission_edit(nitrofs, mod_dir, e, written, why))
            return false;
    }
    // the room's own: the world's file (the mod's when it has one)
    if (room_own_changed(p)) {
        World w;
        std::error_code ec;
        const fs::path own = mod_dir / "files" / path_u8(world_path(p.world));
        if (!(fs::is_regular_file(own, ec) ? parse_world(read_file(own), p.world, &w, why)
                                           : load_world(nitrofs, p.world, &w, why)))
            return false;
        std::map<int, std::vector<std::uint8_t>> collisions;
        RoomCollision c = p.collision;
        auto m = markers(c);
        bool markers_changed = false;
        for (const RoomPlace& place : p.places) {
            if (!place.changed() || place.ref.mission >= 0)
                continue;
            const PlaceRef& r = place.ref;
            const auto turn = static_cast<std::uint16_t>(std::lround(place.heading * 65536.0 / 360.0) & 0xffff);
            if (r.source == PlaceRef::Source::gate_part && r.gate >= 0 &&
                r.gate < static_cast<int>(w.gate_models.size()) && r.part >= 0 && r.part < 5) {
                GateModelPart& part =
                    w.gate_models[static_cast<std::size_t>(r.gate)].parts[static_cast<std::size_t>(r.part)];
                part.position = {fx(place.at[0]), fx(place.at[1]), fx(place.at[2])};
                part.turn = turn;
            } else if (r.source == PlaceRef::Source::marker && r.marker >= 0 && r.marker < static_cast<int>(m.size())) {
                Marker& mk = m[static_cast<std::size_t>(r.marker)];
                mk.place = {fx(place.at[0]), fx(place.at[1]), fx(place.at[2])};
                mk.extra = static_cast<std::int32_t>((static_cast<std::uint32_t>(mk.extra) & 0xffff0000u) | turn);
                markers_changed = true;
            }
        }
        if (markers_changed) {
            set_markers(&c, m);
            collisions[p.collision_member] = write_collision(c);
        }
        const std::vector<std::uint8_t> bytes = write_world(w, collisions);
        World back;
        if (!parse_world(bytes, p.world, &back, why)) {
            if (why != nullptr)
                *why = "the world's file as written does not read back: " + *why;
            return false;
        }
        fs::create_directories(own.parent_path(), ec);
        std::ofstream o(own, std::ios::binary);
        o.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!o) {
            if (why != nullptr)
                *why = "could not write " + u8(own) + ": is the game running from it?";
            return false;
        }
        if (written != nullptr)
            written->push_back("files/" + world_path(p.world));
    }
    return true;
}

}  // namespace studio
