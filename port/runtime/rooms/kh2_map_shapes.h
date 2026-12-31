// The game's own models drawn as part of a KH1 or KH2 map (`game_shapes`, docs/KH2_MAPS.md): the line read, and a flat
// card's picture made solid (`solid`: the rocks Days paints far off about the pirate ship).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "kh2_map_parts.h"

namespace khdays::kh2_map {

// `game_shapes <model> <scale> <turn degrees> <x> <y> <z> [box <x0> <y0> <z0> <x1> <y1> <z1>]
// [but <x0> <y0> <z0> <x1> <y1> <z1>] ... [solid [skin <shape or file> <size>]] [both] [foot <share>]
// [tint <r> <g> <b>] shapes <name> ...`
struct GameShapes final {
    std::string model;                     // as the graphics dump names it: "mi/wd/wd_pp#11/mdl/pp_05"
    std::array<double, 5> place{};         // its scale, turn and place on the map (`room_frame`'s order)
    std::array<float, 6> box{};            // its triangles wholly in here alone, in its own units
    std::vector<std::array<float, 6>> but; // and not those wholly in one of these
    bool boxed = false, solid = false, both = false;
    bool ground = false; // stood on: shadows fall on it
    std::array<float, 3> tint{1.0F, 1.0F, 1.0F};
    std::vector<std::string> shapes; // by their own name or their material's
    std::string skin; // `solid`'s: whose picture its bodies wear, not the card's: a shape, or a mods' file (it has a /)
    float skin_size = 0.0F; // how wide one of it lies there, the model's units
    float foot = 0.0F;      // the lowest share of its pictures (Days's sea painted there) as what is over it

    bool takes(const std::array<std::array<float, 3>, 3> &t) const
    {
        const auto within = [&t](const std::array<float, 6> &b) {
            for (const auto &c : t)
                for (std::size_t k = 0; k < 3; ++k)
                    if (c[k] < b[k] || c[k] > b[k + 3])
                        return false;
            return true;
        };
        return (!boxed || within(box)) && std::none_of(but.begin(), but.end(), within);
    }
    bool names(const std::string &shape) const
    {
        return std::find(shapes.begin(), shapes.end(), shape) != shapes.end();
    }
};

inline bool read_game_shapes(std::istream &words, GameShapes &out)
{
    if (!(words >> out.model))
        return false;
    std::replace(out.model.begin(), out.model.end(), ':', '#'); // (a # starts a settings line's comment)
    for (double &v : out.place)
        if (!(words >> v))
            return false;
    if (out.place[0] <= 0.0)
        return false;
    for (std::string option; words >> option;) {
        if (option == "solid") {
            out.solid = true;
        } else if (option == "skin") {
            if (!out.solid || !(words >> out.skin >> out.skin_size) || out.skin_size <= 0.0F)
                return false;
        } else if (option == "both") {
            out.both = true;
        } else if (option == "foot") {
            if (!(words >> out.foot) || out.foot <= 0.0F || out.foot > 0.5F)
                return false;
        } else if (option == "ground") {
            out.ground = true;
        } else if (option == "tint") {
            if (!(words >> out.tint[0] >> out.tint[1] >> out.tint[2]))
                return false;
        } else if (option == "box") {
            if (!read_box(words, out.box))
                return false;
            out.boxed = true;
        } else if (option == "but") {
            out.but.emplace_back();
            if (!read_box(words, out.but.back()))
                return false;
        } else if (option == "shapes") {
            for (std::string name; words >> name;)
                out.shapes.push_back(name);
            return !out.shapes.empty();
        } else {
            return false;
        }
    }
    return false;
}

struct ShapeCorner final {
    std::array<float, 3> at{};
    std::array<float, 2> uv{}; // over the picture, 0 to 1
    std::array<float, 3> colour{1.0F, 1.0F, 1.0F};
};
using ShapeTriangle = std::array<ShapeCorner, 3>;

// A picture's solid texels (alpha over half), row by row from the top
struct ShapeMask final {
    int width = 0, height = 0;
    std::vector<char> solid;

