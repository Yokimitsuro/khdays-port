// Parts of a KINGDOM HEARTS II map taken by a box (the map's settings, docs/KH2_MAPS.md): moved on it (`move_part`),
// copied from another (`copy`), drawn for an object of the game's (`prop`), or cut out of its walls (`hole`).
#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <istream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "khdays/assets/days_collision_build.h"
#include "khdays/assets/plan_mesh.h"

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

// A piece of joined triangles, as told from its neighbours' by the stem (a trunk's or a bush's middle, x and z) it is of.
// Trees that stand close reach into each other, so the nearest stem is not always a card's own: a card slopes away from
// its own. Of hb32's eleven like trees' 1132 cards, the nearest trunk is another tree's for 26, this rule's for none
// (found by laying one tree's cards on the others': docs/KH2_MAPS.md, Twilight Town's room 9).
struct PieceShape final {
    std::array<double, 2> low{INFINITY, INFINITY}, high{-INFINITY, -INFINITY}; // x and z
    std::array<double, 2> face{}; // x and z of the triangles' normals (by area), each turned up
    double area = 0.0;

    void add(const std::array<std::array<double, 3>, 3> &t)
    {
        for (const auto &c : t)
            for (std::size_t a = 0; a < 2; ++a)
                low[a] = std::fmin(low[a], c[2 * a]), high[a] = std::fmax(high[a], c[2 * a]);
        std::array<double, 3> u{}, v{};
        for (std::size_t a = 0; a < 3; ++a)
            u[a] = t[1][a] - t[0][a], v[a] = t[2][a] - t[0][a];
        const double x = u[1] * v[2] - u[2] * v[1], y = u[2] * v[0] - u[0] * v[2], z = u[0] * v[1] - u[1] * v[0];
        face[0] += y < 0.0 ? -x : x, face[1] += y < 0.0 ? -z : z;
        area += std::sqrt(x * x + y * y + z * z);
    }
    // How far it is from being a stem's: its distance, and three times how far its slope's line passes by (a choice: 2 to
    // 6 tell hb32's apart alike); one that faces nowhere (a trunk all round) by its distance
    double off(const std::array<double, 2> &stem) const
    {
        const double x = (low[0] + high[0]) / 2.0 - stem[0], z = (low[1] + high[1]) / 2.0 - stem[1];
        const double d = std::hypot(x, z), slope = std::hypot(face[0], face[1]);
        if (slope < 0.1 * area || slope <= 0.0)
            return d;
        const bool away = x * face[0] + z * face[1] > 0.0;
        return d + 3.0 * (away ? std::fabs(x * face[1] - z * face[0]) / slope : d);
    }
};

// A place on one axis as `knots <x|y|z> <a> <b> ...` puts it: at a put at b, between knots in proportion, past the ends
// as far as the end knot moves; `slope` how much they stretch it there
inline double knot_place(const std::vector<std::array<double, 2>> &k, double v, double *slope = nullptr)
{
    if (slope != nullptr)
        *slope = 1.0;
    if (k.empty())
        return v;
    if (v <= k.front()[0])
        return v + k.front()[1] - k.front()[0];
    if (v >= k.back()[0])
        return v + k.back()[1] - k.back()[0];
    std::size_t i = 1;
    while (k[i][0] < v)
        ++i;
    const double s = (k[i][1] - k[i - 1][1]) / (k[i][0] - k[i - 1][0]);
    if (slope != nullptr)
        *slope = s;
    return k[i - 1][1] + (v - k[i - 1][0]) * s;
}

// The rest of a `knots <x|y|z> <a> <b> <a> <b> ...` (after the word) into that axis's; false when the axis or a number
// is missing or the knots do not rise both ways in order (a frame's edges kept in their order)
inline bool read_knots(std::istream &words, std::array<std::vector<std::array<double, 2>>, 3> &knots)
{
    std::string axis;
    if (!(words >> axis) || axis.size() != 1 || axis.find_first_of("xyz") != 0)
        return false;
    auto &k = knots[static_cast<std::size_t>(axis[0] - 'x')];
    const auto more = [&words] {
        const int c = (words >> std::ws).peek();
        return c == '-' || c == '.' || (c >= '0' && c <= '9');
    };
    for (std::array<double, 2> ab{}; more(); k.push_back(ab))
        if (!(words >> ab[0] >> ab[1]))
            return false;
    words.clear();
    for (std::size_t i = 1; i < k.size(); ++i)
        if (!(k[i][0] > k[i - 1][0]) || !(k[i][1] > k[i - 1][1]))
            return false;
    return !k.empty();
}

