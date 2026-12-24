// The maps' matrices, corners and triangles.
#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <vector>

#include "map.h"

namespace khdays::kh2_map {

// a * b as column vectors: b first, then a
inline Mat mul(const Mat &a, const Mat &b)
{
    Mat out{};
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r) {
            float sum = 0.0F;
            for (int k = 0; k < 4; ++k)
                sum += a[static_cast<std::size_t>(k * 4 + r)] * b[static_cast<std::size_t>(c * 4 + k)];
            out[static_cast<std::size_t>(c * 4 + r)] = sum;
        }
    return out;
}

// Turns about x, then y, then z (radians): kh2_room.cpp's quaternion's order (Rz Ry Rx), column-major.
inline Mat turn_xyz(float x, float y, float z)
{
    const float cx = std::cos(x), sx = std::sin(x), cy = std::cos(y), sy = std::sin(y), cz = std::cos(z),
                sz = std::sin(z);
    return {cz * cy,
            sz * cy,
            -sy,
            0,
            cz * sy * sx - sz * cx,
            sz * sy * sx + cz * cx,
            cy * sx,
            0,
            cz * sy * cx + sz * sx,
            sz * sy * cx - cz * sx,
            cy * cx,
            0,
            0,
            0,
            0,
            1};
}

// translation * turn * scale
inline Mat place_of(const std::array<float, 3> &t, const Mat &turn, const std::array<float, 3> &s)
{
    Mat m = turn;
    for (int c = 0; c < 3; ++c)
        for (int r = 0; r < 3; ++r)
            m[static_cast<std::size_t>(c * 4 + r)] *= s[static_cast<std::size_t>(c)];
    m[12] = t[0];
    m[13] = t[1];
    m[14] = t[2];
    return m;
}

// A corner's coordinate on an axis (0 x, 1 y, 2 z)
inline float &on_axis(Corner &c, int axis)
{
    return axis == 0 ? c.x : axis == 1 ? c.y : c.z;
}

// Corners between two: each value a share `f` of the way from `a` to `b`
inline Corner between(const Corner &a, const Corner &b, float f)
{
    const auto mix = [f](float u, float v) { return u + (v - u) * f; };
    Corner o = a;
    o.x = mix(a.x, b.x), o.y = mix(a.y, b.y), o.z = mix(a.z, b.z);
    o.s = mix(a.s, b.s), o.t = mix(a.t, b.t);
    o.r = mix(a.r, b.r), o.g = mix(a.g, b.g), o.b = mix(a.b, b.b), o.a = mix(a.a, b.a);
    o.nx = mix(a.nx, b.nx), o.ny = mix(a.ny, b.ny), o.nz = mix(a.nz, b.nz);
    o.ox = mix(a.ox, b.ox), o.oy = mix(a.oy, b.oy), o.oz = mix(a.oz, b.oz), o.os = mix(a.os, b.os);
    o.ot = mix(a.ot, b.ot);
    for (std::size_t k = 0; k < 6; ++k)
        o.grow[k] = mix(a.grow[k], b.grow[k]);
    return o;
}

inline bool in_box(const std::array<float, 6> &b, const Corner &c)
{
    return c.x >= b[0] && c.x <= b[3] && c.y >= b[1] && c.y <= b[4] && c.z >= b[2] && c.z <= b[5];
}

Mat fit_matrix(const std::array<double, 5> &f);
Mat frame_matrix(const khdays::assets::days::MapFrame &f);
Mat affine_inverse(const Mat &m);

std::vector<Corner> cut(const std::vector<Corner> &poly, int axis, float at, bool below);
void fan(const std::vector<Corner> &poly, const Triangle &from, std::vector<Triangle> &out);
std::vector<std::size_t> joined(const std::vector<Triangle *> &triangles);
std::map<std::size_t, PieceShape> shapes_of(const std::vector<Triangle *> &triangles,
                                            const std::vector<std::size_t> &piece_of);

} // namespace khdays::kh2_map