    bool at(int x, int y) const
    {
        const auto wrapped = [](int v, int n) { return ((v % n) + n) % n; };
        return solid[static_cast<std::size_t>(wrapped(y, height) * width + wrapped(x, width))] != 0;
    }
};

// One rock's outline on a card: how far it reaches each way on each row, its top first
struct ShapeOutline final {
    int top = 0;
    std::vector<std::array<float, 2>> rows;
};

// The rocks painted in a picture's part (texels x0 to x1, the rows y0 to y1 downwards, y1 not in): each peak its own,
// the lower rows of peaks that join parted between them; a peak under three rows tall is its neighbour's.
inline std::vector<ShapeOutline> shape_outlines(const ShapeMask &mask, int x0, int y0, int x1, int y1)
{
    std::vector<ShapeOutline> done, open;
    for (int y = y0; y <= y1; ++y) {
        std::vector<std::array<float, 2>> runs;
        for (int x = x0; y < y1 && x < x1; ++x) {
            if (!mask.at(x, y))
                continue;
            const auto left = static_cast<float>(x);
            if (!runs.empty() && left - runs.back()[1] <= 1.0F) // (a clear texel alone is no gap)
                runs.back()[1] = left + 1.0F;
            else
                runs.push_back({left, left + 1.0F});
        }
        std::vector<ShapeOutline> next;
        std::vector<char> kept(open.size(), 0);
        for (const std::array<float, 2> &run : runs) {
            std::vector<std::size_t> above;
            for (std::size_t k = 0; k < open.size(); ++k)
                if (kept[k] == 0 && open[k].rows.back()[0] < run[1] && open[k].rows.back()[1] > run[0])
                    above.push_back(k);
            while (above.size() > 1) { // (the shortest given up while it is no peak)
                const auto least = std::min_element(above.begin(), above.end(), [&](std::size_t a, std::size_t b) {
                    return open[a].rows.size() < open[b].rows.size();
                });
                if (open[*least].rows.size() >= 3)
                    break;
                kept[*least] = 2;
                above.erase(least);
            }
            if (above.empty()) {
                next.push_back({y, {run}});
                continue;
            }
            std::sort(above.begin(), above.end(),
                      [&](std::size_t a, std::size_t b) { return open[a].rows.back()[0] < open[b].rows.back()[0]; });
            float left = run[0];
            for (std::size_t k = 0; k < above.size(); ++k) {
                ShapeOutline &o = open[above[k]];
                const float right =
                    k + 1 < above.size() ? (o.rows.back()[1] + open[above[k + 1]].rows.back()[0]) / 2.0F : run[1];
                o.rows.push_back({left, std::max(right, left + 0.5F)});
                left = right;
                kept[above[k]] = 1;
                next.push_back(std::move(o));
            }
        }
        for (std::size_t k = 0; k < open.size(); ++k)
            if (kept[k] == 0)
                done.push_back(std::move(open[k]));
        open = std::move(next);
    }
    std::erase_if(done, [](const ShapeOutline &o) {
        float width = 0.0F;
        for (const auto &r : o.rows)
            width = std::max(width, r[1] - r[0]);
        return o.rows.size() < 2 || width < 2.0F;
    });
    return done;
}

// Of an outline's rows, those a line through the kept ones misses by over half a texel (its first and last kept)
inline std::vector<std::size_t> outline_keys(const ShapeOutline &o)
{
    std::vector<std::size_t> keys{0};
    std::vector<std::pair<std::size_t, std::size_t>> spans;
    if (o.rows.size() > 1)
        spans.emplace_back(0, o.rows.size() - 1);
    while (!spans.empty()) {
        const auto [a, b] = spans.back();
        spans.pop_back();
        float worst = 0.5F;
        std::size_t at = b;
        for (std::size_t k = a + 1; k < b; ++k)
            for (std::size_t side = 0; side < 2; ++side) {
                const float f = static_cast<float>(k - a) / static_cast<float>(b - a);
                const float off =
                    std::fabs(o.rows[a][side] + (o.rows[b][side] - o.rows[a][side]) * f - o.rows[k][side]);
                if (off > worst)
                    worst = off, at = k;
            }
        if (at == b) {
            keys.push_back(b);
        } else {
            spans.emplace_back(at, b);
            spans.emplace_back(a, at);
        }
    }
    return keys;
}

// A triangle's picture laid straight on it, `size` units wide, along the axes it faces least
inline void lay_skin(ShapeTriangle &t, float size)
{
    std::array<float, 3> n{};
    for (std::size_t k = 0; k < 3; ++k) {
        const std::size_t u = (k + 1) % 3, v = (k + 2) % 3;
        n[k] = std::fabs((t[1].at[u] - t[0].at[u]) * (t[2].at[v] - t[0].at[v]) -
                         (t[1].at[v] - t[0].at[v]) * (t[2].at[u] - t[0].at[u]));
    }
    const std::size_t across = n[0] > n[2] ? 2 : 0;
    const bool flat = n[1] > n[0] + n[2];
    for (ShapeCorner &c : t)
        c.uv = {c.at[flat ? 0 : across] / size, -c.at[flat ? 2 : 1] / size};
}

// What `solid ... skin` lays on a card's bodies: a picture of rock, coloured as the card is painted row by row (its
// solid texels' average over the skin's own), the card's few texels being as big as houses on them
struct ShapeSkin final {
    float size = 0.0F;
    std::array<float, 3> average{1.0F, 1.0F, 1.0F}; // the skin's, 0 to 1
    std::vector<std::array<float, 3>> rows;         // the card's, 0 to 1, each row's round it
};

// A picture's average colour over its solid texels, rows `y0` up to `y1`
inline std::array<float, 3> average_colour(const std::vector<std::uint8_t> &rgba, int width, int y0, int y1)
{
    std::array<float, 3> sum{};
    float count = 0.0F;
    for (std::size_t i = static_cast<std::size_t>(y0 * width) * 4; i < static_cast<std::size_t>(y1 * width) * 4; i += 4)
        if (rgba[i + 3] > 127) {
            count += 255.0F;
            for (std::size_t k = 0; k < 3; ++k)
                sum[k] += static_cast<float>(rgba[i + k]);
        }
    for (float &v : sum)
        v /= std::max(count, 1.0F);
    return sum;
}

inline ShapeSkin shape_skin(const std::vector<std::uint8_t> &card, int width, int height,
                            const std::vector<std::uint8_t> &skin, int skin_width, int skin_height, float size)
{
    ShapeSkin out;
    out.size = size;
    out.average = average_colour(skin, skin_width, 0, skin_height);
    const std::array<float, 3> whole = average_colour(card, width, 0, height);
    for (int y = 0; y < height; ++y) { // (over five rows: a row alone is a stripe)
        const auto row = average_colour(card, width, std::max(y - 2, 0), std::min(y + 3, height));
        out.rows.push_back(row[0] + row[1] + row[2] > 0.0F ? row : whole);
    }
    return out;
}

// `wear`: another game's rock in a picture's place: `rock` `across` and `down` times over it, as light row by row as the
// picture itself is (its pale top, its dark foot), as clear as it. `joined`: each time down after the first comes
// without the rim along a cliff's top (a sixteenth), faded in over the foot of the one above (an eighth), all drawn out
// to `down` whole heights: the renderer repeats only pictures whose sides are powers of two.
inline std::vector<std::uint8_t> worn_picture(const std::vector<std::uint8_t> &picture, int width, int height,
                                              const std::vector<std::uint8_t> &rock, int rock_width, int rock_height,
                                              int across, int down, bool joined)
{
    const ShapeSkin tone = shape_skin(picture, width, height, rock, rock_width, rock_height, 1.0F);
    const auto once = static_cast<std::size_t>(rock_width), wide = once * static_cast<std::size_t>(across);
    const auto tall = static_cast<std::size_t>(rock_height * down);
    const int rim = joined ? rock_height / 16 : 0, fade = joined ? rock_height / 8 : 0, step = rock_height - rim - fade;
    const int rows = rock_height + (down - 1) * step; // (before they are drawn out)
    // a byte of the joined times' row `y`
    const auto texel = [&](int y, std::size_t at) {
        const int time = std::min(y / step, down - 1), in = y - time * step;
        const float own = rock[static_cast<std::size_t>(in) * once * 4 + at];
        if (time == 0 || in >= rim + fade)
            return own;
        const float over = rock[static_cast<std::size_t>(in + step) * once * 4 + at]; // (the one above, to its end)
        const float share = std::clamp((static_cast<float>(in - rim) + 0.5F) / static_cast<float>(fade), 0.0F, 1.0F);
        return over + (own - over) * share;
    };
    std::vector<std::uint8_t> out(wide * tall * 4);
    for (std::size_t y = 0; y < tall; ++y) {
        const float at = (static_cast<float>(y) + 0.5F) / static_cast<float>(tall);
        const auto between = [at](int of, float &share) { // (the row over that place, and how far to the next)
            const float row = std::clamp(at * static_cast<float>(of) - 0.5F, 0.0F, static_cast<float>(of - 1));
            share = row - std::floor(row);
            return static_cast<int>(row);
        };
        float light_share = 0.0F, share = 0.0F;
        const int lit = between(height, light_share), from = between(rows, share);
        const auto &over = tone.rows[static_cast<std::size_t>(lit)];
        const auto &under = tone.rows[static_cast<std::size_t>(std::min(lit + 1, height - 1))];
        const auto clear = static_cast<std::size_t>(at * static_cast<float>(height)) * static_cast<std::size_t>(width);
        for (std::size_t x = 0; x < wide; ++x) {
            std::uint8_t *to = &out[(y * wide + x) * 4];
            for (std::size_t k = 0; k < 3; ++k) {
                const float light = (over[k] + (under[k] - over[k]) * light_share) / std::max(tone.average[k], 0.05F);
                const float a = texel(from, x % once * 4 + k),
                            b = texel(std::min(from + 1, rows - 1), x % once * 4 + k);
                to[k] = static_cast<std::uint8_t>(std::min(255.0F, (a + (b - a) * share) * light + 0.5F));
            }
            to[3] = picture[(clear + x * static_cast<std::size_t>(width) / wide) * 4 + 3];
        }
    }
    return out;
}

// A flat upright card (two triangles, its picture laid straight) as the rocks painted on it: each outline a body as
// thick as `depth` of its width, from the card's picture both ways, darker towards its sides.
inline std::vector<ShapeTriangle> solid_card(const ShapeTriangle &first, const ShapeTriangle &second,
                                             const ShapeMask &mask, float depth = 0.8F, const ShapeSkin *skin = nullptr)
{
    using V = std::array<float, 3>;
    std::vector<ShapeTriangle> out;
    const std::array<float, 2> size{static_cast<float>(mask.width), static_cast<float>(mask.height)};
    const auto texel = [&](const ShapeCorner &c, std::size_t k) { return c.uv[k] * size[k]; };
    const float a0 = texel(first[1], 0) - texel(first[0], 0), b0 = texel(first[1], 1) - texel(first[0], 1);
    const float a1 = texel(first[2], 0) - texel(first[0], 0), b1 = texel(first[2], 1) - texel(first[0], 1);
    const float det = a0 * b1 - a1 * b0;
    if (std::fabs(det) < 1e-6F)
        return out;
    V along{}, down{};
    for (std::size_t k = 0; k < 3; ++k) {
        const float e0 = first[1].at[k] - first[0].at[k], e1 = first[2].at[k] - first[0].at[k];
        along[k] = (e0 * b1 - e1 * b0) / det;
        down[k] = (e1 * a0 - e0 * a1) / det;
    }
    if (down[1] >= 0.0F) // (a picture laid upside down: none of Days's)
        return out;
    std::array<float, 2> lo{INFINITY, INFINITY}, hi{-INFINITY, -INFINITY};
    for (const ShapeTriangle *t : {&first, &second})
        for (const ShapeCorner &c : *t)
            for (std::size_t k = 0; k < 2; ++k)
                lo[k] = std::min(lo[k], texel(c, k)), hi[k] = std::max(hi[k], texel(c, k));
    const float width = std::sqrt(along[0] * along[0] + along[1] * along[1] + along[2] * along[2]);
    V normal{along[1] * down[2] - along[2] * down[1], along[2] * down[0] - along[0] * down[2],
             along[0] * down[1] - along[1] * down[0]};
    normal[1] = 0.0F; // (level, the card leaning or not: a body's foot as high all round, on the water it stands in)
    const float length = std::sqrt(normal[0] * normal[0] + normal[2] * normal[2]);
    if (length < 1e-6F)
        return out;
    for (float &v : normal)
        v *= width / length; // (a texel's width long)
    constexpr int kSides = 10;
    const auto corner = [&](float x, float y, float off, float light) {
        ShapeCorner c;
        for (std::size_t k = 0; k < 3; ++k) {
            c.at[k] = first[0].at[k] + along[k] * (x - texel(first[0], 0)) + down[k] * (y - texel(first[0], 1)) +
                      normal[k] * off;
            c.colour[k] = first[0].colour[k] * light;
        }
        c.uv = {x / size[0], y / size[1]};
        if (skin != nullptr) {
            const int row = std::clamp(static_cast<int>(y), 0, mask.height - 1);
            for (std::size_t k = 0; k < 3; ++k)
                c.colour[k] *= skin->rows[static_cast<std::size_t>(row)][k] / std::max(skin->average[k], 0.05F);
        }
        return c;
    };
    for (const ShapeOutline &o :
         shape_outlines(mask, static_cast<int>(std::lround(lo[0])), static_cast<int>(std::lround(lo[1])),
                        static_cast<int>(std::lround(hi[0])), static_cast<int>(std::lround(hi[1])))) {
        std::vector<std::array<ShapeCorner, kSides>> rings;
        const std::vector<std::size_t> keys = outline_keys(o);
        const auto ring = [&](const std::array<float, 2> &row, float y, std::size_t seed) {
            std::array<ShapeCorner, kSides> made;
            const float middle = (row[0] + row[1]) / 2.0F, half = (row[1] - row[0]) / 2.0F;
            for (int s = 0; s < kSides; ++s) {
                const float angle = 2.0F * 3.14159265F * static_cast<float>(s) / static_cast<float>(kSides);
                // (uneven, the same for the same rock: its depth alone, the outline the picture's)
                const float rough = 0.85F + 0.3F *
                                                static_cast<float>((seed * 7U + static_cast<unsigned>(s) * 5U +
                                                                    static_cast<unsigned>(o.top) * 3U) %
                                                                   8U) /
                                                7.0F;
                made[static_cast<std::size_t>(s)] =
                    corner(middle + half * std::cos(angle), y, half * depth * rough * std::sin(angle),
                           0.72F + 0.28F * std::fabs(std::sin(angle)));
            }
            return made;
        };
        const std::array<float, 2> &peak = o.rows.front();
        const float middle = (peak[0] + peak[1]) / 2.0F, quarter = (peak[1] - peak[0]) / 4.0F;
        rings.push_back(ring({middle - quarter, middle + quarter}, static_cast<float>(o.top), 0));
        for (const std::size_t k : keys)
            rings.push_back(
                ring(o.rows[k], static_cast<float>(o.top) + static_cast<float>(k) + (k == 0 ? 0.5F : 1.0F), k + 1));
        const ShapeCorner cap = corner(middle, static_cast<float>(o.top), 0.0F, 1.0F);
        const auto add = [&out, skin](const ShapeCorner &a, const ShapeCorner &b, const ShapeCorner &c) {
            out.push_back({a, c, b}); // (counter-clockwise from outside)
            if (skin != nullptr)
                lay_skin(out.back(), skin->size);
        };
        for (std::size_t s = 0; s < kSides; ++s) {
            const std::size_t n = (s + 1) % kSides;
            add(cap, rings[0][n], rings[0][s]);
            for (std::size_t r = 0; r + 1 < rings.size(); ++r) {
                add(rings[r][s], rings[r][n], rings[r + 1][n]);
                add(rings[r][s], rings[r + 1][n], rings[r + 1][s]);
            }
        }
    }
    return out;
}

// A picture's lowest share given the rows over it, mirrored: Days paints its sea's blue along a rock's foot, a bright
// line on another sea
inline void clear_foot(std::vector<std::uint8_t> &rgba, int width, int height, float share)
{
    const int rows = std::clamp(static_cast<int>(std::ceil(static_cast<float>(height) * share)), 0, height / 2);
    const std::ptrdiff_t row = static_cast<std::ptrdiff_t>(width) * 4;
    for (int y = height - rows; y < height; ++y)
        std::copy_n(rgba.begin() + row * (2 * (height - rows) - 1 - y), row, rgba.begin() + row * y);
}

// A picture's clear texels given its nearest solid one's colour, all of it solid then: a body's sides reach between
// the texels the card cut out
inline void fill_clear(std::vector<std::uint8_t> &rgba, int width, int height)
{
    std::vector<int> order;
    std::vector<char> filled(static_cast<std::size_t>(width * height), 0);
    for (int i = 0; i < width * height; ++i)
        if (rgba[static_cast<std::size_t>(i) * 4 + 3] > 127)
            filled[static_cast<std::size_t>(i)] = 1, order.push_back(i);
    for (std::size_t k = 0; k < order.size(); ++k) {
        const int x = order[k] % width, y = order[k] / width;
        for (const auto &[dx, dy] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
            const int nx = x + dx, ny = y + dy, to = ny * width + nx;
            if (nx < 0 || ny < 0 || nx >= width || ny >= height || filled[static_cast<std::size_t>(to)] != 0)
                continue;
            filled[static_cast<std::size_t>(to)] = 1;
            for (std::size_t c = 0; c < 3; ++c)
                rgba[static_cast<std::size_t>(to) * 4 + c] = rgba[static_cast<std::size_t>(order[k]) * 4 + c];
            order.push_back(to);
        }
    }
    for (std::size_t i = 3; i < rgba.size(); i += 4)
        rgba[i] = 255;
}

// One of `game_shapes`' shapes as the map draws it: its triangles at their places, its picture by name
struct ShapeMesh final {
    std::string key;
    int picture = -1;
    bool two_sided = false;
    bool ground = false; // shadows fall on it
    std::vector<ShapeTriangle> triangles;
    std::string name{}; // its material's, as the settings name it
};

// A shape's picture's width on it, its own units: from its area and its picture's on it
inline float picture_size(const std::vector<ShapeTriangle> &triangles)
{
    double area = 0.0, laid = 0.0;
    for (const ShapeTriangle &t : triangles) {
        std::array<double, 3> e{}, f{};
        for (std::size_t k = 0; k < 3; ++k)
            e[k] = t[1].at[k] - t[0].at[k], f[k] = t[2].at[k] - t[0].at[k];
        area += std::hypot(e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]);
        laid += std::fabs((t[1].uv[0] - t[0].uv[0]) * (t[2].uv[1] - t[0].uv[1]) -
                          (t[1].uv[1] - t[0].uv[1]) * (t[2].uv[0] - t[0].uv[0]));
    }
    return laid > 1e-9 ? static_cast<float>(std::sqrt(area / laid)) : 1.0F;
}