// A part's line: `<x0> <y0> <z0> <x1> <y1> <z1> <from x y z> <to x y z> <turn degrees> [scale <x> <y> <z>] [tilt <deg>]
// [knots <x|y|z> <a> <b> ...] [pins <x> <z> <to x> <to z> ...] [cut] [cutscene] [laid] [joined] [gone] [apart <x> <z>
// ...] [fade <x y z> <x y z>] [tex <n> ...]`: the triangles wholly in the box
// (`cut`: those across its sides too, cut to it; of those pictures alone when named) sized about `from`, tilted about x
// and turned about y around it, put with it at `to`; `fade`: there, in their own colours at the first point and before,
// black at the second and past it; `cutscene`: a copy drawn in cutscenes alone; `joined`: a `move_part`'s pieces of
// joined triangles wholly in the box, one reaching out left whole; `apart`: a copy's pieces of joined triangles (a
// `move_part`'s: with `joined`) that are `from`'s, not of any of those points (one tree of several: PieceShape);
// `light`: a copy's corners lit as the room's own surface in their plane is where they are put; `laid`: a copy of the
// map's own faces made before its parts move and its stretches, moved, stretched and re-laid with the faces about it
struct MapPiece final {
    std::array<float, 6> box{};
    khdays::assets::days::GroupMove move;
    std::array<double, 3> scale{1.0, 1.0, 1.0}; // none 0; below 0, mirrored
    double tilt = 0.0;                          // `tilt <degrees>`: turned about x around `from` after the sizes
    // `knots <x|y|z> <a> <b> <a> <b> ...`: after the move, a place at a on that axis put at b, between knots in
    // proportion, past the ends as far as the end knot moves (each edge of a door's frame on Days's, its jambs unlike
    // KH1's and its depth before the wall unlike its passage's behind it); several lines' axes each their own
    std::array<std::vector<std::array<double, 2>>, 3> knots;
    // Where knots put a coordinate on axis a, and how much they stretch it there
    double knotted(std::size_t a, double v, double *slope = nullptr) const
    {
        return knot_place(knots[a], v, slope);
    }
    // `pins <x> <z> <to x> <to z> ...`: after the knots, the part's plan bent so that each place lands where it goes and
    // what is between follows smoothly (MapWarp's thin plate: a tree's crown on Days's outline)
    khdays::assets::days::MapWarp bend;
    bool cut = false;
    bool cutscene = false;
    bool light = false;
    bool laid = false;                        // `copy ... laid`: taken and put before the parts and the stretches
    bool gone = false;                        // `gone`: taken out, not moved (a lily pad Days has none of)
    bool joined = false;                      // `move_part`: pieces of joined triangles wholly in the box alone
    std::vector<std::array<double, 2>> apart; // the others' stems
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
    // Whether a piece is `from`'s, not another's of `apart`
    bool own(const PieceShape &piece) const
    {
        const double d = piece.off({move.from[0], move.from[2]});
        return std::all_of(apart.begin(), apart.end(), [&](const auto &o) { return d < piece.off(o); });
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
        return knot(placed(p));
    }
    std::array<double, 3> knot(std::array<double, 3> p) const
    {
        for (std::size_t a = 0; a < 3; ++a)
            p[a] = knotted(a, p[a]);
        return bent(p);
    }
    std::array<double, 3> bent(const std::array<double, 3> &p) const
    {
        return bend.pins.empty() ? p : bend.apply_full(p);
    }
    std::array<double, 3> placed(std::array<double, 3> p) const
    {
        for (std::size_t a = 0; a < 3; ++a)
            p[a] = move.from[a] + (p[a] - move.from[a]) * scale[a];
        const double y = p[1] - move.from[1], z = p[2] - move.from[2];
        p[1] = move.from[1] + y * std::cos(tilt) - z * std::sin(tilt);
        p[2] = move.from[2] + y * std::sin(tilt) + z * std::cos(tilt);
        return move.apply(p);
    }
    // Its sizes turn it inside out: its triangles' corners the other way round, to keep their fronts
    bool mirrored() const
    {
        return scale[0] * scale[1] * scale[2] < 0.0;
    }
    // A normal at a place p (before the move): through the sizes, turns, and the knots' stretch where p goes
    std::array<double, 3> normal(std::array<double, 3> n, const std::array<double, 3> &p = {}) const
    {
        for (std::size_t a = 0; a < 3; ++a)
            n[a] /= scale[a];
        const double l = std::hypot(n[0], n[1], n[2]);
        for (double &v : n)
            v = l > 0.0 ? v / l : v;
        const double y = n[1], z = n[2];
        n[1] = y * std::cos(tilt) - z * std::sin(tilt);
        n[2] = y * std::sin(tilt) + z * std::cos(tilt);
        n = move.turned(n);
        const auto at = placed(p);
        for (std::size_t a = 0; a < 3; ++a) {
            double slope = 1.0;
            knotted(a, at[a], &slope);
            n[a] /= slope;
        }
        if (!bend.pins.empty()) { // (through the bend's slopes there)
            constexpr double kStep = 1e-3;
            std::array<double, 3> k = at;
            for (std::size_t a = 0; a < 3; ++a)
                k[a] = knotted(a, k[a]);
            const auto o = bent(k), ox = bent({k[0] + kStep, k[1], k[2]}), oz = bent({k[0], k[1], k[2] + kStep});
            const double xx = (ox[0] - o[0]) / kStep, xz = (ox[2] - o[2]) / kStep;
            const double zx = (oz[0] - o[0]) / kStep, zz = (oz[2] - o[2]) / kStep, det = xx * zz - xz * zx;
            if (det > 1e-6)
                n = {(zz * n[0] - xz * n[2]) / det, n[1], (xx * n[2] - zx * n[0]) / det};
        }
        const double m = std::hypot(n[0], n[1], n[2]);
        for (double &v : n)
            v = m > 0.0 ? v / m : v;
        return n;
    }
};

