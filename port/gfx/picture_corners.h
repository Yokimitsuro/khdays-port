// A flat picture's rectangle as the four corners khdays_g3d_sequence_polygon takes.
#pragma once

extern "C" {
#include "g3d.h"
}

#include <array>

namespace khdays::render {

constexpr float kPictureTexels = 128.0F; // the picture's 8 x 8 texels over the rectangle, in 16ths

// Clip space: x0, y0 the top left, x1, y1 the bottom right, all of it at the depth z and w.
// Each corner is written out: from a loop that chose a corner's sides by the bits of its number, MSVC 19.52 (/O2)
// left the height out of the lower two, and the picture had none.
inline std::array<KhdaysG3dClipVertex, 4> picture_corners(float x0, float y0, float x1, float y1, float z, float w)
{
    constexpr float white = 63, opaque = 1, far_side = kPictureTexels;
    return {{{x0, y0, z, w, white, white, white, 0, 0, opaque},
             {x1, y0, z, w, white, white, white, far_side, 0, opaque},
             {x1, y1, z, w, white, white, white, far_side, far_side, opaque},
             {x0, y1, z, w, white, white, white, 0, far_side, opaque}}};
}

} // namespace khdays::render
