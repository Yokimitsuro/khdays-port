// Parts of a KINGDOM HEARTS II map taken by a box (the map's settings, docs/KH2_MAPS.md): moved on it (`move_part`),
// copied from another (`copy`), drawn for an object of the game's (`prop`), or cut out of its walls (`hole`).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <istream>
#include <string>
#include <utility>
#include <vector>

#include "khdays/assets/days_collision_build.h"

namespace khdays::kh2_map {

// A settings line's box, each side's lesser end first; false when a number is missing
inline bool read_box(std::istream &words, std::array<float, 6> &box)
{
    for (float &v : box)
        if (!(words >> v))
            return false;
    for (std::size_t a = 0; a < 3; ++a)
        if (box[a] > box[a + 3])
            std::swap(box[a], box[a + 3]);
    return true;
}

// A part's line: `<x0> <y0> <z0> <x1> <y1> <z1> <from x y z> <to x y z> <turn degrees> [scale <x> <y> <z>] [cut] [fade
// <x y z> <x y z>] [tex <n> ...]`: the triangles wholly in the box (`cut`: those across its sides too, cut to it; of
// those pictures alone when named) sized about `from`, turned about y around it, put with it at `to`; `fade`: there,
// in their own colours at the first point and before, black at the second and past it
struct MapPiece final {
    std::array<float, 6> box{};
    khdays::assets::days::GroupMove move;
    std::array<double, 3> scale{1.0, 1.0, 1.0}; // each above 0
    bool cut = false;
    bool fades = false;
    std::array<float, 3> fade_from{}, fade_to{};
    std::vector<int> textures;

