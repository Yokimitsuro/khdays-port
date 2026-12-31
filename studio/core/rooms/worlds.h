// A mission world's archive (`mi/wd/wd_<code>`) as the game reads it, and written back: the room table,
// gate models, rooms, their collision, faces and quadtree (docs/FORMATS.md, "Mission worlds"). What is
// not read is kept byte for byte.
#pragma once

#include "core/files/containers.h"
#include "khdays/assets/days_collision.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace studio {

// The room collision is shared with the port (khdays/assets/days_collision.h).
using khdays::assets::days::FaceList;
using khdays::assets::days::kCeiling;
using khdays::assets::days::kGround;
using khdays::assets::days::kSurfaceTags;
using khdays::assets::days::kWall;
using khdays::assets::days::Marker;
using khdays::assets::days::markers;
using khdays::assets::days::NamedRecord;
using khdays::assets::days::parse_collision;
using khdays::assets::days::RoomCollision;
using khdays::assets::days::RoomFace;
using khdays::assets::days::RoomNode;
using khdays::assets::days::set_markers;
using khdays::assets::days::slot_names;
using khdays::assets::days::write_collision;

struct LinkRow {
    std::uint8_t key = 0, target = 0, pad = 0;
    std::int8_t gate_state = 0;
    std::uint16_t flags = 0;
    std::int16_t radius = 0;
};

struct RoomObject {
    std::uint8_t flags = 0, member = 0;
    std::uint16_t rest = 0;
};

struct WorldRoom {
    int index = 0;
    std::int8_t id = 0;
    int collision_member = 0;
    std::vector<LinkRow> links;
    std::vector<RoomObject> objects;
    std::int32_t budget = 0;
};

// One of a gate's five models (Ov002_BuildModelSlot): its kind, the archive entry it loads, a turn,
// its position (20.12) and its scale.
struct GateModelPart {
    std::int8_t kind = 0;
    std::uint8_t member = 0;
    std::uint16_t turn = 0;
    std::array<std::int32_t, 3> position{};
    std::array<std::int32_t, 3> scale{};
};

struct GateModel {
    std::int8_t key = 0;
    std::array<std::uint8_t, 3> pad{};
    std::array<GateModelPart, 5> parts{};
};

struct World {
    std::string code;
    P2File archive;
    std::vector<WorldRoom> rooms;  // read from entry 0, which is written back as it was
    std::vector<GateModel> gate_models;
    std::vector<std::uint8_t> gate_tail;  // entry 1's bytes past its records (none in the game's)
};

// The game path of world `code`.
std::string world_path(const std::string& code);

// The worlds shipped in the extraction (`mi/wd/wd_*`), by code.
std::vector<std::string> world_codes(const std::filesystem::path& nitrofs);

bool parse_world(const std::vector<std::uint8_t>& file, const std::string& code, World* out, std::string* why);
bool load_world(const std::filesystem::path& nitrofs, const std::string& code, World* out, std::string* why);

std::vector<std::uint8_t> write_gate_models(const World& w);

// The world's file again: entry 1 from its gate models, the collision entries
// in `collisions` (archive member -> data) replaced, every other entry as read.
std::vector<std::uint8_t> write_world(const World& w, const std::map<int, std::vector<std::uint8_t>>& collisions);

// --check-worlds: every world rebuilt with nothing changed and every room's
// collision written back from what was read, each compared with the game's;
// then each room's tree checked and rebuilt (room_collision.h). One line per
// difference and a total; false when anything differs.
bool check_all_worlds(const std::filesystem::path& nitrofs, const std::function<void(const std::string&)>& line);

}  // namespace studio
