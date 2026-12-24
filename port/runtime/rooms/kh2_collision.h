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

// A mod's file a collision is made from as it was looked for: by its name in the mods, where it was found (empty: in
// none), its size and when it was changed.
struct FileRead final {
    std::string relative, path;
    std::uint64_t size = 0;
    std::int64_t changed = 0;
};
FileRead file_read(const std::string &relative, const std::string &path); // (kh2_collision_sizes.cpp)

// The collisions of world `code` (its archive's `members` entries; `unpacked(member)` the game's, as it stores them
// unpacked) the mods' settings replace, by member: each made again, in the game's form. Each made or refused is said
// in the session log. Each is made in its room's own frame, the map put there by its frame (`map_frame`), the room's
// exits and places where Days has them, their heights put on the map's ground. `read`: every file looked for added.
std::map<std::size_t, std::vector<unsigned char>>
replacements(const std::string &code, std::size_t members,
             const std::function<std::vector<unsigned char>(std::size_t)> &unpacked,
             std::vector<FileRead> *read = nullptr);

// How each collision of world `code` replacements made (by member) puts the room's heights on its map's ground
// (docs/KH2_MAP_ROOMS.md); none for a collision whose heights stay.
std::map<std::size_t, std::shared_ptr<const khdays::assets::days::RoomMove>> fits(const std::string &code);
// The move of the room the world `world` (a ModelGroup: GetTrackEntryBase's) holds when it is one of ours and moved.
// Game thread.
std::shared_ptr<const khdays::assets::days::RoomMove> held_move(std::uint32_t world);
// Where map `map` stands in the room of the model `model` drawn as it (its path's `/wd_<code>#<member>/`; its settings'
// `map_frame`): of rooms with that model a cutscene's stage's, else the one the game took up last, else the first's; a
// model in no room's table, any room on that map; none when no room is made from it.
std::optional<khdays::assets::days::MapFrame> map_frame(const std::string &map, const std::string &model);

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
constexpr double kCameraReach = 0.4;
struct BodyRoom final {
    std::uint32_t model = 0;
    double offset[3]{};
    std::vector<BodyFace> faces;
    bool kh1 = false; // made from a KINGDOM HEARTS map (its `map` a KH1 .bin): the player's body KH1's
    // KH1's camera sphere (sub_140196560: its eye pushed onto 40 of KH1's units off what it meets), a figure's size, not
    // the room's: kCameraReach; 0 in a KH2 map's
    double camera_reach = 0.0;
};
// The room the world `world` (a ModelGroup: GetTrackEntryBase's) holds when it is one of ours; none for the game's own.
// Game thread.
std::shared_ptr<const BodyRoom> body_room(std::uint32_t world);
// Whether the camera meets a face of this key
bool camera_face(std::uint16_t key);
// The first camera face of `room` along a line (its space), met from its front; none when it meets none
struct CameraHit final {
    double fraction = 1.0; // along the line, 0 to 1
    const BodyFace *face = nullptr;
};
// `off`: whether one of the game's own faces (a gate's, a col_wall's) is turned off now; without it none of them count
std::optional<CameraHit> camera_line(const BodyRoom &room, const double from[3], const double motion[3],
                                     const std::function<bool(const BodyFace &)> &off = {});
// KH1's camera sphere (`room.camera_reach`): `p` (the room's space) pushed off the camera's faces; whether it moved.
// `off` as camera_line's
bool camera_keep(const BodyRoom &room, double p[3], const std::function<bool(const BodyFace &)> &off = {});
// Whether KH2's body pass takes a face of this key for `who` (KHDAYS_KH2_CAST_PLAYER, _ENEMY): not the game's own
// faces, which Days's own casts keep; whether it is of KH2's kind WALL.
bool body_stops(std::uint16_t key, int who);
bool wall_kind(std::uint16_t key);
// whether it is one of the game's own kept in the room (a gate's, a col_wall's), on and off as Days turns it
bool game_face(std::uint16_t key);
// whether a face of the room is KH2's kind FLOOR (1)
bool floor_kind(std::uint16_t key);
// whether it is a KH1 ground its sweep never pushes a body out of (its type 0), the ground search's alone
bool ground_alone(std::uint16_t key);
// whether `face` of the room blob `model` is a ground of the game's own kept in our room (`keep`: the Bizarre Room's
// bottles' col_btl, a col_wall's top), which the body leaves to Days's casts
bool game_ground(std::uint32_t model, std::uint32_t face);
// The colour Days draws a character in standing at `at` (Days's world) in the room body_room last gave: its ground face
// beneath's RGB555 word (+0x84: func_ov022_020965b8 puts the contact face's in the scene node's +0x104, by which
// NNSi_G3dFuncSbc_MAT scales its materials), 1 white; false with no room, no face under it or its word 0. Game thread.
bool ground_colour_under(const double at[3], float rgb[3]);

} // namespace khdays::kh2_collision
