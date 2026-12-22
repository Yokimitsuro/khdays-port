// `waves`: the two see-through strips KH1 lays where its pirate ship meets the sea (pp00_02: one standing on the hull,
// one flat on the water about it), made about the game's own rocks (`game_shapes`, docs/KH2_MAPS.md).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <istream>
#include <string>
#include <vector>

#include "kh2_map_shapes.h"

namespace khdays::kh2_map {

// `waves <the hull's texture> <wide> <tall> <the water's texture> <wide> <out> <shape> ...`: a picture's width along
// the rock, and how far the strip goes up it or out from it (the map's units)
struct ShapeWaves final {
    std::array<int, 2> texture{-1, -1};
    std::array<float, 2> wide{}, reach{};
    std::vector<std::string> shapes;

    bool names(const std::string &shape) const
    {
        return std::find(shapes.begin(), shapes.end(), shape) != shapes.end();
    }
};

inline bool read_shape_waves(std::istream &words, ShapeWaves &out)
{
    for (std::size_t s = 0; s < 2; ++s)
        if (!(words >> out.texture[s] >> out.wide[s] >> out.reach[s]) || out.texture[s] < 0 || out.wide[s] <= 0.0F ||
            out.reach[s] <= 0.0F)
            return false;
    for (std::string shape; words >> shape;)
        out.shapes.push_back(shape);
    return !out.shapes.empty();
}

// A strip's two ends, at the waterline and away from it, as the map's own has them: where its picture is, its colour
struct WaveEnd final {
    float picture = 0.0F;
    std::array<float, 3> colour{1.0F, 1.0F, 1.0F};
};
using WaveEnds = std::array<WaveEnd, 2>;

struct WaveCorner final {
    std::array<float, 3> at{};
    float along = 0.0F, across = 0.0F; // over the picture, 0 to 1
    std::array<float, 3> colour{};
    float alpha = 0.0F;
};
using WaveTriangle = std::array<WaveCorner, 3>;

// Where the rocks meet the water, a line a rock: its points in order, the rock on their left seen from above
struct WaterLine final {
    std::vector<std::array<float, 2>> at; // x, z
    std::vector<float> start;             // how far along it each is
    std::vector<float> steep;             // how upright the rock is there, 1 a wall
    float length = 0.0F;
    bool closed = false;
    std::size_t low = 0, high = 0; // its points of the least and the most z