// The rest of a `pins <x> <z> <to x> <to z> ...` (after the word); false when a number or a third pin is missing, or
// the pins lie on one line
inline bool read_pins(std::istream &words, khdays::assets::days::MapWarp &bend)
{
    std::string all = "-1e6 -1e6 1e6 1e6 1"; // (a plan with no sides: the part alone is bent)
    const auto more = [&words] {
        const int c = (words >> std::ws).peek();
        return c == '-' || c == '.' || (c >= '0' && c <= '9');
    };
    for (std::string one; more() && words >> one;)
        all += " " + one;
    words.clear();
    return khdays::assets::days::parse_map_pins(all, &bend);
}

// The rest of a part's line (from its box on); false when a number is missing, a size is 0, a word not known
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
                piece.scale[0] * piece.scale[1] * piece.scale[2] == 0.0)
                return false;
        } else if (word == "knots") {
            if (!read_knots(words, piece.knots))
                return false;
        } else if (word == "pins") {
            if (!read_pins(words, piece.bend))
                return false;
        } else if (word == "tilt") {
            if (!(words >> piece.tilt))
                return false;
            piece.tilt *= 3.14159265358979323846 / 180.0;
        } else if (word == "cut") {
            piece.cut = true;
        } else if (word == "cutscene") {
            piece.cutscene = true;
        } else if (word == "light") {
            piece.light = true;
        } else if (word == "laid") {
            piece.laid = true;
        } else if (word == "joined") {
            piece.joined = true;
        } else if (word == "gone") {
            piece.gone = true;
        } else if (word == "apart") {
            const auto more = [&words] {
                const int c = (words >> std::ws).peek();
                return c == '-' || c == '.' || (c >= '0' && c <= '9');
            };
            for (std::array<double, 2> at{}; more(); piece.apart.push_back(at))
                if (!(words >> at[0] >> at[1]))
                    return false;
            if (piece.apart.empty())
                return false;
            words.clear();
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
    bool bare = false; // no sides made (a model of the room's fills the opening)
};

inline bool read_hole(std::istream &words, MapHole &hole)
{
    std::string axis;
    if (!(words >> axis) || (axis != "x" && axis != "z"))
        return false;
    hole.axis = axis == "x" ? 0 : 2;
    return read_box(words, hole.box);
}

// `shut <x0> <y0> <z0> <x1> <y1> <z1>`: a flat box (its thinnest axis the plane) whose rectangle is covered by two
// faces laid as the face beside it that holds one of its corners (its picture, colour and packet carried on), before
// the map's parts move and its stretches: a hole in a model whose picture has what was cut out still painted on it
struct MapShut final {
    std::array<float, 6> box{};
    float offset = 0; // `offset <d>`: the faces moved by d along the plane's axis (behind a frame covering them)
    // `poly <u> <v> ...` last: a convex polygon on the plane (its two other axes, x before z) covered in place of the
    // box's rectangle, laid as it would be (a hole's edge round a frame smaller than it)
    std::vector<std::array<float, 2>> poly;
    // `frame <u0> <v0> <u1> <v1>`: that rectangle of the plane left open (a lid lies on it), a strip from each side of
    // the box to it, each laid as the face beside its side and lit between the box's corners
    bool framed = false;
    std::array<float, 4> inner{};
};