// Whether a picture is laid on these corners by their height, its top up: one painted from a rock's pale top to its
// waterline, which laid anew would run across the face as a band
inline bool laid_by_height(const std::vector<ShapeCorner> &corners)
{
    double y = 0.0, v = 0.0, yy = 0.0, vv = 0.0, yv = 0.0;
    const auto n = static_cast<double>(corners.size());
    for (const ShapeCorner &c : corners)
        y += c.at[1] / n, v += c.uv[1] / n;
    for (const ShapeCorner &c : corners) {
        const double dy = c.at[1] - y, dv = c.uv[1] - v;
        yy += dy * dy, vv += dv * dv, yv += dy * dv;
    }
    return yv < -0.8 * std::sqrt(yy * vv);
}

// `seal_shapes`: the holes left in shapes whose game never shows their backs, filled. All of them joined by their
// corners, each chain of open edges over the water is a hole: shut along the water where it ends, a face about its
// middle in the picture of the shape most of it is of, as high on it as its edge has it (laid_by_height). The number
// of holes.
inline std::size_t seal_shapes(std::vector<ShapeMesh> &meshes, float water)
{
    using Key = std::array<long, 3>;
    struct Edge final {
        Key a{}, b{};
        std::size_t mesh = 0;
        ShapeCorner from, to;
    };
    const auto key = [](const ShapeCorner &c) {
        return Key{std::lround(c.at[0] * 100.0F), std::lround(c.at[1] * 100.0F), std::lround(c.at[2] * 100.0F)};
    };
    std::map<std::pair<Key, Key>, int> sides;
    std::vector<Edge> open;
    for (std::size_t m = 0; m < meshes.size(); ++m)
        for (const ShapeTriangle &t : meshes[m].triangles)
            for (std::size_t k = 0; k < 3; ++k) {
                const Edge e{key(t[k]), key(t[(k + 1) % 3]), m, t[k], t[(k + 1) % 3]};
                ++sides[std::minmax(e.a, e.b)];
                open.push_back(e);
            }
    std::erase_if(open, [&](const Edge &e) {
        return e.a == e.b || sides[std::minmax(e.a, e.b)] != 1 || (e.from.at[1] <= water && e.to.at[1] <= water);
    });
    const auto started = [&](const Edge &e) { // (a chain's first edge: none leads to it)
        return std::none_of(open.begin(), open.end(), [&](const Edge &o) { return o.b == e.a; });
    };
    std::stable_partition(open.begin(), open.end(), started);
    std::vector<char> used(open.size(), 0);
    std::size_t holes = 0;
    std::vector<float> size;
    for (const ShapeMesh &m : meshes)
        size.push_back(picture_size(m.triangles));
    for (std::size_t first = 0; first < open.size(); ++first) {
        if (used[first] != 0)
            continue;
        std::vector<ShapeCorner> ring;
        std::map<std::size_t, int> of;
        for (std::size_t at = first; at < open.size();) {
            used[at] = 1;
            ring.push_back(open[at].from);
            ++of[open[at].mesh];
            std::size_t next = open.size();
            for (std::size_t k = 0; k < open.size() && open[at].b != open[first].a; ++k)
                if (used[k] == 0 && open[k].a == open[at].b)
                    next = k;
            if (next == open.size() && open[at].b != open[first].a)
                ring.push_back(open[at].to);
            at = next;
        }
        if (ring.size() < 3)
            continue;
        const std::size_t owner = std::max_element(of.begin(), of.end(), [](const auto &a, const auto &b) {
                                      return a.second < b.second;
                                  })->first;
        ShapeCorner middle;
        middle.colour = {};
        for (const ShapeCorner &c : ring)
            for (std::size_t k = 0; k < 3; ++k) {
                middle.at[k] += c.at[k] / static_cast<float>(ring.size());
                middle.colour[k] += c.colour[k] / static_cast<float>(ring.size());
            }
        for (const ShapeCorner &c : ring)
            middle.uv[1] += c.uv[1] / static_cast<float>(ring.size());
        const bool upright = laid_by_height(ring);
        for (std::size_t k = 0; k < ring.size(); ++k) {
            ShapeTriangle t{ring[(k + 1) % ring.size()], ring[k], middle}; // (the other way round than its neighbour)
            const std::array<float, 3> down{t[0].uv[1], t[1].uv[1], t[2].uv[1]};
            lay_skin(t, size[owner]);
            for (std::size_t c = 0; upright && c < 3; ++c)
                t[c].uv[1] = down[c];
            meshes[owner].triangles.push_back(t);
        }
        ++holes;
    }
    return holes;
}

