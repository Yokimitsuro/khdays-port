// A room's collision made from a KINGDOM HEARTS II map's own as the game reads the world (docs/KH2_MAPS.md, "The
// collision"): a member of mi/wd/wd_<code> with settings graphics/mi/wd/wd_<code>#<member>/collision.kh2map.txt
// is built again from the map's ID_ (its floors and walls by KH2's flags, its shown groups) over the game's own,
// whose markers, records, exits and walls that open no new face takes are kept. Main thread.
#pragma once

#include <cstddef>
#include <functional>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "khdays/assets/days_collision_build.h"

namespace khdays::kh2_collision {

// The collisions of world `code` (its archive's `members` entries; `unpacked(member)` the game's, as it stores them
// unpacked) the mods' settings replace, by member: each made again, in the game's form. Each made or refused is said
// in the session log. `framed`: each made in its room's own frame, the map put there by its frame (map_frame), the
// room's exits and places as they are (the maps not scaled); else onto the map at KH2's scale, the room moved onto it.
std::map<std::size_t, std::vector<unsigned char>>
replacements(const std::string &code, std::size_t members,
             const std::function<std::vector<unsigned char>(std::size_t)> &unpacked, bool framed = false);

// How each collision of world `code` replacements made (by member) moves the room's own frame onto its map's (its `fit`
// and `pin`s, docs/KH2_MAP_ROOMS.md); none for a collision not moved.
std::map<std::size_t, std::shared_ptr<const khdays::assets::days::RoomMove>> fits(const std::string &code,
                                                                                  bool framed = false);
// The move of the room the world `world` (a ModelGroup: GetTrackEntryBase's) holds when it is one of ours and moved.
// Game thread.
std::shared_ptr<const khdays::assets::days::RoomMove> held_move(std::uint32_t world);
// The frame a map is drawn by (undone) while a cutscene keeps a room's own places: the settings' `cutscene_frame` of a
// room made from map `map`, else that room's fit (rooms sharing a map share them: tt04's rooms 2 and 3, tt08's 6 and 7);
// none when no moved room is made from it.
std::optional<khdays::assets::days::Similarity> cutscene_frame(const std::string &map);
// Where map `map` stands in its room while the maps are not scaled (its settings' `map_frame`, else its cutscene frame
// undone): the room's the game took up last on that map, else the first's; none when no room is made from it.
std::optional<khdays::assets::days::MapFrame> map_frame(const std::string &map);
// The move of the room made from map `map` (its fit and pins, as gameplay moves its places): the first such room's;
// none when no moved room is made from it.
std::shared_ptr<const khdays::assets::days::RoomMove> map_move(const std::string &map);

// A room of ours as KH2's body pass reads it (kh2_body.cpp): its faces in the room model's space (Days's units, y up),
// with their keys; what a place adds to be in that space.
struct BodyFace final {
    std::uint32_t ref = 0; // the face in the game's blob (what the game's hit records name)
    int list = 0;          // ground, wall, ceiling
    std::uint16_t key = 0;
    int count = 0; // corners
    double n[3]{}, d = 0.0;
    double v[4][3]{};
    double lo[3]{}, hi[3]{};
};
struct BodyRoom final {
    std::uint32_t model = 0;
    double offset[3]{};
    std::vector<BodyFace> faces;
};
// The room the world `world` (a ModelGroup: GetTrackEntryBase's) holds when it is one of ours; none for the game's own.
// Game thread.
std::shared_ptr<const BodyRoom> body_room(std::uint32_t world);
// Whether KH2's body pass takes a face of this key for `who` (KHDAYS_KH2_CAST_PLAYER, _ENEMY): not the game's own
// faces, which Days's own casts keep; whether it is of KH2's kind WALL.
bool body_stops(std::uint16_t key, int who);
bool wall_kind(std::uint16_t key);
// whether a face of the room is KH2's kind FLOOR (1)
bool floor_kind(std::uint16_t key);

} // namespace khdays::kh2_collision