// `back_laid <x0> <y0> <z0> <x1> <y1> <z1> from <x|y|z><+|->`: in a thin slab (a door's leaf), the faces facing away
// from that way take the picture of those facing it over them (KH1's back pointing at an unused corner of its page)
struct MapBack final {
    std::array<float, 6> box{};
    int axis = 2;
    float sign = 1.0F;
};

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

// `stretch_lay <x|z> <box> <from> <to> [<from> <to> ...] [across ...] [arch <at> <y> ...] [follow <y>] [tex <n> ...]`:
// what the map has in the box along the axis (cut to it, of those pictures alone when named) laid anew between where
// the stretches take the first range's start and the last one's end: the ranges of its own places end to end, each as
// often as named and turned over when it runs back, all at one size. `across`: so along the other axis too. `arch`: the
// line its surface takes across (a vault's springing, knees and ridge). `follow`: raised whole as the `stretch y` lines
// move that height (else drawn out by them). `light`: each corner lit as the map drawn out is where it is put.
struct MapLay final {
    int axis = 0;
    std::array<float, 6> box{};
    std::vector<std::array<double, 2>> ranges;
    std::vector<std::array<double, 2>> across; // (`across`) ranges along the other axis, laid so too: a floor's slabs
    std::vector<std::array<double, 2>> arch;   // (place on the axis, height), rising along the axis
    double follow = NAN;                       // the height whose rise it takes (`follow`), else none
    bool light = false;                        // (`light`)
    std::vector<int> textures;

    // A piece of what is laid: from the map's places `from` to the room's `to`, raised by `up` at either end
    struct Slab final {
        std::array<double, 2> from{}, to{}, up{};
    };

    bool takes(int texture) const
    {
        return textures.empty() || std::find(textures.begin(), textures.end(), texture) != textures.end();
    }
    // The pieces; `stretched(at, y)` is where the stretches take a place of the axis at that height
    template <class Stretched> std::vector<Slab> slabs(Stretched stretched) const;
};

// A line of (place, height) points by its length along it
class ArchLine final {
public:
    explicit ArchLine(std::vector<std::array<double, 2>> points) : points_(std::move(points)), along_(points_.size())
    {
        for (std::size_t i = 1; i < points_.size(); ++i)
            along_[i] =
                along_[i - 1] + std::hypot(points_[i][0] - points_[i - 1][0], points_[i][1] - points_[i - 1][1]);
    }
    double along(double at) const // (past its ends: its end pieces carried on)
    {
        const std::size_t i = piece([&](std::size_t k) { return at > points_[k][0]; });
        return along_[i] + (at - points_[i][0]) / (points_[i + 1][0] - points_[i][0]) * (along_[i + 1] - along_[i]);
    }
    std::array<double, 2> point(double length) const
    {
        const std::size_t i = piece([&](std::size_t k) { return length > along_[k]; });
        const double f = (length - along_[i]) / (along_[i + 1] - along_[i]);
        return {points_[i][0] + (points_[i + 1][0] - points_[i][0]) * f,
                points_[i][1] + (points_[i + 1][1] - points_[i][1]) * f};
    }
    const std::vector<double> &lengths() const
    {
        return along_;
    }

private:
    template <class Past> std::size_t piece(Past past) const
    {
        std::size_t i = 0;
        while (i + 2 < points_.size() && past(i + 1))
            ++i;
        return i;
    }
    std::vector<std::array<double, 2>> points_;
    std::vector<double> along_;
};

template <class Stretched> std::vector<MapLay::Slab> MapLay::slabs(Stretched stretched) const
{
    std::vector<std::array<double, 2>> own = arch;
    if (own.empty())
        own = {{ranges.front()[0], 0.0}, {ranges.back()[1], 0.0}};
    std::vector<std::array<double, 2>> put = own;
    for (auto &p : put)
        p[0] = stretched(p[0], arch.empty() ? (box[1] + box[4]) / 2.0 : p[1]);
    const ArchLine from(own), to(put);
    double whole = 0.0;
    for (const auto &r : ranges)
        whole += std::fabs(from.along(r[1]) - from.along(r[0]));
    const double start = to.along(stretched(ranges.front()[0], from.point(from.along(ranges.front()[0]))[1]));
    const double end = to.along(stretched(ranges.back()[1], from.point(from.along(ranges.back()[1]))[1]));
    const double size = (end - start) / whole;
    std::vector<Slab> out;
    double laid = start;
    for (const auto &r : ranges) {
        const double a = from.along(r[0]), b = from.along(r[1]), length = std::fabs(b - a) * size;
        // cut where either line bends
        std::vector<double> cuts{0.0, 1.0};
        for (const double knot : from.lengths())
            cuts.push_back((knot - a) / (b - a));
        for (const double knot : to.lengths())
            cuts.push_back((knot - laid) / length);
        std::sort(cuts.begin(), cuts.end());
        double last = 0.0;
        for (const double f : cuts) {
            if (f <= last + 1e-6 || f > 1.0)
                continue;
            Slab s;
            for (std::size_t k = 0; k < 2; ++k) {
                const double at = k == 0 ? last : f;
                const auto p = from.point(a + (b - a) * at), q = to.point(laid + length * at);
                s.from[k] = p[0], s.to[k] = q[0], s.up[k] = q[1] - p[1];
            }
            out.push_back(s);
            last = f;
        }
        laid += length;
    }
    return out;
}