// `edge <picture> <wide> <tall> <top> ...`: a strip of the tops' rock broken unevenly over the cliffs under them, as Birth
// by Sleep's Neverland lays it (pp_cl02m: its middle on the edge, clear above and below; across it, `wide` a time).
struct ShapeEdge final {
    std::string picture;
    float wide = 0.0F, tall = 0.0F; // the map's units; `tall` the whole picture's
    std::vector<std::string> tops;

    bool names(const std::string &shape) const
    {
        return std::find(tops.begin(), tops.end(), shape) != tops.end();
    }
};

inline bool read_shape_edge(std::istream &words, ShapeEdge &out)
{
    if (!(words >> out.picture >> out.wide >> out.tall) || out.wide <= 0.0F || out.tall <= 0.0F)
        return false;
    for (std::string top; words >> top;)
        out.tops.push_back(top);
    return !out.tops.empty();
}

// The strip's picture: in the colour of the top it carries on (`top`, worn), and as solid as Birth by Sleep's corners
// make it there (pp_01.pmp: alpha 2 at its middle row, next to none at its last)
inline void edge_picture(std::vector<std::uint8_t> &strip, int width, int height, const std::vector<std::uint8_t> &top,
                         int top_width, int top_height)
{
    const auto to = average_colour(top, top_width, 0, top_height), from = average_colour(strip, width, 0, height);
    for (int y = 0; y < height; ++y) {
        const float off = std::fabs((static_cast<float>(y) + 0.5F) / static_cast<float>(height) - 0.5F) * 2.0F;
        for (int x = 0; x < width; ++x) {
            std::uint8_t *p =
                &strip[(static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) *
                       4];
            for (std::size_t k = 0; k < 3; ++k)
                p[k] = static_cast<std::uint8_t>(
                    std::min(255.0F, static_cast<float>(p[k]) * to[k] / std::max(from[k], 0.05F) + 0.5F));
            p[3] = static_cast<std::uint8_t>(std::min(255.0F, static_cast<float>(p[3]) * 2.0F * (1.0F - off) + 0.5F));
        }
    }
}

