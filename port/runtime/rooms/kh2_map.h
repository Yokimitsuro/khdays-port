// KINGDOM HEARTS II's maps drawn in place of Days's room models, read from the map itself as the game runs
// (docs/KH2_MAPS.md): a game model with settings `graphics/<file>/mdl/<model>.kh2map.txt` has the map it names drawn
// where the room's model would be -- its background culled by its own draw octree and groups as KH2 culls it, its
// skies around the camera -- as the port's own polygons, the room's material and matrices taken. Main thread.
#pragma once

#include <array>
#include <string>

extern "C" {
#include "../../gfx/g3d.h"
#include "../../hal/hal.h" // u32
}

namespace khdays::kh2_map {

// Whether the game model at `file`@`offset` (its DS address's file) has map settings, read once: its draw is the
// map's (or, with `hide`, nothing). A model's settings that cannot be read are said once in the session log.
bool claims(const char *file, u32 offset);

// The claimed draw begins: its matrices kept (the room's place, the camera, the projection).
void begin(const char *file, u32 offset);

// A shape of the claimed draw, `material` the game's as it set it for that shape (and its texture matrix now): a
// `group` model's state read (closed or not).
void shape(const KhdaysG3dMaterial &material);

// The light colour of a model whose draw begins now (its matrices the game's), standing in a KH2 map drawn this game
// frame or the last, as KH2 lights what stands there: the map's colour (0x80 one, `rgb` each channel's factor) of
// the colour collision's face beneath it (docs/KH2_MAPS.md, "The colours and the fog"). False with no such map.
bool light(float rgb[3]);

// Feet on a KH2 map drawn this game frame or the last (KH2's IKAdjust: dk::Octree::intersectLineIk, its ID_'s faces of
// the `ik` bit in the groups shown): the first point of the segment `from`-`to` (Days's world) on one into `hit`. False
// with no such map (the game's collision then) or none met.
bool ik_ray(const std::array<float, 3> &from, const std::array<float, 3> &to, std::array<float, 3> &hit);
// The eye of the camera a KH2 map was drawn with this game frame or the last (Days's world). False with none.
bool camera_eye(std::array<float, 3> &eye);

// It ends: the map drawn with the game's `material` (its attributes: alpha, polygon ID, fog), as begin() placed it.
void end(const KhdaysG3dMaterial &material);

} // namespace khdays::kh2_map
