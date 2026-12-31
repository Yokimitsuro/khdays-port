// A Days room drawn as a KINGDOM HEARTS II map in the port (docs/KH2_MAP_ROOMS.md): its collision settings
// (graphics/mi/wd/wd_<code>#<member>/collision.kh2map.txt: `map`, `groups`, `map_frame`), the map's floors and walls
// as the port takes them (port/runtime/rooms/kh2_collision.cpp), put in the room by its frame, and the heights the
// port puts the room's places at on the map's ground (khdays::assets::days::RoomMove).
#pragma once

#include "core/mods/mods.h"
#include "core/rooms/worlds.h"
#include "khdays/assets/days_collision_build.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace studio {

using khdays::assets::days::GroundTriangles;
using khdays::assets::days::RoomMove;

struct Kh2RoomSettings {
    std::filesystem::path file;  // where they were read (the first mod holding them, in the port's order)
    std::string map;             // `map kh2map/tt03.map`, relative to the mods
    std::uint64_t groups = ~0ULL;
    std::vector<khdays::assets::days::Placed> places;  // `place <x> <y> <z> <map x> <map y> <map z>`: put by hand
    std::vector<std::array<double, 6>> drops;          // `drop <x0> <z0> <x1> <z1> [<y0> <y1>]`: the faces left out
    bool has_frame = false;                            // `map_frame`: the map's place in the room
    khdays::assets::days::MapFrame frame;
    // a model's settings (`mdl/<name>.kh2map.txt`) drawing the map over a room left as the game has it, its places
    // and collision the game's: its `room_frame` (scale, turn degrees, x, y, z: the room onto the map) undone, else
    // its `map_frame`
    bool drawn_only = false;
    bool has_room_frame = false;
    std::array<double, 5> room_frame{1.0, 0.0, 0.0, 0.0, 0.0};
    std::vector<std::string> lines;  // every line as read
};

// The map's place in the room: `map_frame`, else a model's `room_frame` undone (port/runtime/rooms/kh2_map/draw.cpp
// begin)
khdays::assets::days::MapFrame kh2_room_frame(const Kh2RoomSettings& s);

// A file at `relative` in the first of `mods` holding it (the port's order); empty when none does.
std::filesystem::path find_in_mods(const std::vector<Mod>& mods, const std::string& relative);

// The relative path of a world member's collision settings.
std::string kh2_room_settings_path(const std::string& code, int member);

// The settings of world `code`'s collision member `member` in the first of `mods` holding them; false when none does
// (`why` empty) or they cannot be read.
bool find_kh2_room_settings(const std::vector<Mod>& mods, const std::string& code, int member, Kh2RoomSettings* out,
                            std::string* why);

// A room with no KH2 collision whose map is only drawn: the first settings of one of its models (`members`, in the
// room's order) naming a `map` with a `room_frame` or `map_frame`, from the first of `mods` holding them; false when
// none does (`why` empty) or they cannot be read.
bool find_kh2_drawn_settings(const std::vector<Mod>& mods, const std::string& code, const std::vector<int>& members,
                             Kh2RoomSettings* out, std::string* why);
bool parse_kh2_room_settings(const std::string& text, Kh2RoomSettings* out, std::string* why);

// The settings' text with its `map_frame` made `frame`: the old line replaced where it was, else put (with a comment)
// after `room_frame`, else after `map`, else at the end; every other line as it was.
std::string kh2_room_settings_with_frame(const Kh2RoomSettings& s, const khdays::assets::days::MapFrame& frame);
// Written into `s.file` (a backup beside it, `.bak`, of what was there); false with the reason.
bool write_kh2_room_frame(const Kh2RoomSettings& s, const khdays::assets::days::MapFrame& frame, std::string* why);

// The map's ID_ faces of the groups shown, in the room's units (KH2's x 0.01), as the port classes them
// (kh2::days_collision_material): grounds, walls (stopping the player), ceilings.
struct Kh2MapGeometry {
    std::vector<std::array<std::array<float, 3>, 3>> grounds, walls, ceilings;
    // its own effects' places (its PAX's elements, the room's units: as port/runtime/rooms/kh2_map/draw.cpp places
    // them)
    std::vector<std::array<float, 3>> effects;
};
bool load_kh2_map_geometry(const std::vector<Mod>& mods, const std::string& map, std::uint64_t groups,
                           Kh2MapGeometry* out, std::string* why);
bool kh2_map_geometry(const std::vector<std::uint8_t>& map_file, std::uint64_t groups, Kh2MapGeometry* out,
                      std::string* why);
// The map's faces wholly in one of `drops` (x0 z0 x1 z1 y0 y1 on the map, the room's units) left out, as the port leaves them
// out of the collision it makes (`drop` in the settings).
void drop_kh2_faces(Kh2MapGeometry* map, const std::vector<std::array<double, 6>>& drops);

// A room's grounds (its own frame) as RoomMove takes them.
GroundTriangles room_ground_triangles(const RoomCollision& c);

// The map's geometry put in the room by `frame` (its corners and effects, as the port puts the map's collision).
Kh2MapGeometry framed_kh2_map(const Kh2MapGeometry& map, const khdays::assets::days::MapFrame& frame);

// The move the port makes for a room with these settings (`framed`: the map in the room, framed_kh2_map): the room's
// grounds and the map's, its `place`s framed as the map is; none for a map only drawn (the game's own places).
RoomMove kh2_room_move(const Kh2RoomSettings& s, const RoomCollision& room, const Kh2MapGeometry& framed);

}  // namespace studio
