#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "khdays/assets/gltf_export.h"  // Scene
#include "khdays/assets/kh2_map.h"      // PieceMotion
#include "khdays/assets/texture.h"      // DecodedTexture

namespace khdays::assets::kh2 {

// A KH2 map made into a scene for glTF, in KH2's units and axes (Days's room
// is the same axes at 0.01 of the size): the background, the skies and each
// placed piece with its motion; textures from the remastered pictures, their
// used region, scroll and frames.
struct Room final {
    Scene scene;
    std::vector<std::string> report;  // what was left out or is not played, for the player
};

// A picture the scene names, handed over as it is made (file name beside the
// .gltf, picture) so the caller writes it without all of them in memory.
using PictureSink = std::function<void(const std::string& file, const DecodedTexture& picture)>;

// `data` a .map; `hd_folder` its remastered pictures (-N.dds); `name` the map's
// (tt02), which begins its pictures' file names. Throws std::runtime_error
// when the map cannot be read.
Room room_model(const std::uint8_t* data, std::size_t size, const std::filesystem::path& hd_folder,
                const std::string& name, const PictureSink& write_picture);

// How an object is made: pictures put in place of some of its remastered ones (by N), the pose it is made in
// (a motion's first frame; else its bones' rest) and a turn about the up axis (degrees).
struct ObjectOptions final {
    std::map<int, std::filesystem::path> pictures;
    std::optional<PieceMotion> pose;
    float turn = 0.0F;
};

// A KH2 object (obj/<name>.mdlx: a BAR holding its model and its textures) made into a scene for glTF, in
// KH2's units and the models' axes (as a map's pieces): a node per bone (j0, j1, ... under the object's own,
// named `name` in lower case and turned as `options` say), its mesh skinned to them; its textures from the
// remastered pictures (-N.dds) in `hd_folder`. Throws std::runtime_error when it is not an object model.
Room object_model(const std::uint8_t* data, std::size_t size, const std::filesystem::path& hd_folder,
                  const std::string& name, const PictureSink& write_picture, const ObjectOptions& options = {});

// The map's own floors and walls (its ID_ collision) as a scene in the map's units and axes, like its
// model, for a room change to make the room's collision from: a face that stops no character nor attack left
// out, the others by material, each named as a room's export names them -- the list Days's builder puts it in
// by its facing (`ground`, `wall` or `ceiling`), then `nohit` for a wall that stops characters but not attacks
// (KH2's invisible walls: Days's attacks and camera go through those) and `slide` for a KH2 wall that faces up (one
// stands on no wall: Days lets no jump land on it); walls drawn from both sides, grounds and ceilings from
// their own. Throws std::runtime_error when the map has none.
Scene collision_scene(const std::uint8_t* data, std::size_t size, const std::string& name);

// What a face of a map's ID_ is in Days's one collision for everyone: "" left out -- it stops no character nor
// attack (one for feet alone, `ik`: dk::Octree::intersectLineIk; for a ledge hung from, `dangle`), or it is a step (kind 4:
// dk::OctCollFile::collisionSphere leaves steps out of every body's test, they are for feet and attacks) -- else
// "ground", "wall" or "ceiling" by its facing (one that stops attacks alone a wall only: no body stands on it), a wall
// that stops characters but not attacks "wall nohit", a ground of kind wall "ground slide" (docs/KH2_ENEMIES.md, "A KH2
// room's floors and walls"). `chosen`: the game picks the faces each cast takes by who casts (docs/KH2_MAPS.md, "The
// collision"), so one that stops attacks alone is kept whatever its facing.
std::string days_collision_material(const CollisionFace& f, bool chosen = false);

}  // namespace khdays::assets::kh2