    // How much of its colour a corner put at (x, y, z) keeps (`fade`)
    float shade(float x, float y, float z) const
    {
        if (!fades)
            return 1.0F;
        const std::array<float, 3> p{x, y, z};
        float along = 0.0F, whole = 0.0F;
        for (std::size_t a = 0; a < 3; ++a) {
            const float d = fade_to[a] - fade_from[a];
            along += (p[a] - fade_from[a]) * d;
            whole += d * d;
        }
        return 1.0F - std::clamp(along / whole, 0.0F, 1.0F);
    }
    bool takes(int texture) const
    {
        return textures.empty() || std::find(textures.begin(), textures.end(), texture) != textures.end();
    }
    bool holds(float x, float y, float z) const
    {
        return x >= box[0] && x <= box[3] && y >= box[1] && y <= box[4] && z >= box[2] && z <= box[5];
    }
    std::array<double, 3> apply(std::array<double, 3> p) const
    {
        for (std::size_t a = 0; a < 3; ++a)
            p[a] = move.from[a] + (p[a] - move.from[a]) * scale[a];
        return move.apply(p);
    }
    std::array<double, 3> normal(std::array<double, 3> n) const
    {
        for (std::size_t a = 0; a < 3; ++a)
            n[a] /= scale[a];
        const double l = std::hypot(n[0], n[1], n[2]);
        for (double &v : n)
            v = l > 0.0 ? v / l : v;
        return move.turned(n);
    }
};

// The rest of a part's line (from its box on); false when a number is missing, a size not above 0, a word not known
inline bool read_piece(std::istream &words, MapPiece &piece)
{
    double turn = 0.0;
    if (!read_box(words, piece.box))
        return false;
    for (double &v : piece.move.from)
        if (!(words >> v))
            return false;
    for (double &v : piece.move.to)
        if (!(words >> v))
            return false;
    if (!(words >> turn))
        return false;
    piece.move.group = 0;
    piece.move.turn = turn * 3.14159265358979323846 / 180.0;
    for (std::string word; words >> word;) {
        if (word == "scale") {
            if (!(words >> piece.scale[0] >> piece.scale[1] >> piece.scale[2]) ||
                std::min({piece.scale[0], piece.scale[1], piece.scale[2]}) <= 0.0)
                return false;
        } else if (word == "cut") {
            piece.cut = true;
        } else if (word == "fade") {
            for (float &v : piece.fade_from)
                words >> v;
            for (float &v : piece.fade_to)
                words >> v;
            piece.fades = true;
            if (!words || piece.fade_from == piece.fade_to)
                return false;
        } else if (word == "tex") {
            for (int n = 0; words >> n;)
                piece.textures.push_back(n);
            return !piece.textures.empty() && words.eof();
        } else {
            return false;
        }
    }
    return true;
}

// `hole <x|z> <x0> <y0> <z0> <x1> <y1> <z1>`: an opening through the map's walls along x or z: their faces across the
// box cut to its edges, what is inside it gone, its sides made from there to the box's end behind them
struct MapHole final {
    int axis = 2; // the way through
    std::array<float, 6> box{};
};

inline bool read_hole(std::istream &words, MapHole &hole)
{
    std::string axis;
    if (!(words >> axis) || (axis != "x" && axis != "z"))
        return false;
    hole.axis = axis == "x" ? 0 : 2;
    return read_box(words, hole.box);
}

// A polygon cut to one side of a plane across an axis (the side at or under `v` when `below`), as Sutherland-Hodgman
// does. `at(corner)` is the corner's coordinate there, `mix(a, b, f)` the corner a share `f` of the way between two.
template <class P, class At, class Mix>
std::vector<P> cut_across(const std::vector<P> &poly, At at, Mix mix, float v, bool below)
{
    std::vector<P> out;
    for (std::size_t i = 0; i < poly.size(); ++i) {
        P a = poly[i], b = poly[(i + 1) % poly.size()];
        const float va = at(a), vb = at(b);
        const bool ia = below ? va <= v : va >= v, ib = below ? vb <= v : vb >= v;
        if (ia)
            out.push_back(a);
        if (ia != ib) {
            out.push_back(mix(a, b, (v - va) / (vb - va)));
            at(out.back()) = v; // (exactly: the pieces either side meet there)
        }
    }
    return out;
}

// What a hole leaves of a face and takes from it, and the edges its sides go back from
template <class P> struct HoleCut final {
    std::vector<std::vector<P>> left; // the face's polygons about the opening
    std::vector<P> taken;             // what was in it, its front as the face's
    struct Side {
        P a, b;   // along the opening's edge, so that (a, b, b behind, a behind) faces into it
        int axis; // the axis it is across: the opening's width, or 1 its height
        bool low; // at that axis's lesser end
    };
    std::vector<Side> sides;
    float behind = 0.0F; // where the sides end, on the hole's axis
};

// A face cut by `hole`; false when it is not across it (or lies along the way through: a floor, a wall beside it).
// `at(corner, axis)` is the corner's coordinate.
template <class P, class At, class Mix>
bool cut_hole(const MapHole &hole, const std::array<P, 3> &face, At at, Mix mix, HoleCut<P> &out)
{
    const int way = hole.axis, across = way == 0 ? 2 : 0;
    const auto &b = hole.box;
    const auto lo = [&](int axis) { return b[static_cast<std::size_t>(axis)]; };
    const auto hi = [&](int axis) { return b[static_cast<std::size_t>(axis) + 3]; };
    std::array<std::array<float, 3>, 3> c{};
    for (std::size_t k = 0; k < 3; ++k) {
        P corner = face[k];
        for (int a = 0; a < 3; ++a)
            c[k][static_cast<std::size_t>(a)] = at(corner, a);
    }
    float e0[3], e1[3];
    for (std::size_t a = 0; a < 3; ++a)
        e0[a] = c[1][a] - c[0][a], e1[a] = c[2][a] - c[0][a];
    const float n[3] = {e0[1] * e1[2] - e0[2] * e1[1], e0[2] * e1[0] - e0[0] * e1[2], e0[0] * e1[1] - e0[1] * e1[0]};
    const float facing = n[way], length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (std::fabs(facing) <= 0.3F * length)
        return false;
    std::vector<P> rest(face.begin(), face.end());
    for (const int axis : {across, 1})
        for (const bool below : {true, false}) {
            const auto on = [&](P &p) -> float & { return at(p, axis); };
            const float v = below ? lo(axis) : hi(axis);
            std::vector<P> part = cut_across(rest, on, mix, v, below);
            if (part.size() >= 3)
                out.left.push_back(std::move(part));
            rest = cut_across(rest, on, mix, v, !below);
            if (rest.size() < 3)
                return false;
        }
    for (P &p : rest)
        if (at(p, way) < lo(way) || at(p, way) > hi(way))
            return false;
    out.taken = rest;
    out.behind = facing > 0.0F ? lo(way) : hi(way);
    for (std::size_t i = 0; i < rest.size(); ++i) {
        P p = rest[i], q = rest[(i + 1) % rest.size()];
        for (const int axis : {across, 1})
            for (const bool low : {true, false}) {
                const float v = low ? lo(axis) : hi(axis);
                if (std::fabs(at(p, axis) - v) < 1e-4F && std::fabs(at(q, axis) - v) < 1e-4F)
                    out.sides.push_back({p, q, axis, low});
            }
    }
    return true;
}

} // namespace khdays::kh2_map