inline bool read_lay(std::istream &words, MapLay &lay)
{
    std::string axis;
    if (!(words >> axis) || (axis != "x" && axis != "z") || !read_box(words, lay.box))
        return false;
    lay.axis = axis == "x" ? 0 : 2;
    std::vector<double> numbers;
    std::string word;
    const auto pairs = [&](std::vector<std::array<double, 2>> &out) {
        numbers.clear();
        for (word.clear(); words >> word;) {
            char *end = nullptr;
            const double v = std::strtod(word.c_str(), &end);
            if (end == word.c_str() || *end != '\0')
                break;
            numbers.push_back(v);
            word.clear();
        }
        for (std::size_t i = 0; i + 1 < numbers.size(); i += 2)
            out.push_back({numbers[i], numbers[i + 1]});
        return !numbers.empty() && numbers.size() % 2 == 0;
    };
    if (!pairs(lay.ranges))
        return false;
    for (const auto &r : lay.ranges)
        if (r[0] == r[1])
            return false;
    if (word == "across") {
        if (!pairs(lay.across) || lay.across.back()[1] <= lay.across.front()[0])
            return false;
        for (const auto &r : lay.across)
            if (r[0] == r[1])
                return false;
    }
    if (word == "arch") {
        if (!pairs(lay.arch) || lay.arch.size() < 2 || !lay.across.empty())
            return false;
        for (std::size_t i = 1; i < lay.arch.size(); ++i)
            if (lay.arch[i][0] <= lay.arch[i - 1][0])
                return false;
    }
    if (word == "follow") {
        word.clear();
        if (!(words >> lay.follow))
            return false;
        words >> word;
    }
    if (word == "light") {
        lay.light = true;
        word.clear();
        words >> word;
    }
    if (word == "tex") {
        for (int n = 0; words >> n;)
            lay.textures.push_back(n);
        return !lay.textures.empty() && words.eof() && lay.ranges.back()[1] > lay.ranges.front()[0];
    }
    return word.empty() && lay.ranges.back()[1] > lay.ranges.front()[0];
}

// A picture named with the ways it goes, `<texture>[:s|:t]` (both) or, where `none` may be, `<texture>:none`: 1 along s,
// 2 along t, 3 both, 0 none; false when it is not one
inline bool read_ways(const std::string &item, bool none, std::pair<int, int> &out)
{
    char *end = nullptr;
    out.first = static_cast<int>(std::strtol(item.c_str(), &end, 10));
    const std::string way(end);
    out.second = way == ":s" ? 1 : way == ":t" ? 2 : way.empty() ? 3 : 0;
    return end != item.c_str() && (out.second != 0 || (none && way == ":none"));
}

// `stretch_still <x0> <y0> <z0> <x1> <y1> <z1> [like <x> <y> <z>] tex <n>[:s|:t] ...`: the triangles wholly in the box
// of those pictures, which tile: drawn out or moved with the rest, their pictures left where they were in the room at
// their own size. `like`: each laid as the triangle holding that place is (a floor whose faces each lay the tiled
// picture a little differently: one laying, no seams where they meet)
struct MapStill final {
    std::array<float, 6> box{};
    bool like = false;
    std::array<float, 3> at{};
    // `like ... tile <w> <h>`: its picture whole repeats to a tile of w along the wall and h up (one laid tile by tile,
    // as KH1's walls, a little short of a whole one each: their tiles' patterns met as in it, not drifting apart)
    std::array<float, 2> tile{};
    std::vector<std::pair<int, int>> textures; // (texture, its ways: 1 s, 2 t)
};

// `repaint <x0> <y0> <z0> <x1> <y1> <z1> <texture> <to>`: a KH1 face of that texture wholly in the box (the map's
// units, before the fit) drawn with another of the map's pictures, laid as that one's faces are (a piece of a carrot
// tile a door's hole would squeeze, plain paper as the wall about it)
struct MapRepaint final {
    std::array<float, 6> box{};
    int from = -1, to = -1;
};

