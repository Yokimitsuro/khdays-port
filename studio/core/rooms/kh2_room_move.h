// A Days room drawn as a KINGDOM HEARTS II map in the port (docs/KH2_MAP_ROOMS.md): its collision settings
// (graphics/mi/wd/wd_<code>#<member>/collision.kh2map.txt: `map`, `groups`, `fit`, `pin`), the map's floors and walls
// as the port takes them (port/runtime/rooms/kh2_collision.cpp), and the move from the room's frame onto the map's
// that the port puts the room's places through (khdays::assets::days::RoomMove). The pins are found here too.
#pragma once

#include "core/mods/mods.h"
#include "core/rooms/worlds.h"
#include "khdays/assets/days_collision_build.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace studio {

using khdays::assets::days::GroundTriangles;
using khdays::assets::days::Pin;
using khdays::assets::days::RoomMove;
using khdays::assets::days::Similarity;

struct Kh2RoomSettings {
    std::filesystem::path file;  // where they were read (the first mod holding them, in the port's order)
    std::string map;             // `map kh2map/tt03.map`, relative to the mods
    std::uint64_t groups = ~0ULL;
    bool has_fit = false;
    Similarity fit;  // turn in radians
    std::vector<Pin> pins;
    std::vector<khdays::assets::days::Placed> places;  // `place <x> <y> <z> <map x> <map y> <map z>`: put by hand
    std::vector<khdays::assets::days::Grown> growths;  // `grow <x> <y> <z> <factor>`: lengths grown by hand
    std::vector<std::array<double, 6>> drops;          // `drop <x0> <z0> <x1> <z1> [<y0> <y1>]`: the faces left out
    bool has_cutscene = false;                         // `cutscene_frame`: the map's frame in cutscenes (turn radians)
    Similarity cutscene;
    bool has_frame = false;  // `map_frame`: the map's place in the room while the port's maps are not scaled
    khdays::assets::days::MapFrame frame;
    // a model's settings (`mdl/<name>.kh2map.txt`) drawing the map over a room left as the game has it: its
    // `room_frame` read as `fit`, its `map_frame` in place of it in every mode
    bool drawn_only = false;
    std::vector<std::string> lines;  // every line as read, the pins' too
};

// The map's place in the room while the port's KH2 scaled maps are off: `map_frame`, else `cutscene_frame` undone, else
// `fit` undone (port/runtime/rooms/kh2_collision.cpp frame_of)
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

// The settings' text with its pins made `pins`: the old `pin` lines left out, the new ones where the first was (else
// after the last line), every other line as it was.
std::string kh2_room_settings_with_pins(const Kh2RoomSettings& s, const std::vector<Pin>& pins);
// Written into `s.file` (a backup beside it, `.bak`, of what was there); false with the reason.
bool write_kh2_room_pins(const Kh2RoomSettings& s, const std::vector<Pin>& pins, std::string* why);
// The settings' text with its `map_frame` made `frame`: the old line replaced where it was, else put (with a comment)
// after `cutscene_frame`, else after `fit`, else at the end; every other line as it was.
std::string kh2_room_settings_with_frame(const Kh2RoomSettings& s, const khdays::assets::days::MapFrame& frame);
// Written into `s.file` as write_kh2_room_pins writes.
bool write_kh2_room_frame(const Kh2RoomSettings& s, const khdays::assets::days::MapFrame& frame, std::string* why);

// The map's ID_ faces of the groups shown, in the room's units (KH2's x 0.01), as the port classes them
// (kh2::days_collision_material): grounds, walls (stopping the player), ceilings.
struct Kh2MapGeometry {
    std::vector<std::array<std::array<float, 3>, 3>> grounds, walls, ceilings;
    // its own effects' places (its PAX's elements, the room's units: as port/runtime/rooms/kh2_map.cpp places them)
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

// The move the port makes for a room with these settings: their fit and pins, its grounds and the map's.
RoomMove kh2_room_move(const Kh2RoomSettings& s, const std::vector<Pin>& pins, const RoomCollision& room,
                       const Kh2MapGeometry& map);

// The pin finder (docs/KH2_MAP_ROOMS.md, "Pins and heights"): over a grid of the room's floor, its walls near each
// spot aligned to the map's; a spot taken as a pin only where that holds in both directions, agrees with its
// neighbours, bends the floor no more than `stretch` and makes the walls match better overall.
struct PinSearch {
    double step = 2.0, radius = 4.0, tight = 0.08, spacing = 4.0, stretch = 1.3;
    int rounds = 5;
    // the walls compared, map heights; the first above the second (the default): from a metre under the room's lowest
    // floor to three over its highest (rooms on several levels: room 4's run from -7 to 8.6)
    std::array<double, 2> heights{1.0, -1.0};
};
struct PinFound {
    std::vector<Pin> pins;
    double before_median = 0, after_median = 0;  // the room's walls' distance to the map's
    double within_quarter = 0;                   // the share within 0.25 after
    double worst_stretch = 1;
    std::vector<std::string> log;  // a line per round and per spot refused
};
// The walls' match for `pins` (no search): its median and share within 0.25.
PinFound measure_pins(const RoomCollision& room, const Kh2MapGeometry& map, const Similarity& fit,
                      const std::vector<Pin>& pins, const PinSearch& search = {});
PinFound find_pins(const RoomCollision& room, const Kh2MapGeometry& map, const Similarity& fit,
                   const std::vector<Pin>& start, const PinSearch& search = {},
                   const std::atomic<bool>* cancel = nullptr);

}  // namespace studio
