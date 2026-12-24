// A map drawn out along its axes: `stretch` and the lines that go with it.
#include "geometry.h"
#include "loading.h"
#include "map.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace khdays::kh2_map {

namespace {

// A place moved as the stretches, then the warps, move the map's corners
std::array<double, 3> stretched(const Map &map, std::array<double, 3> p)
{
    for (const khdays::assets::days::MapStretch &st : map.stretches)
        p[static_cast<std::size_t>(st.axis)] = st.apply(p[static_cast<std::size_t>(st.axis)]);
    for (const khdays::assets::days::MapWarp &wp : map.warps)
        p = wp.apply(p);
    return p;
}

// Each triangle with another's corner on its edge (a T: KH2's maps have many) cut there where the stretch bends the
// edge, so the corner moved with its own triangles stays on it and nothing cracks. The part fanned about its middle.
void split_bends(Map &map, std::string &report)
{
    if (map.stretches.empty() && map.warps.empty())
        return;
    using P3 = std::array<double, 3>;
    const auto key = [](double x, double y, double z) {
        const auto cell = [](double v) { return static_cast<std::int64_t>(std::floor(v)) & 0x1fffff; };
        return (cell(x) << 42) | (cell(y) << 21) | cell(z);
    };
    const auto bends = [](const Triangle &t) { return !t.held && t.repeat < 0 && t.even[0] < 0 && t.even[1] < 0; };
    std::unordered_map<std::int64_t, std::vector<P3>> points;
    for (const Packet &p : map.background)
        for (const Triangle &t : p.triangles)
            if (bends(t))
                for (const Corner &c : t.corners)
                    points[key(c.x, c.y, c.z)].push_back({c.x, c.y, c.z});
    // whether a stretch's line or a warp's reach lies along the edge (else it moves the edge alike: no bend)
    const auto may_bend = [&map](P3 a, P3 b) {
        for (const khdays::assets::days::MapStretch &st : map.stretches) {
            const auto ax = static_cast<std::size_t>(st.axis);
            const double end = st.by < 0.0 ? st.at - st.over : st.at + st.over;
            if (st.factor == 0.0 && std::fmin(a[ax], b[ax]) <= std::fmax(st.at, end) + 0.005 &&
                std::fmax(a[ax], b[ax]) >= std::fmin(st.at, end) - 0.005)
                return true;
            a[ax] = st.apply(a[ax]), b[ax] = st.apply(b[ax]);
        }
        for (const khdays::assets::days::MapWarp &wp : map.warps) {
            const auto ax = static_cast<std::size_t>(wp.across);
            if (std::fmax(a[ax], b[ax]) >= wp.lo - wp.falloff && std::fmin(a[ax], b[ax]) <= wp.hi + wp.falloff &&
                std::fmax(a[1], b[1]) >= wp.y_lo && std::fmin(a[1], b[1]) <= wp.y_hi &&
                (wp.side < 0 ||
                 (std::fmax(a[static_cast<std::size_t>(wp.side)], b[static_cast<std::size_t>(wp.side)]) >= wp.side_lo &&
                  std::fmin(a[static_cast<std::size_t>(wp.side)], b[static_cast<std::size_t>(wp.side)]) <= wp.side_hi)))
                return true;
        }
        return false;
    };
    std::size_t split = 0;
    for (Packet &p : map.background) {
        std::vector<Triangle> out;
        out.reserve(p.triangles.size());
        for (const Triangle &t : p.triangles) {
            std::vector<Corner> poly;
            bool cut_any = false;
            for (int e = 0; e < 3 && bends(t); ++e) {
                const Corner &ca = t.corners[static_cast<std::size_t>(e)];
                const Corner &cb = t.corners[static_cast<std::size_t>((e + 1) % 3)];
                poly.push_back(ca);
                const P3 a{ca.x, ca.y, ca.z}, b{cb.x, cb.y, cb.z};
                if (!may_bend(a, b))
                    continue;
                const P3 d{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
                const double len2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
                if (len2 < 1e-6)
                    continue;
                const P3 sa = stretched(map, a), sb = stretched(map, b);
                std::vector<std::pair<double, P3>> on;
                // (the cells along the edge alone, a little about it: a corner just across a cell's side. Its whole box
                // is a thousand million cells for the sea's under a ship)
                using Run = std::array<double, 2>; // (a stretch of the edge, 0 at a to 1 at b)
                const auto from = [&](std::size_t k, const Run &r) {
                    return std::floor(std::fmin(a[k] + d[k] * r[0], a[k] + d[k] * r[1]) - 0.01);
                };
                const auto to = [&](std::size_t k, const Run &r) {
                    return std::fmax(a[k] + d[k] * r[0], a[k] + d[k] * r[1]) + 0.01;
                };
                const auto within = [&](std::size_t k, double cell, const Run &r) {
                    if (std::fabs(d[k]) < 1e-6)
                        return r;
                    const double f = (cell - 0.02 - a[k]) / d[k], g = (cell + 1.02 - a[k]) / d[k];
                    const double low = std::fmin(std::fmax(std::fmin(f, g), r[0]), r[1]);
                    return Run{low, std::fmax(std::fmin(std::fmax(f, g), r[1]), low)};
                };
                const Run whole{0.0, 1.0};
                for (double x = from(0, whole); x <= to(0, whole); x += 1.0) {
                    const Run in_x = within(0, x, whole);
                    for (double y = from(1, in_x); y <= to(1, in_x); y += 1.0) {
                        const Run in_y = within(1, y, in_x);
                        for (double z = from(2, in_y); z <= to(2, in_y); z += 1.0) {
                            const auto found = points.find(key(x, y, z));
                            if (found == points.end())
                                continue;
                            for (const P3 &q : found->second) {
                                const double f =
                                    ((q[0] - a[0]) * d[0] + (q[1] - a[1]) * d[1] + (q[2] - a[2]) * d[2]) / len2;
                                const double along = f * std::sqrt(len2);
                                if (along < 0.002 || along > std::sqrt(len2) - 0.002)
                                    continue;
                                const P3 off{a[0] + d[0] * f - q[0], a[1] + d[1] * f - q[1], a[2] + d[2] * f - q[2]};
                                if (off[0] * off[0] + off[1] * off[1] + off[2] * off[2] > 1e-6)
                                    continue;
                                // where the stretch takes it against where it takes the edge there
                                const P3 sq = stretched(map, q);
                                P3 gap{sq[0] - (sa[0] + (sb[0] - sa[0]) * f), sq[1] - (sa[1] + (sb[1] - sa[1]) * f),
                                       sq[2] - (sa[2] + (sb[2] - sa[2]) * f)};
                                const P3 sd{sb[0] - sa[0], sb[1] - sa[1], sb[2] - sa[2]};
                                const double sl2 = sd[0] * sd[0] + sd[1] * sd[1] + sd[2] * sd[2];
                                const double g =
                                    sl2 > 0.0 ? (gap[0] * sd[0] + gap[1] * sd[1] + gap[2] * sd[2]) / sl2 : 0.0;
                                for (std::size_t k = 0; k < 3; ++k)
                                    gap[k] -= sd[k] * g; // (along the edge is no crack)
                                if (gap[0] * gap[0] + gap[1] * gap[1] + gap[2] * gap[2] < 1e-8)
                                    continue;
                                bool known = false;
                                for (const auto &[f2, q2] : on)
                                    known = known || std::fabs(f2 - f) < 1e-6;
                                if (!known)
                                    on.emplace_back(f, q);
                            }
                        }
                    }
                }
                std::sort(on.begin(), on.end(), [](const auto &l, const auto &r) { return l.first < r.first; });
                for (const auto &[f, q] : on) {
                    Corner c = between(ca, cb, static_cast<float>(f));
                    c.x = static_cast<float>(q[0]), c.y = static_cast<float>(q[1]), c.z = static_cast<float>(q[2]);
                    poly.push_back(c);
                    cut_any = true;
                }
            }
            if (!cut_any) {
                out.push_back(t);
                continue;
            }
            const Corner middle = between(between(t.corners[0], t.corners[1], 0.5F), t.corners[2], 1.0F / 3.0F);
            for (std::size_t i = 0; i < poly.size(); ++i) {
                Triangle piece = t;
                piece.corners = {middle, poly[i], poly[(i + 1) % poly.size()]};
                out.push_back(piece);
            }
            ++split;
        }
        p.triangles = std::move(out);
    }
    if (split > 0)
        report += " " + std::to_string(split) + " triangles cut where another's corner lies on them;";
}

// `stretch_whole ... each`: each piece of joined triangles in the box moved as far as its own middle moves (or the
// point of `about` it is of)
void move_each(Map &map, std::string &report)
{
    for (const khdays::assets::days::StretchWhole &w : map.wholes) {
        if (!w.each)
            continue;
        std::vector<Triangle *> held;
        for (Packet &p : map.background)
            for (Triangle &t : p.triangles)
                if (!t.held && w.takes(p.texture) &&
                    std::all_of(t.corners.begin(), t.corners.end(),
                                [&](const Corner &c) { return w.holds(c.x, c.y, c.z); }))
                    held.push_back(&t);
        const std::vector<std::size_t> piece_of = joined(held);
        std::map<std::size_t, khdays::assets::days::StretchWhole> pieces;
        for (std::size_t i = 0; i < held.size(); ++i) {
            const auto [piece, fresh] = pieces.try_emplace(piece_of[i]);
            auto &box = piece->second.box;
            if (fresh)
                box = {INFINITY, INFINITY, INFINITY, -INFINITY, -INFINITY, -INFINITY};
            for (const Corner &c : held[i]->corners) {
                const double v[3] = {c.x, c.y, c.z};
                for (std::size_t a = 0; a < 3; ++a) {
                    box[a] = std::fmin(box[a], v[a]);
                    box[a + 3] = std::fmax(box[a + 3], v[a]);
                }
            }
        }
        if (!w.about.empty())
            for (const auto &[first, shape] : shapes_of(held, piece_of)) {
                khdays::assets::days::StretchWhole &piece = pieces[first];
                piece.at =
                    *std::min_element(w.about.begin(), w.about.end(),
                                      [&s = shape](const auto &a, const auto &b) { return s.off(a) < s.off(b); });
                piece.follows = true;
            }
        for (std::size_t i = 0; i < held.size(); ++i) {
            const auto shift = pieces[piece_of[i]].shift(map.stretches);
            for (Corner &c : held[i]->corners) {
                c.x += static_cast<float>(shift[0]);
                c.z += static_cast<float>(shift[2]);
            }
            held[i]->held = true;
        }
        report += " " + std::to_string(held.size()) + " triangles moved in " + std::to_string(pieces.size()) +
                  " pieces of their own;";
    }
}

// `stretch_warp ... cut`: the triangles it moves cut at its heights, then at its knots, before the stretches (where they
// will put the knots)
void cut_at_knots(Map &map)
{
    for (const khdays::assets::days::MapWarp &wp : map.warps) {
        if (!wp.cut)
            continue;
        std::vector<float> knots; // (back through the stretches: the map's own places)
        for (const auto &k : wp.knots) {
            double v = k[0];
            for (auto st = map.stretches.rbegin(); st != map.stretches.rend(); ++st)
                v = st->axis == wp.axis ? st->undo(v) : v;
            knots.push_back(static_cast<float>(v));
        }
        const auto y_lo = static_cast<float>(wp.y_lo), y_hi = static_cast<float>(wp.y_hi);
        float side_lo = -INFINITY, side_hi = INFINITY; // (the side's limits, the map's own places too)
        if (wp.side >= 0) {
            double l = wp.side_lo, h = wp.side_hi;
            for (auto st = map.stretches.rbegin(); st != map.stretches.rend(); ++st)
                if (st->axis == wp.side)
                    l = st->undo(l), h = st->undo(h);
            side_lo = static_cast<float>(l), side_hi = static_cast<float>(h);
        }
        const auto cut_at = [&](int axis, float v) {
            for (Packet &p : map.background) {
                std::vector<Triangle> out;
                out.reserve(p.triangles.size());
                for (const Triangle &t : p.triangles) {
                    std::array<float, 3> lo{INFINITY, INFINITY, INFINITY}, hi{-INFINITY, -INFINITY, -INFINITY};
                    bool reached = !t.held, near = false;
                    for (Corner c : t.corners) {
                        for (int a = 0; a < 3; ++a) {
                            lo[static_cast<std::size_t>(a)] = std::fmin(lo[static_cast<std::size_t>(a)], on_axis(c, a));
                            hi[static_cast<std::size_t>(a)] = std::fmax(hi[static_cast<std::size_t>(a)], on_axis(c, a));
                        }
                        double across = on_axis(c, wp.across);
                        for (const khdays::assets::days::MapStretch &st : map.stretches)
                            across = st.axis == wp.across ? st.apply(across) : across;
                        reached = reached && (wp.rise || wp.weight(across) > 0.0);
                        near = near || wp.weight(across) > 0.0; // (a rise's: a floor partly in its reach too)
                    }
                    reached = reached && near;
                    const auto along = static_cast<std::size_t>(wp.axis), on = static_cast<std::size_t>(axis);
                    reached = reached && hi[along] > knots.front() && lo[along] < knots.back();
                    reached = reached && (axis == 1 || (lo[1] >= y_lo && hi[1] <= y_hi));
                    const auto side = static_cast<std::size_t>(std::max(wp.side, 0));
                    reached =
                        reached && (wp.side < 0 || axis == wp.side || (lo[side] >= side_lo && hi[side] <= side_hi));
                    if (!reached || lo[on] > v - 1e-3F || hi[on] < v + 1e-3F) {
                        out.push_back(t);
                        continue;
                    }
                    const std::vector<Corner> poly(t.corners.begin(), t.corners.end());
                    fan(cut(poly, axis, v, true), t, out);
                    fan(cut(poly, axis, v, false), t, out);
                }
                p.triangles = std::move(out);
            }
        };
        if (!wp.rise) { // (a rise draws out the walls over the floor it moves, up from their feet)
            cut_at(1, y_lo);
            cut_at(1, y_hi);
        }
        if (wp.side >= 0) {
            cut_at(wp.side, side_lo);
            cut_at(wp.side, side_hi);
        }
        for (const float v : knots)
            cut_at(wp.axis, v);
    }
}

// How far the pieces `stretch_lay` lays go over what is beside them: their corners stand on others' edges, where a
// pixel could fall between
constexpr float kLayOver = 0.004F;

// `stretch_lay`: each line's part of the background (cut to its box) taken out and laid anew, as its ranges say, where
// the stretches take its ends; the stretches then leave it
void lay_parts(Map &map, std::string &report)
{
    for (const MapLay &lay : map.lays) {
        const auto axis = static_cast<std::size_t>(lay.axis), other = axis == 0 ? std::size_t{2} : std::size_t{0};
        std::array<float, 6> box = lay.box;
        box[axis] = std::max(box[axis], static_cast<float>(lay.ranges.front()[0]));
        box[axis + 3] = std::min(box[axis + 3], static_cast<float>(lay.ranges.back()[1]));
        const auto slabs_along = [&](const MapLay &l, std::size_t a, std::size_t b) {
            return l.slabs([&](double at, double y) {
                std::array<double, 3> p{};
                p[a] = at, p[1] = y, p[b] = (lay.box[b] + lay.box[b + 3]) / 2.0;
                return stretched(map, p)[a];
            });
        };
        const auto slabs = slabs_along(lay, axis, other);
        // (`across`: the other axis's pieces, each slab's part of one laid as both say; else one piece left to the lines)
        const bool both = !lay.across.empty();
        std::vector<MapLay::Slab> slabs_across(1);
        if (both) {
            MapLay crosswise = lay;
            crosswise.axis = static_cast<int>(other), crosswise.ranges = lay.across;
            slabs_across = slabs_along(crosswise, other, axis);
            box[other] = std::max(box[other], static_cast<float>(lay.across.front()[0]));
            box[other + 3] = std::min(box[other + 3], static_cast<float>(lay.across.back()[1]));
        }
        // each triangle's part in the box, and what is left of it about that
        struct Taken final {
            std::size_t packet;
            Triangle from;
            std::vector<Corner> part;
        };
        std::vector<Taken> taken;
        float first = INFINITY, last = -INFINITY;
        for (std::size_t pk = 0; pk < map.background.size(); ++pk) {
            Packet &p = map.background[pk];
            if (!lay.takes(p.texture))
                continue;
            std::vector<Triangle> out;
            out.reserve(p.triangles.size());
            for (const Triangle &t : p.triangles) {
                std::vector<Corner> rest(t.corners.begin(), t.corners.end());
                std::vector<Triangle> about;
                for (int a = 0; a < 3 && !t.held; ++a)
                    for (const bool below : {false, true}) {
                        const float v = box[static_cast<std::size_t>(below ? a + 3 : a)];
                        fan(cut(rest, a, v, !below), t, about);
                        rest = cut(rest, a, v, below);
                    }
                if (t.held || rest.size() < 3) {
                    out.push_back(t);
                    continue;
                }
                for (Corner &c : rest) {
                    first = std::fmin(first, on_axis(c, static_cast<int>(other)));
                    last = std::fmax(last, on_axis(c, static_cast<int>(other)));
                }
                out.insert(out.end(), about.begin(), about.end());
                taken.push_back({pk, t, std::move(rest)});
            }
            p.triangles = std::move(out);
        }
        // (`light`) the taken triangles as the lines draw them out along the axis (in their own planes still)
        std::vector<LitFace> lit;
        for (const Taken &piece : taken) {
            if (!lay.light)
                break;
            LitFace &l = lit.emplace_back(lit_face(piece.from.corners));
            for (auto &p : l.place)
                for (const khdays::assets::days::MapStretch &st : map.stretches)
                    if (st.axis == lay.axis || (both && st.axis == static_cast<int>(other)))
                        p[static_cast<std::size_t>(st.axis)] =
                            static_cast<float>(st.apply(p[static_cast<std::size_t>(st.axis)]));
        }
        // the `stretch y` lines: the laid pieces raised as they move `follow`, else each corner by them
        const double rise = std::isnan(lay.follow) ? 0.0 : stretched(map, {0.0, lay.follow, 0.0})[1] - lay.follow;
        std::size_t laid = 0;
        // a slab's range on its axis, a little over its ends
        const auto range = [](const MapLay::Slab &s) {
            const double over = kLayOver * std::fabs((s.from[1] - s.from[0]) / (s.to[1] - s.to[0]));
            return std::array<float, 2>{static_cast<float>(std::min(s.from[0], s.from[1]) - over),
                                        static_cast<float>(std::max(s.from[0], s.from[1]) + over)};
        };
        for (std::size_t n = 0; n < taken.size(); ++n)
            for (std::size_t k = 0; k < slabs.size() * slabs_across.size(); ++k) {
                const MapLay::Slab &s = slabs[k / slabs_across.size()], &s2 = slabs_across[k % slabs_across.size()];
                const Taken &piece = taken[n];
                const auto r = range(s);
                std::vector<Corner> poly = cut(cut(piece.part, lay.axis, r[0], false), lay.axis, r[1], true);
                if (both) {
                    const auto r2 = range(s2);
                    poly = cut(cut(poly, static_cast<int>(other), r2[0], false), static_cast<int>(other), r2[1], true);
                }
                for (Corner &c : poly) {
                    float &v = on_axis(c, lay.axis);
                    const double f = (v - s.from[0]) / (s.from[1] - s.from[0]);
                    v = static_cast<float>(s.to[0] + (s.to[1] - s.to[0]) * f);
                    if (float &w = on_axis(c, static_cast<int>(other)); both)
                        w = static_cast<float>(s2.to[0] +
                                               (s2.to[1] - s2.to[0]) * (w - s2.from[0]) / (s2.from[1] - s2.from[0]));
                    if (lay.light)
                        light_from(lit, lit[n], c);
                    c.y += static_cast<float>(s.up[0] + (s.up[1] - s.up[0]) * f);
                    if (float &w = on_axis(c, static_cast<int>(other)); !lay.arch.empty()) // (a vault's ends)
                        w += w < first + kLayOver ? -kLayOver : w > last - kLayOver ? kLayOver : 0.0F;
                    for (const khdays::assets::days::MapStretch &st : map.stretches) // (the other lines' as the rest)
                        if (float &w = on_axis(c, static_cast<int>(other)); st.axis == static_cast<int>(other)) {
                            if (!both)
                                w = static_cast<float>(st.apply(w));
                        } else if (st.axis == 1 && std::isnan(lay.follow)) {
                            c.y = static_cast<float>(st.apply(c.y));
                        }
                    c.y += static_cast<float>(rise);
                }
                if ((s.from[1] < s.from[0]) != (both && s2.from[1] < s2.from[0])) // (turned over: its front kept)
                    std::reverse(poly.begin(), poly.end());
                Triangle put = piece.from;
                put.held = true;
                std::vector<Triangle> &out = map.background[piece.packet].triangles;
                const std::size_t before = out.size();
                fan(poly, put, out);
                laid += out.size() - before;
            }
        report += " " + std::to_string(taken.size()) + " triangles laid anew as " + std::to_string(laid) + ";";
    }
}

// `stretch_hold` and `stretch_light`: their triangles marked (the map's own places); the light the lit ones take, the
// map's triangles of their pictures drawn out by the lines (each left by those its holds name)
std::vector<LitFace> mark_holds_and_lights(Map &map)
{
    std::vector<LitFace> light;
    for (Packet &p : map.background)
        for (Triangle &t : p.triangles) {
            if (t.held)
                continue; // (a `move_part`'s)
            const auto holds = [&](const std::array<float, 6> &box, const std::vector<int> &textures) {
                return takes(textures, p.texture) &&
                       std::all_of(t.corners.begin(), t.corners.end(), [&](const Corner &c) { return in_box(box, c); });
            };
            for (const MapHold &h : map.holds)
                if (holds(h.box, h.textures))
                    t.hold |= static_cast<std::uint8_t>(1U << h.axis);
            for (std::size_t n = 0; n < map.lights.size(); ++n)
                if (t.relit < 0 && holds(map.lights[n].box, map.lights[n].textures)) {
                    t.relit = static_cast<std::int16_t>(n);
                    std::array<Corner, 3> drawn = t.corners;
                    for (Corner &c : drawn)
                        for (const khdays::assets::days::MapStretch &st : map.stretches)
                            if (((t.hold >> st.axis) & 1U) == 0)
                                on_axis(c, st.axis) = static_cast<float>(st.apply(on_axis(c, st.axis)));
                    light.push_back(lit_face(drawn));
                }
        }
    return light;
}

} // namespace

// The map drawn out along x, y or z (`stretch`): its corners past each line moved. A triangle across a line has its moved
// corners' picture places carried on along its own picture (its texels kept their size) on each way its packet tiles
// the picture (repeated, and its places past one picture's; every way for a `stretch_tile` texture, its picture then
// repeated), else the picture is drawn out with it: a packet within one picture is a part of a page of several (an
// atlas), whose neighbours carrying on would show. A triangle wholly in a `stretch_whole` box is moved as one, as far as
// the box's middle (or its `at` point). A `stretch_repeat` part across a line is cut there: its near side stays, its
// far side moves, and the gap is filled with copies of the slice of it before the line, each about a period wide. A
// `stretch_even` part is drawn out evenly along its axis, its picture with it.
void stretch_background(Map &map, std::string &report, const std::vector<int> &packet_group)
{
    if (map.stretches.empty() && map.warps.empty() && map.plan.empty() && map.lays.empty() && map.lay.faces.empty() &&
        map.repaints.empty())
        return;
    // a group's part: its bounds as its box (its middle what it follows)
    for (khdays::assets::days::StretchWhole &w : map.wholes) {
        if (w.group < 0)
            continue;
        std::array<double, 6> b{INFINITY, INFINITY, INFINITY, -INFINITY, -INFINITY, -INFINITY};
        for (std::size_t pk = 0; pk < map.background.size() && pk < packet_group.size(); ++pk)
            if (packet_group[pk] == w.group)
                for (const Triangle &t : map.background[pk].triangles)
                    for (const Corner &c : t.corners) {
                        const double v[3] = {c.x, c.y, c.z};
                        for (std::size_t a = 0; a < 3; ++a) {
                            b[a] = std::fmin(b[a], v[a]);
                            b[a + 3] = std::fmax(b[a + 3], v[a]);
                        }
                    }
        if (b[0] <= b[3])
            w.box = b;
        else
            report += " stretch_whole group " + std::to_string(w.group) + ": the map has none;";
    }
    repaint(map, packet_group, report);
    const std::vector<LitFace> drawn_light = mark_holds_and_lights(map);
    move_each(map, report);
    lay_parts(map, report);
    const StillPictures still = still_pictures(map);
    cut_at_knots(map);
    const auto dot = [](const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    std::size_t moved_n = 0, across = 0, drawn_out = 0, whole_n = 0, repeated = 0;
    // the whole parts moved first, and the triangles of each repeated part marked (the map's own units)
    for (std::size_t pk = 0; pk < map.background.size(); ++pk)
        for (Triangle &t : map.background[pk].triangles) {
            const int group = pk < packet_group.size() ? packet_group[pk] : -1;
            if (t.held)
                continue; // (a `move_part`'s)
            for (const khdays::assets::days::StretchWhole &w : map.wholes) {
                const auto &cs = t.corners;
                const bool in =
                    !w.each && !w.faces && w.takes(map.background[pk].texture) &&
                    (w.group >= 0 ? group == w.group
                                  : w.holds(cs[0].x, cs[0].y, cs[0].z) && w.holds(cs[1].x, cs[1].y, cs[1].z) &&
                                        w.holds(cs[2].x, cs[2].y, cs[2].z));
                if (!in)
                    continue;
                const auto shift = w.shift(map.stretches);
                for (Corner &c : t.corners) {
                    c.x += static_cast<float>(shift[0]);
                    c.z += static_cast<float>(shift[2]);
                }
                t.held = true;
                ++whole_n;
                break;
            }
            const auto holds = [&](const std::array<float, 6> &box, const std::vector<int> &textures) {
                return !t.held && takes(textures, map.background[pk].texture) && in_box(box, t.corners[0]) &&
                       in_box(box, t.corners[1]) && in_box(box, t.corners[2]);
            };
            for (std::size_t r = 0; r < map.repeats.size() && t.repeat < 0; ++r)
                if (holds(map.repeats[r].box, map.repeats[r].textures))
                    t.repeat = static_cast<int>(r);
            for (std::size_t e = 0; e < map.evens.size(); ++e) {
                int &even = t.even[map.evens[e].axis == 0 ? 0 : 1];
                if (even < 0 && holds(map.evens[e].box, map.evens[e].textures))
                    even = static_cast<int>(e);
            }
        }
    split_bends(map, report);
    for (const khdays::assets::days::MapStretch &st : map.stretches) {
        const float at_line = static_cast<float>(st.at), by = static_cast<float>(st.by);
        // each repeated part's reach on the axis now (the lines before this one moved it): repeated when across
        std::vector<std::array<float, 2>> reach(map.repeats.size(), {INFINITY, -INFINITY});
        for (const Packet &p : map.background)
            for (const Triangle &t : p.triangles)
                if (t.repeat >= 0 && !t.held)
                    for (Corner c : t.corners) {
                        auto &r = reach[static_cast<std::size_t>(t.repeat)];
                        r[0] = std::fmin(r[0], on_axis(c, st.axis)), r[1] = std::fmax(r[1], on_axis(c, st.axis));
                    }
        for (Packet &p : map.background) {
            const int listed = listed_ways(map, p), ways = carried_on(map, p);
            const bool tiles_s = (ways & 1) != 0, tiles_t = (ways & 2) != 0;
            std::vector<Triangle> out;
            out.reserve(p.triangles.size());
            for (Triangle t : p.triangles) {
                if (t.held || ((t.hold >> st.axis) & 1U) != 0) {
                    out.push_back(t);
                    continue;
                }
                if (t.repeat >= 0 && st.factor == 0.0 && st.over == 0.0 &&
                    map.repeats[static_cast<std::size_t>(t.repeat)].axis == st.axis &&
                    !std::isnan(map.repeats[static_cast<std::size_t>(t.repeat)].from)) {
                    // (`from`: its slice there copied into the gap; a triangle across the line cut, its far side moved)
                    const MapRepeat &part = map.repeats[static_cast<std::size_t>(t.repeat)];
                    const float at = std::isnan(part.at) ? at_line : part.at;
                    const int n = std::max(1, static_cast<int>(std::lround(std::fabs(by) / part.period)));
                    const float q = std::fabs(by) / static_cast<float>(n);
                    const bool forward = by > 0.0F;
                    const float edge = forward ? part.from - q : part.from + q;
                    const std::vector<Corner> poly{t.corners[0], t.corners[1], t.corners[2]};
                    const std::vector<Corner> slice = cut(cut(poly, st.axis, std::min(edge, part.from), false), st.axis,
                                                          std::max(edge, part.from), true);
                    for (int k = 1; k <= n && slice.size() >= 3; ++k) {
                        std::vector<Corner> copy = slice;
                        for (Corner &c : copy) {
                            float &v = on_axis(c, st.axis);
                            v = at + (forward ? 1.0F : -1.0F) * static_cast<float>(k - 1) * q + (v - edge);
                        }
                        fan(copy, t, out);
                    }
                    float lo = INFINITY, hi = -INFINITY;
                    for (Corner c : t.corners)
                        lo = std::fmin(lo, on_axis(c, st.axis)), hi = std::fmax(hi, on_axis(c, st.axis));
                    if (slice.size() >= 3)
                        ++repeated;
                    if (lo < at && hi > at) {
                        std::vector<Corner> far = cut(poly, st.axis, at, !forward);
                        for (Corner &c : far)
                            on_axis(c, st.axis) += by;
                        fan(cut(poly, st.axis, at, forward), t, out);
                        fan(far, t, out);
                        continue;
                    }
                } else if (t.repeat >= 0 && st.factor == 0.0 && st.over == 0.0 &&
                           (map.repeats[static_cast<std::size_t>(t.repeat)].axis < 0 ||
                            map.repeats[static_cast<std::size_t>(t.repeat)].axis == st.axis)) {
                    const auto &r = reach[static_cast<std::size_t>(t.repeat)];
                    const MapRepeat &part = map.repeats[static_cast<std::size_t>(t.repeat)];
                    const float at = std::isnan(part.at) ? at_line : part.at;
                    if (r[0] < at && r[1] > at) {
                        // cut at the line; the far side moved; copies of the slice before the line across the gap
                        const float period = part.period;
                        const int n = std::max(1, static_cast<int>(std::lround(std::fabs(by) / period)));
                        const float q = std::fabs(by) / static_cast<float>(n);
                        const bool forward = by > 0.0F; // the far side is past the line
                        const std::vector<Corner> poly{t.corners[0], t.corners[1], t.corners[2]};
                        std::vector<Corner> near = cut(poly, st.axis, at, forward);
                        std::vector<Corner> far = cut(poly, st.axis, at, !forward);
                        for (Corner &c : far)
                            on_axis(c, st.axis) += by;
                        fan(near, t, out);
                        fan(far, t, out);
                        // (a part ending less than a period before the line: its slice drawn out to the period)
                        const float from = forward ? std::max(at - q, r[0]) : std::min(at + q, r[1]);
                        const float size = q / std::fabs(at - from);
                        std::vector<Corner> slice = cut(near, st.axis, from, !forward);
                        for (int k = 1; k <= n && slice.size() >= 3; ++k) {
                            std::vector<Corner> copy = slice;
                            for (Corner &c : copy) {
                                float &v = on_axis(c, st.axis);
                                v = at + (forward ? 1.0F : -1.0F) * static_cast<float>(k - 1) * q + (v - from) * size;
                            }
                            fan(copy, t, out);
                        }
                        ++repeated;
                        continue;
                    }
                }
                if (st.axis != 1 && t.even[st.axis == 0 ? 0 : 1] >= 0) { // (after the lines)
                    out.push_back(t);
                    continue;
                }
                // each corner moved (by `by`, or half on the line); all alike: the triangle moved whole
                float d[3];
                bool moved[3];
                for (int c = 0; c < 3; ++c) {
                    const float v = on_axis(t.corners[c], st.axis);
                    d[c] = static_cast<float>(st.apply(v) - v);
                    moved[c] = d[c] != 0.0F;
                }
                if (!moved[0] && !moved[1] && !moved[2]) {
                    out.push_back(t);
                    continue;
                }
                const Triangle before = t;
                for (int c = 0; c < 3; ++c)
                    on_axis(t.corners[c], st.axis) += d[c];
                if (d[0] == d[1] && d[1] == d[2]) {
                    ++moved_n;
                    out.push_back(t);
                    continue;
                }
                ++across;
                const Corner &a = before.corners[0], &b = before.corners[1], &c = before.corners[2];
                const float e1[3] = {b.x - a.x, b.y - a.y, b.z - a.z}, e2[3] = {c.x - a.x, c.y - a.y, c.z - a.z};
                const float d11 = dot(e1, e1), d12 = dot(e1, e2), d22 = dot(e2, e2), det = d11 * d22 - d12 * d12;
                // (a sliver, its sides under 0.06 degrees apart -- a cut's, split_bends' -- has no width to carry its
                // picture on by: det is rounding there, and its places would run over pictures; drawn out instead)
                if (!(tiles_s || tiles_t) || st.factor > 0.0 || st.drawn || std::fabs(det) < 1e-6F * d11 * d22) {
                    ++drawn_out;
                    out.push_back(t);
                    continue;
                }
                for (int k = 0; k < 3; ++k) {
                    if (!moved[k])
                        continue;
                    Corner &o = t.corners[k];
                    const float q[3] = {o.x - a.x, o.y - a.y, o.z - a.z};
                    const float q1 = dot(q, e1), q2 = dot(q, e2);
                    const float u = (d22 * q1 - d12 * q2) / det, v = (d11 * q2 - d12 * q1) / det;
                    if (tiles_s)
                        o.s = a.s + u * (b.s - a.s) + v * (c.s - a.s);
                    if (tiles_t)
                        o.t = a.t + u * (b.t - a.t) + v * (c.t - a.t);
                }
                out.push_back(t);
            }
            p.triangles = std::move(out);
            // (its picture repeated where its places now run past it)
            p.repeat_s = p.repeat_s || (listed & 1) != 0;
            p.repeat_t = p.repeat_t || (listed & 2) != 0;
        }
    }
    // `stretch_even`: those parts' corners, left by the lines, between their ends' new places
    std::size_t evened = 0;
    for (Packet &p : map.background)
        for (Triangle &t : p.triangles) {
            for (const int e : t.even)
                if (e >= 0)
                    for (Corner &c : t.corners) {
                        const MapEven &even = map.evens[static_cast<std::size_t>(e)];
                        on_axis(c, even.axis) = even.apply(map.stretches, on_axis(c, even.axis));
                    }
            evened += t.even[0] >= 0 || t.even[1] >= 0 ? 1U : 0U;
        }
    if (!map.evens.empty())
        report += " " + std::to_string(evened) + " triangles drawn out evenly;";
    // `stretch_warp`: each corner remapped where it stands (after the stretches); a face drawn out carries its
    // picture on as a stretch's does
    std::size_t warped = 0;
    for (const khdays::assets::days::MapWarp &wp : map.warps)
        for (Packet &p : map.background) {
            const int listed = listed_ways(map, p), ways = carried_on(map, p);
            const bool tiles_s = (ways & 1) != 0, tiles_t = (ways & 2) != 0;
            // (a `cut` warp's triangles cut where its weight starts and stops fading, here where they stand, as the
            // collision's (MapWarp::pieces): one across the fade, bent at its corners only, folds over)
            for (const double at : {wp.lo - wp.falloff, wp.lo, wp.hi, wp.hi + wp.falloff}) {
                if (!wp.cut || wp.rise || !(wp.falloff > 0.0 || wp.whole))
                    break;
                if (wp.whole && at != wp.lo && at != wp.hi) // (a `whole` warp's: at its edges alone)
                    continue;
                const auto v = static_cast<float>(at);
                std::vector<Triangle> out;
                out.reserve(p.triangles.size());
                for (const Triangle &t : p.triangles) {
                    float lo = INFINITY, hi = -INFINITY;
                    bool near = false;
                    for (Corner c : t.corners) {
                        lo = std::fmin(lo, on_axis(c, wp.across)), hi = std::fmax(hi, on_axis(c, wp.across));
                        near = near || (wp.within({c.x, c.y, c.z}) && wp.weight(on_axis(c, wp.across)) > 0.0);
                    }
                    if (t.held || !wp.takes(p.texture) || !near || lo > v - 1e-3F || hi < v + 1e-3F) {
                        out.push_back(t);
                        continue;
                    }
                    const std::vector<Corner> poly(t.corners.begin(), t.corners.end());
                    fan(cut(poly, wp.across, v, true), t, out);
                    fan(cut(poly, wp.across, v, false), t, out);
                }
                p.triangles = std::move(out);
            }
            for (Triangle &t : p.triangles) {
                // (a rise moves laid and whole parts too, their pictures drawn out: a place's height, not a remap
                // their own laying would undo; Olympus Coliseum's ring raised to Days's, its laid top and side band)
                if ((t.held && !wp.rise) || !wp.takes(p.texture))
                    continue;
                const Triangle before = t;
                bool moved[3]{};
                // (a `whole` warp's triangle by its middle: all its corners or none, those on the edge with it)
                const double middle = (on_axis(t.corners[0], wp.across) + on_axis(t.corners[1], wp.across) +
                                       on_axis(t.corners[2], wp.across)) /
                                      3.0;
                if (wp.whole && !wp.takes_whole(middle))
                    continue;
                for (int c = 0; c < 3; ++c) {
                    Corner &o = t.corners[c];
                    const auto q = wp.whole ? wp.apply_full({o.x, o.y, o.z}) : wp.apply({o.x, o.y, o.z});
                    const auto y = static_cast<float>(q[1]); // (a rise's, or a warp of the heights)
                    moved[c] = static_cast<float>(q[0]) != o.x || y != o.y || static_cast<float>(q[2]) != o.z;
                    o.x = static_cast<float>(q[0]), o.y = y, o.z = static_cast<float>(q[2]);
                }
                if (!moved[0] && !moved[1] && !moved[2])
                    continue;
                ++warped;
                const Corner &a = before.corners[0], &b = before.corners[1], &c = before.corners[2];
                const float e1[3] = {b.x - a.x, b.y - a.y, b.z - a.z}, e2[3] = {c.x - a.x, c.y - a.y, c.z - a.z};
                const float d11 = dot(e1, e1), d12 = dot(e1, e2), d22 = dot(e2, e2), det = d11 * d22 - d12 * d12;
                if (!(tiles_s || tiles_t) || before.held || !(det > 1e-6F * d11 * d22))
                    continue;
                for (int k = 0; k < 3; ++k) {
                    if (!moved[k])
                        continue;
                    Corner &o = t.corners[k];
                    const float q[3] = {o.x - a.x, o.y - a.y, o.z - a.z};
                    const float q1 = dot(q, e1), q2 = dot(q, e2);
                    const float u = (d22 * q1 - d12 * q2) / det, v = (d11 * q2 - d12 * q1) / det;
                    if (tiles_s)
                        o.s = a.s + u * (b.s - a.s) + v * (c.s - a.s);
                    if (tiles_t)
                        o.t = a.t + u * (b.t - a.t) + v * (c.t - a.t);
                }
            }
            p.repeat_s = p.repeat_s || (listed & 1) != 0;
            p.repeat_t = p.repeat_t || (listed & 2) != 0;
        }
    if (!map.warps.empty())
        report += " " + std::to_string(warped) + " triangles warped;";
    lay_mesh(map, report);
    lay_ground(map, report);
    seat_named(map, report);
    put_pictures_back(map, still);
    add_floors(map, report);
    lay_paving(map, report);
    // (each lit one cut on a grid of the room's places first: two beside each other then have corners at the same
    // places along their edge, and the light bends alike on both sides of it)
    constexpr float kLightGrid = 0.375F;
    std::size_t relit = 0;
    for (Packet &p : map.background) {
        std::vector<Triangle> out;
        out.reserve(p.triangles.size());
        for (Triangle &t : p.triangles) {
            if (t.relit < 0) {
                out.push_back(t);
                continue;
            }
            const LitFace own = lit_face(t.corners);
            // (`mirror`: the light of its image, a corner's and its plane's, the corners the other way round)
            const MapLight &light = map.lights[static_cast<std::size_t>(t.relit)];
            float plane = light.across;
            for (const khdays::assets::days::MapStretch &st : map.stretches)
                if (st.axis == light.mirror)
                    plane = static_cast<float>(st.apply(plane));
            const auto image = [&](Corner c) {
                if (light.mirror >= 0)
                    on_axis(c, light.mirror) = 2.0F * plane - on_axis(c, light.mirror);
                return c;
            };
            const LitFace seen =
                light.mirror < 0 ? own : lit_face({image(t.corners[0]), image(t.corners[2]), image(t.corners[1])});
            const auto &n = own.normal;
            const int drop = std::fabs(n[0]) > std::fabs(n[1]) ? (std::fabs(n[0]) > std::fabs(n[2]) ? 0 : 2)
                                                               : (std::fabs(n[1]) > std::fabs(n[2]) ? 1 : 2);
            std::vector<std::vector<Corner>> pieces{{t.corners.begin(), t.corners.end()}};
            for (int axis = 0; axis < 3; ++axis) {
                if (axis == drop)
                    continue;
                std::vector<std::vector<Corner>> next;
                for (std::vector<Corner> &poly : pieces) {
                    float lo = INFINITY, hi = -INFINITY;
                    for (Corner c : poly)
                        lo = std::fmin(lo, on_axis(c, axis)), hi = std::fmax(hi, on_axis(c, axis));
                    for (float at = std::floor(lo / kLightGrid + 1.0F) * kLightGrid; at < hi - 1e-4F;
                         at += kLightGrid) {
                        if (at <= lo + 1e-4F)
                            continue;
                        if (std::vector<Corner> below = cut(poly, axis, at, true); below.size() >= 3)
                            next.push_back(std::move(below));
                        poly = cut(poly, axis, at, false);
                    }
                    if (poly.size() >= 3)
                        next.push_back(std::move(poly));
                }
                pieces = std::move(next);
            }
            for (std::vector<Corner> &poly : pieces) {
                for (Corner &c : poly) {
                    Corner lit = image(c);
                    light_from(drawn_light, seen, lit);
                    c.r = lit.r, c.g = lit.g, c.b = lit.b, c.a = lit.a;
                }
                fan(poly, t, out);
            }
            ++relit;
        }
        p.triangles = std::move(out);
        for (Triangle &t : p.triangles)
            t.held = false, t.repeat = -1, t.even = {-1, -1}, t.still = -1, t.hold = 0, t.relit = -1, t.paved = false;
    }
    if (!map.lights.empty())
        report += " " + std::to_string(relit) + " triangles lit anew;";
    report += " stretched: " + std::to_string(moved_n) + " triangles moved, " + std::to_string(across) +
              " drawn out (" + std::to_string(drawn_out) + " with their picture), " + std::to_string(whole_n) +
              " moved whole, " + std::to_string(repeated) + " cut and repeated;";
}

// A collision face of the map's (KH2's units, the room's axes) stretched as its drawing is
void stretch_face(const Map &map, kh2::CollisionFace &f)
{
    // its group's `move_group` and a `move_part` holding it whole (kept from the stretches), as the room's collision
    // moves its own (kh2_collision.cpp): its steps where its floor is (a part sized by its texture's box alone, or
    // `joined`, is the drawing's: a face has no picture)
    for (const khdays::assets::days::GroupMove &m : map.moves)
        if (m.group == static_cast<int>(f.group))
            for (auto &c : f.corners) {
                const auto at = m.apply({c[0] * kDaysPerKh2, c[1] * kDaysPerKh2, c[2] * kDaysPerKh2});
                for (std::size_t a = 0; a < 3; ++a)
                    c[a] = static_cast<float>(at[a] / kDaysPerKh2);
            }
    for (const MapPiece &part : map.parts) {
        if (part.joined || !std::all_of(f.corners.begin(), f.corners.end(), [&](const auto &c) {
                return part.holds(c[0] * kDaysPerKh2, c[1] * kDaysPerKh2, c[2] * kDaysPerKh2);
            }))
            continue;
        for (auto &c : f.corners) {
            const auto at = part.apply({c[0] * kDaysPerKh2, c[1] * kDaysPerKh2, c[2] * kDaysPerKh2});
            for (std::size_t a = 0; a < 3; ++a)
                c[a] = static_cast<float>(at[a] / kDaysPerKh2);
        }
        if (part.mirrored())
            std::swap(f.corners[1], f.corners[2]);
        return;
    }
    for (const khdays::assets::days::StretchWhole &w : map.wholes) {
        if (!w.textures.empty() || w.each)
            continue; // (drawing only: a face has no picture, and the floor in a forest's box stays the floor)
        bool in = w.group < 0 || static_cast<int>(f.group) == w.group;
        for (const auto &c : f.corners)
            in = in && (w.group >= 0 || w.holds(c[0] * kDaysPerKh2, c[1] * kDaysPerKh2, c[2] * kDaysPerKh2));
        if (in) {
            const auto shift = w.shift(map.stretches);
            for (auto &c : f.corners) {
                c[0] += static_cast<float>(shift[0] / kDaysPerKh2);
                c[2] += static_cast<float>(shift[2] / kDaysPerKh2);
            }
            return;
        }
    }
    for (const khdays::assets::days::MapStretch &st : map.stretches)
        for (auto &c : f.corners) {
            float &v = c[static_cast<std::size_t>(st.axis)];
            v = static_cast<float>(st.apply(v * kDaysPerKh2) / kDaysPerKh2);
        }
    for (const khdays::assets::days::MapWarp &wp : map.warps)
        for (auto &c : f.corners) {
            if (wp.drawing_only()) // (a warp of pictures: the drawing's alone)
                break;
            const auto q = wp.apply({c[0] * kDaysPerKh2, c[1] * kDaysPerKh2, c[2] * kDaysPerKh2});
            c[0] = static_cast<float>(q[0] / kDaysPerKh2), c[2] = static_cast<float>(q[2] / kDaysPerKh2);
            c[1] = wp.rise || wp.axis == 1 ? static_cast<float>(q[1] / kDaysPerKh2) : c[1];
        }
    if (!map.plan.empty())
        for (auto &c : f.corners) {
            const auto q = map.plan.put({c[0] * kDaysPerKh2, c[1] * kDaysPerKh2, c[2] * kDaysPerKh2});
            for (std::size_t k = 0; k < 3; ++k)
                c[k] = static_cast<float>(q[k] / kDaysPerKh2);
        }
}

} // namespace khdays::kh2_map