    std::size_t sides() const
    {
        return closed ? at.size() : at.size() - 1;
    }
    float end(std::size_t k) const
    {
        return k + 1 < start.size() ? start[k + 1] : length;
    }
    std::array<float, 2> point(std::size_t k, float f) const
    {
        const auto &a = at[k], &b = at[(k + 1) % at.size()];
        return {a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f};
    }
    // The nearest place on it: how far along, and (`off`) how far from it
    float nearest(const std::array<float, 2> &p, float &off) const
    {
        float best = 0.0F;
        off = INFINITY;
        for (std::size_t k = 0; k < sides(); ++k) {
            const auto a = point(k, 0.0F), b = point(k, 1.0F);
            const float x = b[0] - a[0], z = b[1] - a[1];
            const float f =
                std::clamp(((p[0] - a[0]) * x + (p[1] - a[1]) * z) / std::max(x * x + z * z, 1e-9F), 0.0F, 1.0F);
            const float d = std::hypot(p[0] - a[0] - x * f, p[1] - a[1] - z * f);
            if (d < off - 1e-5F)
                off = d, best = start[k] + (end(k) - start[k]) * f;
        }
        return best;
    }
    float steepness(float along) const
    {
        for (std::size_t k = 0; k < sides(); ++k)
            if (along <= end(k) + 1e-4F) {
                const float f = std::clamp((along - start[k]) / std::max(end(k) - start[k], 1e-6F), 0.0F, 1.0F);
                return steep[k] + (steep[(k + 1) % steep.size()] - steep[k]) * f;
            }
        return steep.empty() ? 1.0F : steep.back();
    }
};

// A triangle's part between two heights
inline std::vector<std::array<float, 3>> wave_band(const ShapeTriangle &t, float from, float to)
{
    std::vector<std::array<float, 3>> p{t[0].at, t[1].at, t[2].at};
    for (const auto &[height, over] : {std::pair{from, true}, std::pair{to, false}}) {
        std::vector<std::array<float, 3>> kept;
        const auto in = [&](const std::array<float, 3> &v) { return over ? v[1] >= height : v[1] <= height; };
        for (std::size_t k = 0; k < p.size(); ++k) {
            const auto &a = p[k], &b = p[(k + 1) % p.size()];
            if (in(a))
                kept.push_back(a);
            if (in(a) == in(b))
                continue;
            const float f = (height - a[1]) / (b[1] - a[1]);
            kept.push_back({a[0] + (b[0] - a[0]) * f, height, a[2] + (b[2] - a[2]) * f});
        }
        p = std::move(kept);
    }
    return p;
}

inline std::array<float, 3> wave_normal(const ShapeTriangle &t)
{
    std::array<float, 3> e{}, f{}, n{};
    for (std::size_t k = 0; k < 3; ++k)
        e[k] = t[1].at[k] - t[0].at[k], f[k] = t[2].at[k] - t[0].at[k];
    for (std::size_t k = 0; k < 3; ++k)
        n[k] = e[(k + 1) % 3] * f[(k + 2) % 3] - e[(k + 2) % 3] * f[(k + 1) % 3];
    const float size = std::hypot(n[0], n[1], n[2]);
    for (float &v : n)
        v = size > 0.0F ? v / size : 0.0F;
    return n;
}

inline std::vector<WaterLine> water_lines(const std::vector<ShapeMesh> &meshes, const ShapeWaves &want, float water)
{
    struct Side final {
        std::size_t a = 0, b = 0;
        float steep = 1.0F;
        bool taken = false;
    };
    std::vector<std::array<float, 2>> points;
    std::vector<Side> sides;
    const auto point = [&](const std::array<float, 3> &p) {
        std::size_t k = 0;
        while (k < points.size() && std::hypot(points[k][0] - p[0], points[k][1] - p[2]) > 0.02F)
            ++k;
        if (k == points.size())
            points.push_back({p[0], p[2]});
        return k;
    };
    for (const ShapeMesh &m : meshes)
        for (const ShapeTriangle &t : m.triangles) {
            if (!want.names(m.name))
                break;
            const auto band = wave_band(t, water, INFINITY);
            for (std::size_t k = 0; band.size() > 2 && k < band.size(); ++k) {
                const auto &a = band[k], &b = band[(k + 1) % band.size()];
                if (std::fabs(a[1] - water) > 1e-3F || std::fabs(b[1] - water) > 1e-3F)
                    continue;
                const float up = wave_normal(t)[1];
                const Side s{point(a), point(b), std::sqrt(std::max(1.0F - up * up, 0.0F))};
                const auto same = [&](const Side &o) {
                    return (o.a == s.a && o.b == s.b) || (o.a == s.b && o.b == s.a);
                };
                if (s.a != s.b && s.steep > 0.1F && std::find_if(sides.begin(), sides.end(), same) == sides.end())
                    sides.push_back(s);
            }
        }
    std::vector<WaterLine> out;
    const auto follow = [&](std::size_t first) {
        WaterLine line;
        for (std::size_t s = first; s < sides.size();) {
            Side &side = sides[s];
            side.taken = true;
            line.at.push_back(points[side.a]);
            line.start.push_back(line.length);
            line.steep.push_back(side.steep);
            line.length += std::hypot(points[side.b][0] - points[side.a][0], points[side.b][1] - points[side.a][1]);
            line.closed = side.b == sides[first].a;
            s = 0;
            while (s < sides.size() && (line.closed || sides[s].taken || sides[s].a != side.b))
                ++s;
            if (s == sides.size() && !line.closed) {
                line.at.push_back(points[side.b]);
                line.start.push_back(line.length);
                line.steep.push_back(side.steep);
            }
        }
        const std::vector<float> own = line.steep; // (a point's the two sides' at it)
        for (std::size_t k = 0; k < own.size(); ++k)
            line.steep[k] = (own[k] + own[k > 0 ? k - 1 : line.closed ? own.size() - 1 : 0]) * 0.5F;
        for (std::size_t k = 1; k < line.at.size(); ++k) {
            line.low = line.at[k][1] < line.at[line.low][1] ? k : line.low;
            line.high = line.at[k][1] > line.at[line.high][1] ? k : line.high;
        }
        out.push_back(std::move(line));
    };
    for (std::size_t s = 0; s < sides.size(); ++s) // (an open line from its end)
        if (std::find_if(sides.begin(), sides.end(), [&](const Side &o) { return o.b == sides[s].a; }) == sides.end())
            follow(s);
    for (std::size_t s = 0; s < sides.size(); ++s)
        if (!sides[s].taken)
            follow(s);
    return out;
}

// The strip on the hull runs the same way past both sides of the ship (toward more z, its picture coming to less of its
// length). A rock's: whole pictures from its least z to its most, down both its sides. How many are passed at `along`:
inline float waves_passed(const WaterLine &line, float along, float wide)
{
    float passed = along, side = line.length;
    if (line.closed) {
        const auto round = [&](float v) { return v < 0.0F ? v + line.length : v; };
        const float fore = round(line.start[line.high] - line.start[line.low]);
        passed = round(along - line.start[line.low]);
        side = fore;
        if (passed > fore)
            passed = line.length - passed, side = line.length - fore;
    } else if (line.at.back()[1] < line.at.front()[1]) {
        passed = line.length - along;
    }
    return std::max(std::round(side / wide), 1.0F) * passed / std::max(side, 1e-6F);
}

// The hull's swell and fade twice a picture (its corners' alpha: 1 a little after a rib, 0 at the next)
constexpr float kWaveRise = 0.1F; // of a picture
inline float wave_swell(float pictures)
{
    const float at = pictures - std::floor(pictures * 2.0F) * 0.5F;
    return std::clamp(at < kWaveRise ? at / kWaveRise : (0.5F - at) / (0.5F - kWaveRise), 0.0F, 1.0F);
}

// An open line's end (a rock whose back is missing): the waves clear there
inline float wave_end(const WaterLine &line, float along)
{
    return line.closed ? 1.0F : std::clamp(std::min(along, line.length - along) / 2.0F, 0.0F, 1.0F);
}

inline WaveCorner wave_corner(const std::array<float, 3> &at, float along, float off, const WaveEnds &ends, float alpha)
{
    WaveCorner c;
    c.at = at, c.along = along, c.alpha = alpha;
    c.across = ends[0].picture + (ends[1].picture - ends[0].picture) * off;
    for (std::size_t k = 0; k < 3; ++k)
        c.colour[k] = ends[0].colour[k] + (ends[1].colour[k] - ends[0].colour[k]) * off;
    return c;
}

// The strip on the rocks: their own faces again just over the water, cut where the waves' swell turns, no
// higher than `share` of the strip (the picture is clear over it)
inline std::vector<WaveTriangle> hull_waves(const std::vector<ShapeMesh> &meshes, const std::vector<WaterLine> &lines,
                                            const ShapeWaves &want, float water, const WaveEnds &ends, float share)
{
    struct Point final {
        std::array<float, 3> at{};
        float along = 0.0F, pictures = 0.0F;
    };
    std::vector<WaveTriangle> out;
    for (const ShapeMesh &m : meshes)
        for (const ShapeTriangle &t : m.triangles) {
            if (!want.names(m.name))
                break;
            const auto normal = wave_normal(t);
            const auto band = wave_band(t, water, water + want.reach[0] * share);
            if (band.size() < 3 || std::fabs(normal[1]) > 0.995F)
                continue;
            std::array<float, 2> middle{};
            for (const auto &p : band)
                middle[0] += p[0] / static_cast<float>(band.size()),
                    middle[1] += p[2] / static_cast<float>(band.size());
            const WaterLine *line = nullptr;
            float least = INFINITY, off = 0.0F;
            for (const WaterLine &l : lines)
                if (l.nearest(middle, off); off < least)
                    least = off, line = &l;
            if (line == nullptr || least > want.reach[0] * 2.0F)
                continue;
            std::vector<Point> left;
            const float own = waves_passed(*line, line->nearest(middle, off), want.wide[0]);
            float least_is = INFINITY, most = -INFINITY;
            for (const auto &p : band) {
                const float along = line->nearest({p[0], p[2]}, off);
                float pictures = waves_passed(*line, along, want.wide[0]);
                pictures += std::round(own - pictures); // (the turn nearest its middle's)
                least_is = std::min(least_is, pictures), most = std::max(most, pictures);
                left.push_back({p, along, pictures});
            }
            const auto add = [&](const std::vector<Point> &piece) {
                std::vector<WaveCorner> made;
                for (const Point &p : piece) {
                    const float tall = want.reach[0] * std::max(line->steepness(p.along), 0.3F);
                    made.push_back(wave_corner(p.at, -p.pictures, std::clamp((p.at[1] - water) / tall, 0.0F, 1.0F),
                                               ends, wave_swell(p.pictures) * wave_end(*line, p.along)));
                }
                for (std::size_t k = 1; k + 1 < made.size(); ++k)
                    out.push_back({made[0], made[k], made[k + 1]});
            };
            const float first = std::floor(least_is * 2.0F) * 0.5F;
            for (int n = 0; first + 0.5F * static_cast<float>(n / 2) < most && left.size() > 2; ++n) {
                const float turn = first + 0.5F * static_cast<float>(n / 2) + (n % 2 != 0 ? kWaveRise : 0.0F);
                if (turn <= least_is + 1e-4F || turn >= most - 1e-4F)
                    continue;
                std::vector<Point> before, after;
                for (std::size_t k = 0; k < left.size(); ++k) {
                    const Point &a = left[k], &b = left[(k + 1) % left.size()];
                    (a.pictures < turn ? before : after).push_back(a);
                    if ((a.pictures < turn) == (b.pictures < turn))
                        continue;
                    const float f = (turn - a.pictures) / (b.pictures - a.pictures);
                    Point c;
                    for (std::size_t r = 0; r < 3; ++r)
                        c.at[r] = a.at[r] + (b.at[r] - a.at[r]) * f;
                    c.along = line->nearest({c.at[0], c.at[2]}, off), c.pictures = turn;
                    before.push_back(c), after.push_back(c);
                }
                add(before);
                left = std::move(after);
            }
            add(left);
        }
    return out;
}

// The ring on the water about each rock: from its line outward, full at the rock and clear at its end, whole pictures
// round it, its corners rounded; narrower in a hollow of the rock, where it would lie over itself
inline std::vector<WaveTriangle> water_waves(const std::vector<WaterLine> &lines, const ShapeWaves &want, float water,
                                             const WaveEnds &ends)
{
    using V = std::array<float, 2>;
    constexpr float kPiece = 2.0F, kTurn = 0.5F; // (a piece's length; the most a corner's piece turns)
    struct Post final {
        V at{}, way{};
        float along = 0.0F, reach = 0.0F;
        float round = 0.0F; // how far round the ring it is, a third of the way out
    };
    std::vector<WaveTriangle> out;
    for (const WaterLine &line : lines) {
        std::vector<Post> posts;
        const std::size_t sides = line.sides();
        std::vector<V> look(sides); // (a side's way out: the rock on its left)
        for (std::size_t k = 0; k < sides; ++k) {
            const V a = line.point(k, 0.0F), b = line.point(k, 1.0F);
            const float size = std::max(std::hypot(b[0] - a[0], b[1] - a[1]), 1e-6F);
            look[k] = {-(b[1] - a[1]) / size, (b[0] - a[0]) / size};
        }
        // the angle turned at the point before side k, over 0 outward (a corner standing out), and in a hollow its way
        // out, as long as a mitre's
        const auto turn = [&](std::size_t k) {
            if (!line.closed && (k == 0 || k == sides))
                return 0.0F;
            const V &p = look[(k + sides - 1) % sides], &q = look[k % sides];
            return -std::atan2(p[0] * q[1] - p[1] * q[0], p[0] * q[0] + p[1] * q[1]);
        };
        const auto hollow = [&](std::size_t k, std::size_t side) {
            const float angle = turn(k);
            if (angle >= 0.0F)
                return look[side];
            const V &p = look[(k + sides - 1) % sides], &q = look[k % sides];
            const float x = p[0] + q[0], z = p[1] + q[1], size = std::max(x * x + z * z, 1e-6F);
            const float scale = std::min(2.0F / size, 1.5F / std::sqrt(size));
            return V{x * scale, z * scale};
        };
        const auto post = [&](const V &at, const V &way, float along) {
            posts.push_back({at, way, along, want.reach[1]});
        };
        for (std::size_t k = 0; k < sides; ++k) {
            const float angle = turn(k),
                        from = std::atan2(look[(k + sides - 1) % sides][1], look[(k + sides - 1) % sides][0]);
            const int steps = angle > 0.0F ? static_cast<int>(std::ceil(angle / kTurn)) : 0;
            for (int n = 0; n < steps; ++n) {
                const float a = from - angle * static_cast<float>(n) / static_cast<float>(steps);
                post(line.at[k], {std::cos(a), std::sin(a)}, line.start[k]);
            }
            const float length = line.end(k) - line.start[k];
            const int pieces = std::max(static_cast<int>(std::ceil(length / kPiece)), 1);
            const V first = hollow(k, k), last = hollow(k + 1, k);
            // (its end too: where the next side begins is that side's, or its corner's first)
            const bool end = !line.closed && k + 1 == sides;
            for (int n = 0; n < pieces + (end ? 1 : 0); ++n) {
                const float f = static_cast<float>(n) / static_cast<float>(pieces);
                post(line.point(k, f), {first[0] + (last[0] - first[0]) * f, first[1] + (last[1] - first[1]) * f},
                     line.start[k] + length * f);
            }
        }
        for (Post &p : posts)
            for (int n = 0; n < 12; ++n) {
                float off = 0.0F;
                line.nearest({p.at[0] + p.way[0] * p.reach, p.at[1] + p.way[1] * p.reach}, off);
                if (off >= 0.85F * p.reach)
                    break;
                p.reach *= 0.8F;
            }
        const std::size_t count = posts.size();
        for (int pass = 0; pass < 2; ++pass) { // (no step in its width)
            const auto before = posts;
            for (std::size_t k = 0; k < count; ++k) {
                const Post &p = before[k > 0 ? k - 1 : line.closed ? count - 1 : 0];
                const Post &q = before[k + 1 < count ? k + 1 : line.closed ? 0 : count - 1];
                posts[k].reach = std::min(before[k].reach, (p.reach + before[k].reach + q.reach) / 3.0F);
            }
        }
        if (line.closed)
            posts.push_back(posts.front()), posts.back().along = line.length;
        for (std::size_t k = 1; k < posts.size(); ++k) {
            const Post &a = posts[k - 1];
            Post &b = posts[k];
            const float u = a.reach / 3.0F, v = b.reach / 3.0F;
            b.round = a.round + std::hypot(b.at[0] + b.way[0] * v - a.at[0] - a.way[0] * u,
                                           b.at[1] + b.way[1] * v - a.at[1] - a.way[1] * u);
        }
        const float round = std::max(posts.back().round, 1e-6F);
        const float times =
            line.closed ? std::max(std::round(round / want.wide[1]), 1.0F) / round : 1.0F / want.wide[1];
        const auto made = [&](const Post &p, bool far) {
            const float reach = far ? p.reach : 0.0F;
            return wave_corner({p.at[0] + p.way[0] * reach, water, p.at[1] + p.way[1] * reach}, p.round * times,
                               far ? 1.0F : 0.0F, ends, far ? 0.0F : wave_end(line, p.along));
        };
        for (std::size_t k = 1; k < posts.size(); ++k) {
            const WaveCorner a = made(posts[k - 1], false), b = made(posts[k], false);
            const WaveCorner c = made(posts[k], true), d = made(posts[k - 1], true);
            out.push_back({a, d, c});
            if (a.at != b.at)
                out.push_back({a, c, b});
        }
    }
    return out;
}

} // namespace khdays::kh2_map