inline bool read_still(std::istream &words, MapStill &still)
{
    std::string word;
    if (!read_box(words, still.box) || !(words >> word))
        return false;
    if (word == "like") {
        still.like = true;
        if (!(words >> still.at[0] >> still.at[1] >> still.at[2] >> word))
            return false;
        if (word == "tile" &&
            !(words >> still.tile[0] >> still.tile[1] >> word && still.tile[0] > 0.0F && still.tile[1] > 0.0F))
            return false;
    }
    if (word != "tex")
        return false;
    for (std::pair<int, int> item; words >> word;) {
        if (!read_ways(word, false, item))
            return false;
        still.textures.push_back(item);
    }
    return !still.textures.empty();
}

// Where a triangle has its picture in the room: at any place of its plane, its s and t there
struct PicturePlace final {
    std::array<float, 3> at{};
    std::array<float, 2> st{};
    std::array<std::array<float, 3>, 2> grow{}; // each one's change over a unit along x, y and z
    int ways = 0;
    bool by_corner = false; // (each corner the picture once where it lies, else its own moved by its growth)
    int source = -1;        // (a by_corner place's triangles as they were)

    float value(std::size_t k, const std::array<float, 3> &p) const
    {
        float v = st[k];
        for (std::size_t a = 0; a < 3; ++a)
            v += grow[k][a] * (p[a] - at[a]);
        return v;
    }
};

