// One of the game's models drawn into a preview as the game draws it at a frame (core/models/game_looks.h):
// each view's own placement and pictures, the same meshes, colours, alpha and texture coordinates.
#pragma once

#include "core/models/game_looks.h"
#include "preview3d.h"

#include <array>
#include <functional>
#include <string>
#include <vector>

namespace studio {

// A texture in a palette (empty: the material's own) as a picture; rgba null when there is none.
using GamePicture = std::function<PreviewImage(const std::string& texture, const std::string& palette)>;
// Where a posed point and its normal go in the view (moved apart, onto a hand...).
using GamePlace = std::function<void(std::array<float, 3>& position, std::array<float, 3>& normal)>;

// `g`'s meshes posed by `palette`, as `looks` shows them; `cull`: each mesh's back left out when its material
// draws one side.
void draw_game_meshes(Preview& p, const GameModel& g, const std::vector<Mat>& palette,
                      const std::vector<GameMeshLook>& looks, const GamePicture& picture, const GamePlace& place,
                      bool cull);

}  // namespace studio
