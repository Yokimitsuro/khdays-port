// How each mesh of one of the game's models is drawn at a frame, as the game's G3D draws it: its node shown
// or hidden (SBC NODE, BVA0), its material's colour and alpha (BMA0), texture (BTP0) and texture matrix
// (the material's own, BTA0) -- the animations of the model's own file named as the shown one
// (docs/STUDIO.md, "Previews").
#pragma once

#include "core/models/game_model.h"

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace studio {

struct GameMeshLook {
    bool shown = true;
    std::array<float, 3> colour{1, 1, 1};  // the material's diffuse: its vertices' before the list's first COLOR
    float alpha = 1.0f;                    // the material's polygon alpha
    std::string texture, palette;          // the palette empty: the material's own
    bool texture_matrix = false;           // `uv` turns its texture coordinates (texels to texels)
    std::array<float, 6> uv{1, 0, 0, 1, 0, 0};
};

// Each of `g`'s meshes at `frame` of the animations named `animation` (empty, or none of that name: at rest).
std::vector<GameMeshLook> game_looks(const GameModel& g, const std::string& animation, float frame);

// The animations only the materials, nodes or textures have (no joint animation of that name), each with
// its frame count, in the order the file has them.
std::vector<std::pair<std::string, int>> look_only_animations(const GameModel& g);

// How many frames the animations named `animation` last (the longest), 0 when none is.
int look_frames(const GameModel& g, const std::string& animation);

}  // namespace studio