// From its corners (place, then s and t); false when it has no area
inline bool picture_place(const std::array<std::array<float, 5>, 3> &c, int ways, PicturePlace &out)
{
    std::array<float, 3> e1{}, e2{};
    for (std::size_t a = 0; a < 3; ++a)
        e1[a] = c[1][a] - c[0][a], e2[a] = c[2][a] - c[0][a], out.at[a] = c[0][a];
    const auto dot = [](const auto &a, const auto &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    const float d11 = dot(e1, e1), d12 = dot(e1, e2), d22 = dot(e2, e2), det = d11 * d22 - d12 * d12;
    if (std::fabs(det) < 1e-12F)
        return false;
    for (std::size_t k = 0; k < 2; ++k) {
        const float v1 = c[1][3 + k] - c[0][3 + k], v2 = c[2][3 + k] - c[0][3 + k];
        const float u = (d22 * v1 - d12 * v2) / det, v = (d11 * v2 - d12 * v1) / det;
        out.st[k] = c[0][3 + k];
        for (std::size_t a = 0; a < 3; ++a)
            out.grow[k][a] = u * e1[a] + v * e2[a];
    }
    out.ways = ways;
    return true;
}

// `move_pieces <from x y z> <to x y z> <turn degrees> [scale <x> <y> <z>] [tilt <deg>] at <x y z> [<x y z> ...]`: each
// piece of joined triangles (a collision's: faces) with a corner at one of those places, moved as a part is; for what
// no box tells from its neighbours (a tree of many pieces under another's crown). `seat <reach>` before `at`: its open
// foot then carried down to the laid ground (kh2_map_seat.h)
struct NamedPieces final {
    MapPiece piece;
    float seat = 0.0F;
    std::vector<std::array<float, 3>> at;
};

// `add_point_faces <texture> [paved] [while <game texture>] <i> <j> <k> ...`: triangles of the `add_points` (their
// numbers from 0); `paved`: a floor, its picture laid by the paving about it (`pave_rings` ...); `while`: of a prop
// (`prop_faces`), drawn only while the game model's texture pattern animation shows that texture
struct PointFaces final {
    int texture = 0;
    bool paved = false;
    std::string during;
    std::vector<std::size_t> points;
};

inline bool read_point_faces(std::istream &words, std::size_t had, PointFaces &faces)
{
    if (!(words >> faces.texture) || faces.texture < 0)
        return false;
    for (words >> std::ws; std::isalpha(words.peek()) != 0; words >> std::ws) {
        std::string word;
        words >> word;
        if (word == "paved" && !faces.paved)
            faces.paved = true;
        else if (word != "while" || !faces.during.empty() || !(words >> faces.during))
            return false;
    }
    for (long i = 0; words >> i;) {
        if (i < 0 || static_cast<std::size_t>(i) >= had)
            return false;
        faces.points.push_back(static_cast<std::size_t>(i));
    }
    return words.eof() && !faces.points.empty() && faces.points.size() % 3 == 0;
}

// The rest of a line's words as places, three numbers each
inline bool read_places(std::istream &words, std::vector<std::array<float, 3>> &at)
{
    std::vector<float> numbers;
    for (float v = 0.0F; words >> v;)
        numbers.push_back(v);
    for (std::size_t i = 0; i + 2 < numbers.size(); i += 3)
        at.push_back({numbers[i], numbers[i + 1], numbers[i + 2]});
    return words.eof() && !numbers.empty() && numbers.size() % 3 == 0;
}

inline bool read_named_pieces(std::istream &words, NamedPieces &named)
{
    std::string part = "0 0 0 1 1 1", word; // (no box of its own)
    while (words >> word && word != "at")
        if (word != "seat")
            part += " " + word;
        else if (!(words >> named.seat) || !(named.seat > 0.0F))
            return false;
    std::istringstream in(part);
    if (word != "at" || !read_piece(in, named.piece) || named.piece.cut || named.piece.light || named.piece.gone ||
        !named.piece.textures.empty())
        return false;
    return read_places(words, named.at);
}

// `hide_pieces [tex <n> ...] at <x y z> ...`: pieces named so that are not drawn (those pictures of theirs alone): a
// ground and walls the settings lay anew (`add_points`)
inline bool read_hidden_pieces(std::istream &words, NamedPieces &named)
{
    named.piece.gone = true;
    std::string word;
    while (words >> word && word != "at") {
        char *end = nullptr;
        const long texture = std::strtol(word.c_str(), &end, 10);
        if (word == "tex" && named.piece.textures.empty())
            continue;
        if (*end != '\0' || texture < 0)
            return false;
        named.piece.textures.push_back(static_cast<int>(texture));
    }
    return word == "at" && read_places(words, named.at);
}

// `hang_piece <piece> <shape> <from x y z> <to x y z> <turn degrees> <tilt degrees> <scale> tex <n> ...`: a placed
// piece of the map's (BOB, by number) drawn with those pictures alone, turned about y, then x, and sized about `from`,
// which goes to `to`; as see-through as that shape of the game's room model now is (eh18's heart moon where Days hangs
// its own, which fades in: docs/KH2_MAPS.md)
struct HungPiece final {
    int piece = -1;
    std::string shape;
    std::array<float, 3> from{}, to{};
    float turn = 0.0F, tilt = 0.0F, scale = 1.0F;
    std::vector<int> textures;

    bool takes(int texture) const
    {
        return std::find(textures.begin(), textures.end(), texture) != textures.end();
    }
    // The matrix (column-major) that moves a place of the map's so
    std::array<float, 16> move() const
    {
        constexpr float kRadians = 3.14159265358979F / 180.0F;
        const float c = std::cos(turn * kRadians) * scale, s = std::sin(turn * kRadians) * scale;
        const float ct = std::cos(tilt * kRadians), st = std::sin(tilt * kRadians);
        std::array<float, 16> m{c, s * st, -s * ct, 0, 0, scale * ct, scale * st, 0, s, -c * st, c * ct, 0, 0, 0, 0, 1};
        for (std::size_t r = 0; r < 3; ++r)
            m[12 + r] = to[r] - (m[r] * from[0] + m[4 + r] * from[1] + m[8 + r] * from[2]);
        return m;
    }
};

inline bool read_hung_piece(std::istream &words, HungPiece &hung)
{
    std::string word;
    if (!(words >> hung.piece >> hung.shape >> hung.from[0] >> hung.from[1] >> hung.from[2] >> hung.to[0] >>
          hung.to[1] >> hung.to[2] >> hung.turn >> hung.tilt >> hung.scale >> word) ||
        hung.piece < 0 || !(hung.scale > 0.0F) || word != "tex")
        return false;
    for (int n = 0; words >> n;)
        hung.textures.push_back(n);
    return !hung.textures.empty() && words.eof();
}

// A collision's `drop_faces` lines before its `move_faces`: a face both name is left out
inline std::vector<NamedPieces> dropped_first(std::vector<NamedPieces> named)
{
    std::stable_partition(named.begin(), named.end(), [](const NamedPieces &f) { return f.piece.gone; });
    return named;
}

// Which of the places each corner is at, within `kNamedNear` (the map's written to a hundredth)
class NamedCorners final {
public:
    static constexpr float kNamedNear = 0.011F;
    explicit NamedCorners(const std::vector<NamedPieces> &all)
    {
        for (std::size_t n = 0; n < all.size(); ++n)
            for (const auto &p : all[n].at)
                cells_[cell(p)].push_back({p, n});
    }
    // The first line naming a corner there, or -1
    int line(const std::array<float, 3> &p) const
    {
        int first = -1;
        for (int i = 0; i < 27; ++i) {
            const auto c = cell(p);
            const auto found = cells_.find({c[0] + i % 3 - 1, c[1] + i / 3 % 3 - 1, c[2] + i / 9 - 1});
            if (found == cells_.end())
                continue;
            for (const auto &[at, n] : found->second)
                if (std::fabs(at[0] - p[0]) < kNamedNear && std::fabs(at[1] - p[1]) < kNamedNear &&
                    std::fabs(at[2] - p[2]) < kNamedNear)
                    first = first < 0 ? static_cast<int>(n) : std::min(first, static_cast<int>(n));
        }
        return first;
    }

private:
    static std::array<long, 3> cell(const std::array<float, 3> &p)
    {
        return {std::lround(p[0] * 20.0F), std::lround(p[1] * 20.0F), std::lround(p[2] * 20.0F)};
    }
    std::map<std::array<long, 3>, std::vector<std::pair<std::array<float, 3>, std::size_t>>> cells_;
};

// A settings file's text with each `include <file>` line's file (under the mod's graphics/, one read by it `read`) in its
// place, so that rooms drawn and collided by one layout share it; a file missing or included within itself is told to
// `missing` and left out. (A line's number in a message then counts the included lines too.)
template <typename Read, typename Missing>
std::string with_includes(const std::string &text, const Read &read, const Missing &missing, int depth = 0)
{
    std::istringstream lines(text);
    std::string out, line;
    while (std::getline(lines, line)) {
        std::istringstream words(line);
        std::string word, file;
        if (!(words >> word) || word != "include") {
            out += line + "\n";
            continue;
        }
        const std::string inside = words >> file && depth < 4 ? read("graphics/" + file) : std::string();
        if (inside.empty())
            missing(file);
        else
            out += with_includes(inside, read, missing, depth + 1);
    }
    return out;
}

// The actor a settings line names: `<name>`, or `<name>:<n>` for the nth of that name (from 1: an area's blocks that are
// one piece placed several times)
template <typename Actors> auto named_actor(const Actors &actors, const std::string &name)
{
    const auto mark = name.find(':');
    const std::string plain = name.substr(0, mark);
    int nth = mark == std::string::npos ? 1 : std::atoi(name.c_str() + mark + 1);
    return std::find_if(actors.begin(), actors.end(), [&](const auto &a) { return a.name == plain && --nth == 0; });
}

// The ground of a map before `lay_ground ... flat` laid it, for what meets it (a rim's side, a wall's foot) to go with
// it: whether a place is on it. Its triangles by the squares of the floor plan they reach
class GroundMet final {
public:
    using Point = std::array<double, 3>;
    explicit GroundMet(const std::vector<std::array<Point, 3>> &ground) : ground_(ground)
    {
        for (std::size_t i = 0; i < ground.size(); ++i) {
            const auto &g = ground[i];
            const auto lo = [&](std::size_t k) { return std::min({g[0][k], g[1][k], g[2][k]}) - kNear; };
            const auto hi = [&](std::size_t k) { return std::max({g[0][k], g[1][k], g[2][k]}) + kNear; };
            for (int x = cell(lo(0)); x <= cell(hi(0)); ++x)
                for (int z = cell(lo(2)); z <= cell(hi(2)); ++z)
                    cells_[{x, z}].push_back(i);
        }
    }
    bool holds(const Point &p) const
    {
        const auto here = cells_.find({cell(p[0]), cell(p[2])});
        return here != cells_.end() &&
               std::any_of(here->second.begin(), here->second.end(), [&](std::size_t i) { return on(ground_[i], p); });
    }

private:
    static constexpr double kNear = 0.02;
    static int cell(double v)
    {
        return static_cast<int>(std::floor(v));
    }
    static bool on(const std::array<Point, 3> &g, const Point &p)
    {
        const auto turn = [](const Point &a, const Point &b, const Point &c) {
            return (b[0] - a[0]) * (c[2] - a[2]) - (b[2] - a[2]) * (c[0] - a[0]);
        };
        const double all = turn(g[0], g[1], g[2]);
        double y = 0.0;
        for (std::size_t k = 0; k < 3; ++k) {
            const Point &a = g[(k + 1) % 3], &b = g[(k + 2) % 3];
            const double share = turn(p, a, b) / all;
            if (share * std::fabs(all) < -kNear * std::hypot(b[0] - a[0], b[2] - a[2]))
                return false;
            y += share * g[k][1];
        }
        return std::fabs(y - p[1]) < kNear;
    }
    const std::vector<std::array<Point, 3>> &ground_;
    std::map<std::array<int, 2>, std::vector<std::size_t>> cells_;
};

} // namespace khdays::kh2_map