// The strips along the edges where a side (no top) meets a top from below: the side's own triangles again,
// each corner as far down the picture's lower half as it is from its rock's edge, and as far across as that
// edge is long up to there (a whole number of times round), cut off where the picture ends (the see-through pass
// repeats every picture). A rock's shallow faces (a pit's) have it smaller, its end no lower than their feet, as Birth
// by Sleep's have. One shape for each of the tops' pictures.
inline std::vector<ShapeMesh> edge_strips(const std::vector<ShapeMesh> &meshes, const ShapeEdge &want)
{
    using Key = std::array<long, 3>;
    using V = std::array<float, 3>;
    constexpr float kEnd = 0.98F;
    struct Edge final {
        Key a{}, b{};
        V from{}, to{};
        std::size_t top = 0;
        int chain = -1;
        float start = 0.0F, length = 0.0F; // along its chain
    };
    const auto key = [](const ShapeCorner &c) {
        return Key{std::lround(c.at[0] * 100.0F), std::lround(c.at[1] * 100.0F), std::lround(c.at[2] * 100.0F)};
    };
    const auto flat = [](const ShapeMesh &m) { return m.key.ends_with("_solid"); };
    std::map<std::pair<Key, Key>, std::size_t> tops;
    for (std::size_t m = 0; m < meshes.size(); ++m)
        for (const ShapeTriangle &t : meshes[m].triangles)
            for (std::size_t k = 0; k < 3 && want.names(meshes[m].name); ++k)
                tops.emplace(std::minmax(key(t[k]), key(t[(k + 1) % 3])), m);
    std::vector<Edge> edges;
    std::map<Key, std::vector<std::size_t>> at;
    for (const ShapeMesh &m : meshes)
        for (const ShapeTriangle &t : m.triangles)
            for (std::size_t k = 0; k < 3 && !want.names(m.name) && !flat(m); ++k) {
                const ShapeCorner &p = t[k], &q = t[(k + 1) % 3];
                const auto top = tops.find(std::minmax(key(p), key(q)));
                if (key(p) == key(q) || top == tops.end() || t[(k + 2) % 3].at[1] > std::max(p.at[1], q.at[1]))
                    continue;
                Edge e{key(p), key(q), p.at, q.at, top->second};
                e.length = std::hypot(q.at[0] - p.at[0], q.at[1] - p.at[1], q.at[2] - p.at[2]);
                at[e.a].push_back(edges.size()), at[e.b].push_back(edges.size());
                edges.push_back(e);
            }
    // each rock's edge followed round: from an open end first, else from anywhere
    struct Chain final {
        float length = 0.0F;
        bool closed = false;
        float deep = 0.0F, faces = 0.0F; // how far the faces on it reach from it, all told, and how many
    };
    std::vector<Chain> chains;
    const auto follow = [&](std::size_t first, Key from) {
        const Key began = from;
        float along = 0.0F;
        for (std::size_t e = first; e < edges.size();) {
            if (edges[e].a != from)
                std::swap(edges[e].a, edges[e].b), std::swap(edges[e].from, edges[e].to);
            edges[e].chain = static_cast<int>(chains.size());
            edges[e].start = along;
            along += edges[e].length;
            from = edges[e].b;
            e = edges.size();
            for (const std::size_t k : at[from])
                if (edges[k].chain < 0)
                    e = k;
        }
        chains.push_back({along, from == began});
    };
    for (std::size_t e = 0; e < edges.size(); ++e)
        for (const Key &end : {edges[e].a, edges[e].b})
            if (edges[e].chain < 0 && at[end].size() == 1)
                follow(e, end);
    for (std::size_t e = 0; e < edges.size(); ++e)
        if (edges[e].chain < 0)
            follow(e, edges[e].a);

    struct Face final {
        const ShapeMesh *of = nullptr;
        const Edge *own = nullptr;
        ShapeTriangle made; // (its corners' places: along the chain, and off it)
    };
    std::vector<Face> faces;
    for (const ShapeMesh &m : meshes)
        for (const ShapeTriangle &t : m.triangles) {
            if (want.names(m.name) || flat(m))
                break;
            const Edge *own = nullptr; // (its side on the edge, else one a corner of it is on)
            const auto holds = [&](const Key &k) { return key(t[0]) == k || key(t[1]) == k || key(t[2]) == k; };
            for (const ShapeCorner &c : t)
                if (const auto on = at.find(key(c)); on != at.end())
                    for (const std::size_t e : on->second)
                        if (own == nullptr || (holds(edges[e].a) && holds(edges[e].b)))
                            own = &edges[e];
            V e1{}, e2{}, n{};
            for (std::size_t k = 0; k < 3; ++k)
                e1[k] = t[1].at[k] - t[0].at[k], e2[k] = t[2].at[k] - t[0].at[k];
            for (std::size_t k = 0; k < 3; ++k)
                n[k] = e1[(k + 1) % 3] * e2[(k + 2) % 3] - e1[(k + 2) % 3] * e2[(k + 1) % 3];
            const float size = std::hypot(n[0], n[1], n[2]);
            if (own == nullptr || size <= 0.0F)
                continue;
            Chain &chain = chains[static_cast<std::size_t>(own->chain)];
            ShapeTriangle made = t;
            const float near = own->start + own->length * 0.5F;
            float deep = 0.0F;
            for (ShapeCorner &c : made) {
                float best = INFINITY;
                for (const Edge &e : edges) {
                    if (e.chain != own->chain)
                        continue;
                    float dot = 0.0F, off = 0.0F;
                    for (std::size_t k = 0; k < 3; ++k)
                        dot += (c.at[k] - e.from[k]) * (e.to[k] - e.from[k]);
                    const float f = std::clamp(dot / (e.length * e.length), 0.0F, 1.0F);
                    for (std::size_t k = 0; k < 3; ++k)
                        off += std::pow(c.at[k] - e.from[k] - (e.to[k] - e.from[k]) * f, 2.0F);
                    float along = e.start + e.length * f;
                    if (chain.closed) // (the turn nearest its own edge's place)
                        along -= std::round((along - near) / chain.length) * chain.length;
                    const bool nearer = std::fabs(along - near) < std::fabs(c.uv[0] - near);
                    if (off < best - 1e-5F || (off < best + 1e-5F && nearer))
                        best = std::min(best, off), c.uv[0] = along;
                }
                const bool edge = at.contains(key(c));
                c.uv[1] = edge ? 0.0F : std::sqrt(best);
                deep = std::max(deep, c.uv[1]);
            }
            chain.deep += deep, chain.faces += 1.0F;
            faces.push_back({&m, own, made});
        }

    std::map<int, ShapeMesh> strips;
    for (Face &face : faces) {
        const Chain &chain = chains[static_cast<std::size_t>(face.own->chain)];
        const float small = std::clamp(chain.deep / chain.faces * 2.0F / want.tall, 1e-3F, 1.0F); // (0: no depth)
        float times = chain.length / (want.wide * small);
        if (chain.closed)
            times = std::max(std::round(times), 1.0F);
        ShapeTriangle &made = face.made;
        for (ShapeCorner &c : made)
            c.uv = {c.uv[0] / chain.length * times, 0.5F + c.uv[1] / (want.tall * small)};
        const ShapeMesh &top = meshes[face.own->top];
        ShapeMesh &strip = strips[top.picture];
        strip.key = top.key + "_edge", strip.picture = top.picture, strip.two_sided |= face.of->two_sided;
        strip.ground |= face.of->ground;
        std::vector<ShapeCorner> kept;
        for (std::size_t k = 0; k < 3; ++k) {
            const ShapeCorner &p = made[k], &q = made[(k + 1) % 3];
            if (p.uv[1] <= kEnd)
                kept.push_back(p);
            if ((p.uv[1] <= kEnd) == (q.uv[1] <= kEnd))
                continue;
            const float f = (kEnd - p.uv[1]) / (q.uv[1] - p.uv[1]);
            ShapeCorner c;
            for (std::size_t r = 0; r < 3; ++r) {
                c.at[r] = p.at[r] + (q.at[r] - p.at[r]) * f;
                c.colour[r] = p.colour[r] + (q.colour[r] - p.colour[r]) * f;
            }
            c.uv = {p.uv[0] + (q.uv[0] - p.uv[0]) * f, kEnd};
            kept.push_back(c);
        }
        for (std::size_t k = 1; k + 1 < kept.size(); ++k)
            strip.triangles.push_back({kept[0], kept[k], kept[k + 1]});
    }
    std::vector<ShapeMesh> out;
    for (auto &[picture, strip] : strips)
        out.push_back(std::move(strip));
    return out;
}

// `reflect <texture> <share>`: how much of each of its two layers is laid over what is behind the water (the texture's
// see-through part of the map, `alpha` its vertices'): the first under the mirrored shapes, the second over them, so
// that a share of the mirrored shows through the second and the water with nothing mirrored looks as it did.
inline std::array<float, 2> reflect_layers(float alpha, float share)
{
    const float over = std::clamp((1.0F - share) / std::max(alpha, 1e-3F), 0.0F, 1.0F);
    const float left = 1.0F - alpha * over;
    return {left > 1e-4F ? std::clamp((1.0F - over) / left, 0.0F, 1.0F) : 0.0F, over};
}

} // namespace khdays::kh2_map
