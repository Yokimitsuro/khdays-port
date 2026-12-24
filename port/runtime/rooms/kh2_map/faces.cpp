// The settings' changes to a map's faces and parts: repainted, hidden, copied, shut and moved before its stretches,
// and the holes cut through its walls after them.
#include "geometry.h"
#include "loading.h"
#include "map.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace khdays::kh2_map {

// `repaint`: each face of the texture wholly in its box moved to a packet of the other (its group's, else the first),
// drawn and laid as that picture's faces are
void repaint(Map &map, const std::vector<int> &packet_group, std::string &report)
{
    for (const MapRepaint &r : map.repaints) {
        std::size_t moved = 0;
        const auto group_of = [&](std::size_t pk) { return pk < packet_group.size() ? packet_group[pk] : -1; };
        for (std::size_t pk = 0; pk < map.background.size(); ++pk) {
            if (map.background[pk].texture != r.from)
                continue;
            std::size_t to = map.background.size();
            for (std::size_t q = 0; q < map.background.size(); ++q)
                if (map.background[q].texture == r.to && map.background[q].alpha == map.background[pk].alpha &&
                    (to == map.background.size() || group_of(q) == group_of(pk)))
                    to = q;
            if (to == map.background.size())
                continue;
            auto &from = map.background[pk].triangles;
            for (auto t = from.begin(); t != from.end();) {
                if (std::all_of(t->corners.begin(), t->corners.end(),
                                [&](const Corner &c) { return in_box(r.box, c); })) {
                    map.background[to].triangles.push_back(*t);
                    t = from.erase(t);
                    ++moved;
                } else {
                    ++t;
                }
            }
        }
        report += " repaint " + std::to_string(r.from) + " as " + std::to_string(r.to) + ": " + std::to_string(moved) +
                  " triangles;";
    }
}

namespace {

// Whether triangle `t` faces within 60 degrees of hide box `h`'s direction (any way when it has none): its front by
// its corners' order, (1 - 0) x (2 - 0), the way the port draws it (tt08's clock face +z, south)
bool facing(const MapHide &h, const Triangle &t)
{
    const std::array<float, 3> &f = h.facing;
    const float d = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (d <= 0.0F)
        return true;
    const Corner &a = t.corners[0], &p = t.corners[1], &q = t.corners[2];
    const float e0[3] = {p.x - a.x, p.y - a.y, p.z - a.z}, e1[3] = {q.x - a.x, q.y - a.y, q.z - a.z};
    const float n[3] = {e0[1] * e1[2] - e0[2] * e1[1], e0[2] * e1[0] - e0[0] * e1[2], e0[0] * e1[1] - e0[1] * e1[0]};
    const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    return l > 0.0F && (n[0] * f[0] + n[1] * f[1] + n[2] * f[2]) / (l * d) > 0.5F;
}

} // namespace

// The background's triangles one of the map's `hide_faces` lines holds taken out, before its draw entries count them
void take_out_hidden(Map &map, std::string &report)
{
    if (map.hides.empty())
        return;
    std::size_t taken = 0;
    for (Packet &p : map.background) {
        const auto end = std::remove_if(p.triangles.begin(), p.triangles.end(), [&](const Triangle &t) {
            return std::any_of(map.hides.begin(), map.hides.end(), [&](const MapHide &h) {
                return takes(h.textures, p.texture) && in_box(h.box, t.corners[0]) && in_box(h.box, t.corners[1]) &&
                       in_box(h.box, t.corners[2]) && facing(h, t);
            });
        });
        taken += static_cast<std::size_t>(p.triangles.end() - end);
        p.triangles.erase(end, p.triangles.end());
    }
    report += " " + std::to_string(taken) + " triangles hidden;";
}

// The background's triangles the map's `hide_shot` lines hold marked with them
void mark_shots(Map &map, std::string &report)
{
    if (map.shots.empty())
        return;
    std::size_t marked = 0;
    for (Packet &p : map.background)
        for (Triangle &t : p.triangles) {
            for (std::size_t k = 0; k < map.shots.size(); ++k) {
                const MapShot &s = map.shots[k];
                if (takes(s.textures, p.texture) && in_box(s.box, t.corners[0]) && in_box(s.box, t.corners[1]) &&
                    in_box(s.box, t.corners[2]))
                    t.shots |= 1U << k;
            }
            marked += t.shots != 0 ? 1 : 0;
        }
    report += " " + std::to_string(marked) + " triangles hidden in some shots;";
}

// A part's triangles moved: corners, and the normals of a specular packet
void move_piece(const MapPiece &piece, std::vector<Triangle> &triangles)
{
    for (Triangle &t : triangles) {
        if (piece.mirrored())
            std::swap(t.corners[1], t.corners[2]);
        for (Corner &c : t.corners) {
            const auto at = piece.apply({c.x, c.y, c.z});
            if (c.nx != 0.0F || c.ny != 0.0F || c.nz != 0.0F) { // (a specular packet's alone have one)
                const auto n = piece.normal({c.nx, c.ny, c.nz}, {c.x, c.y, c.z});
                c.nx = static_cast<float>(n[0]), c.ny = static_cast<float>(n[1]), c.nz = static_cast<float>(n[2]);
            }
            c.x = static_cast<float>(at[0]), c.y = static_cast<float>(at[1]), c.z = static_cast<float>(at[2]);
            const float shade = piece.shade(c.x, c.y, c.z);
            c.r *= shade, c.g *= shade, c.b *= shade;
        }
    }
}

namespace {

bool wholly_in(const MapPiece &piece, const Triangle &t)
{
    return std::all_of(t.corners.begin(), t.corners.end(), [&](const Corner &c) { return piece.holds(c.x, c.y, c.z); });
}

// `apart`: a packet's triangles of the part's own pieces of joined ones
std::vector<Triangle> own_pieces(const MapPiece &piece, std::vector<Triangle> triangles)
{
    std::vector<Triangle *> all;
    for (Triangle &t : triangles)
        all.push_back(&t);
    const std::vector<std::size_t> piece_of = joined(all);
    const std::map<std::size_t, PieceShape> shapes = shapes_of(all, piece_of);
    std::vector<Triangle> kept;
    for (std::size_t i = 0; i < all.size(); ++i)
        if (piece.own(shapes.at(piece_of[i])))
            kept.push_back(*all[i]);
    return kept;
}

} // namespace

// A part's triangles of a packet, as the part puts them
std::vector<Triangle> take_piece(const MapPiece &piece, const Packet &packet)
{
    std::vector<Triangle> kept;
    if (!piece.takes(packet.texture))
        return kept;
    for (const Triangle &t : packet.triangles) {
        if (wholly_in(piece, t)) {
            kept.push_back(t);
        } else if (piece.cut) {
            std::vector<Corner> poly(t.corners.begin(), t.corners.end());
            for (int a = 0; a < 3; ++a) {
                poly = cut(poly, a, piece.box[static_cast<std::size_t>(a)], false);
                poly = cut(poly, a, piece.box[static_cast<std::size_t>(a + 3)], true);
            }
            fan(poly, t, kept);
        }
    }
    if (!piece.apart.empty())
        kept = own_pieces(piece, std::move(kept));
    move_piece(piece, kept);
    return kept;
}

// `copy ... laid`: the map's own faces copied before its parts move and its stretches, into the draw entry and group of
// the packet they are taken from, so that the stretches lay them as the faces about where they are put (a hole shut
// with the wall's own tiles takes the wall's re-laid picture; a copy made after them keeps KH1's)
void copy_laid(Map &map, std::vector<int> &packet_group, std::string &report)
{
    const std::size_t before = map.background.size(); // (the map's own packets: what a `light` copy is lit from)
    std::size_t taken = 0, others = 0;
    std::vector<int> entry_of;
    for (const MapCopy &copy : map.copies) {
        if (!copy.piece.laid)
            continue;
        if (copy.file != map.file) {
            ++others;
            continue;
        }
        if (entry_of.empty()) {
            entry_of.assign(map.background.size(), -1);
            for (std::size_t e = 0; e < map.octree.entries.size(); ++e)
                for (int pk : map.octree.entries[e].packets)
                    if (pk >= 0 && static_cast<std::size_t>(pk) < entry_of.size())
                        entry_of[static_cast<std::size_t>(pk)] = static_cast<int>(e);
        }
        const std::size_t packets = map.background.size();
        for (std::size_t pk = 0; pk < packets; ++pk) {
            std::vector<Triangle> kept = take_piece(copy.piece, map.background[pk]);
            if (kept.empty())
                continue;
            taken += kept.size();
            if (copy.piece.light)
                light_laid(map, before, kept);
            Packet made = map.background[pk];
            made.triangles = std::move(kept);
            const int entry = pk < entry_of.size() ? entry_of[pk] : -1;
            if (entry >= 0)
                map.octree.entries[static_cast<std::size_t>(entry)].packets.push_back(
                    static_cast<int>(map.background.size()));
            if (packet_group.size() < map.background.size())
                packet_group.resize(map.background.size(), -1);
            packet_group.push_back(pk < packet_group.size() ? packet_group[pk] : -1);
            entry_of.push_back(entry);
            map.background.push_back(std::move(made));
        }
    }
    if (taken != 0)
        report += " " + std::to_string(taken) + " triangles copied before the stretches;";
    if (others != 0)
        report += " " + std::to_string(others) +
                  " `laid` copies of another map left out (a laid copy is of the map's "
                  "own faces);";
}

// `shut`: each rectangle covered by two faces in the packet of the face in its plane that holds one of its corners
// and is not inside it, their pictures, colours and facing that face's carried on (its laying is affine on the plane)
void shut_holes(Map &map, std::string &report)
{
    constexpr float kNear = 0.002F;
    std::size_t shut = 0;
    for (const MapShut &h : map.shuts) {
        const std::array<float, 3> lo{std::min(h.box[0], h.box[3]), std::min(h.box[1], h.box[4]),
                                      std::min(h.box[2], h.box[5])};
        const std::array<float, 3> hi{std::max(h.box[0], h.box[3]), std::max(h.box[1], h.box[4]),
                                      std::max(h.box[2], h.box[5])};
        int a = 0;
        for (int k = 1; k < 3; ++k)
            if (hi[k] - lo[k] < hi[a] - lo[a])
                a = k;
        const int u = a == 0 ? 2 : 0, v = a == 1 ? 2 : 1;
        const auto at = [](const Corner &c, int k) { return k == 0 ? c.x : k == 1 ? c.y : c.z; };
        // the largest face in the plane with a corner on one of the rectangle's and not inside it; failing that, one
        // holding a corner of it within (a rectangle past the hole's edge, its faces put behind with `offset`)
        const auto holds = [&](const Triangle &t) {
            const Corner &p0 = t.corners[0], &p1 = t.corners[1], &p2 = t.corners[2];
            const float e1u = at(p1, u) - at(p0, u), e1v = at(p1, v) - at(p0, v);
            const float e2u = at(p2, u) - at(p0, u), e2v = at(p2, v) - at(p0, v);
            const float d = e1u * e2v - e2u * e1v;
            if (std::fabs(d) < 1e-8F)
                return false;
            for (const float cu : {lo[u], hi[u]})
                for (const float cv : {lo[v], hi[v]}) {
                    const float qu = cu - at(p0, u), qv = cv - at(p0, v);
                    const float b1 = (qu * e2v - e2u * qv) / d, b2 = (e1u * qv - qu * e1v) / d;
                    if (b1 > -1e-4F && b2 > -1e-4F && b1 + b2 < 1 + 1e-4F)
                        return true;
                }
            return false;
        };
        Packet *from = nullptr;
        const Triangle *face = nullptr;
        float best = 0;
        for (int pass = 0; pass < 2 && face == nullptr; ++pass)
            for (Packet &p : map.background)
                for (const Triangle &t : p.triangles) {
                    bool flat = true, corner = false, inside = true;
                    for (const Corner &c : t.corners) {
                        flat = flat && at(c, a) >= lo[a] && at(c, a) <= hi[a];
                        const float cu = at(c, u), cv = at(c, v);
                        corner = corner || ((std::fabs(cu - lo[u]) < kNear || std::fabs(cu - hi[u]) < kNear) &&
                                            (std::fabs(cv - lo[v]) < kNear || std::fabs(cv - hi[v]) < kNear));
                        inside = inside && cu > lo[u] - kNear && cu < hi[u] + kNear && cv > lo[v] - kNear &&
                                 cv < hi[v] + kNear;
                    }
                    const Corner &p0 = t.corners[0], &p1 = t.corners[1], &p2 = t.corners[2];
                    const float area = std::fabs((at(p1, u) - at(p0, u)) * (at(p2, v) - at(p0, v)) -
                                                 (at(p2, u) - at(p0, u)) * (at(p1, v) - at(p0, v)));
                    if (pass == 1 && flat && !inside)
                        corner = holds(t);
                    if (flat && corner && !inside && area > best) {
                        best = area;
                        from = &p;
                        face = &t;
                    }
                }
        if (face == nullptr || best < 1e-8F) {
            char text[160];
            std::snprintf(text, sizeof(text),
                          " `shut %g %g %g %g %g %g`: no face in its plane holds a corner of it "
                          "(put its corners on the hole's);",
                          h.box[0], h.box[1], h.box[2], h.box[3], h.box[4], h.box[5]);
            report += text;
            continue;
        }
        // the face's laying: each value = c0 + cu * u + cv * v over its corners
        const Triangle src = *face;
        const Corner &q0 = src.corners[0], &q1 = src.corners[1], &q2 = src.corners[2];
        const float du1 = at(q1, u) - at(q0, u), dv1 = at(q1, v) - at(q0, v);
        const float du2 = at(q2, u) - at(q0, u), dv2 = at(q2, v) - at(q0, v);
        const float det = du1 * dv2 - du2 * dv1;
        const auto lay = [&](float Corner::*f, float pu, float pv) {
            const float f1 = q1.*f - q0.*f, f2 = q2.*f - q0.*f;
            const float cu = (f1 * dv2 - f2 * dv1) / det, cv = (du1 * f2 - du2 * f1) / det;
            return q0.*f + cu * (pu - at(q0, u)) + cv * (pv - at(q0, v));
        };
        const float plane = (at(q0, a) + at(q1, a) + at(q2, a)) / 3.0F + h.offset;
        const auto shared = [&](float pu, float pv) -> const Corner * {
            for (const Triangle &t : from->triangles)
                for (const Corner &k : t.corners)
                    if (at(k, a) >= lo[a] && at(k, a) <= hi[a] && std::fabs(at(k, u) - pu) < kNear &&
                        std::fabs(at(k, v) - pv) < kNear)
                        return &k;
            return nullptr;
        };
        // (a polygon's: the plane's faces in the box's depth, which of them hold a point, and the face holding most of
        // its corners)
        std::vector<const Triangle *> plane_faces;
        const auto barycentric = [&](const Triangle &t, float pu, float pv, float b[3]) {
            const Corner &p0 = t.corners[0], &p1 = t.corners[1], &p2 = t.corners[2];
            const float e1u = at(p1, u) - at(p0, u), e1v = at(p1, v) - at(p0, v);
            const float e2u = at(p2, u) - at(p0, u), e2v = at(p2, v) - at(p0, v);
            const float d = e1u * e2v - e2u * e1v;
            const float qu = pu - at(p0, u), qv = pv - at(p0, v);
            b[1] = std::fabs(d) < 1e-12F ? 0.0F : (qu * e2v - e2u * qv) / d;
            b[2] = std::fabs(d) < 1e-12F ? 0.0F : (e1u * qv - qu * e1v) / d;
            b[0] = 1.0F - b[1] - b[2];
        };
        const std::vector<std::array<float, 2>> rectangle{
            {lo[u], lo[v]}, {hi[u], lo[v]}, {hi[u], hi[v]}, {lo[u], hi[v]}};
        const auto holds_point = [&](const Triangle &t, float pu, float pv) {
            float b[3]{};
            barycentric(t, pu, pv, b);
            return b[0] > -1e-3F && b[1] > -1e-3F && b[2] > -1e-3F;
        };
        const Triangle *ref = nullptr;
        if (!h.poly.empty() || h.framed) {
            for (const Packet &pk : map.background) { // (its picture's faces in every packet: KH1 splits a wall's)
                if (pk.texture != from->texture)
                    continue;
                for (const Triangle &t : pk.triangles) {
                    bool flat = true;
                    for (const Corner &k : t.corners)
                        flat = flat && at(k, a) >= lo[a] && at(k, a) <= hi[a];
                    const Corner &p0 = t.corners[0], &p1 = t.corners[1], &p2 = t.corners[2];
                    const float area = (at(p1, u) - at(p0, u)) * (at(p2, v) - at(p0, v)) -
                                       (at(p2, u) - at(p0, u)) * (at(p1, v) - at(p0, v));
                    if (flat && std::fabs(area) > 1e-10F)
                        plane_faces.push_back(&t);
                }
            }
            int most = -1;
            float nearest = INFINITY;
            for (const Triangle *t : plane_faces) {
                int held = 0;
                float off = INFINITY;
                for (const auto &q : h.framed ? rectangle : h.poly) {
                    float b[3]{};
                    barycentric(*t, q[0], q[1], b);
                    held += holds_point(*t, q[0], q[1]) ? 1 : 0;
                    off = std::min(off, std::max({0.0F, -b[0], -b[1], -b[2]}));
                }
                if (held > most || (held == most && held == 0 && off < nearest))
                    most = held, nearest = off, ref = t;
            }
        }
        const auto corner = [&](float pu, float pv, const Triangle *by = nullptr) {
            Corner c = q0;
            float *xyz[3] = {&c.x, &c.y, &c.z};
            *xyz[a] = plane;
            *xyz[u] = pu;
            *xyz[v] = pv;
            for (float Corner::*f : {&Corner::s, &Corner::t, &Corner::r, &Corner::g, &Corner::b, &Corner::a})
                c.*f = lay(f, pu, pv);
            if (by != nullptr) { // (a polygon's triangle: laid as the face its outline edge borders, carried on)
                float w[3]{};
                barycentric(*by, pu, pv, w);
                for (float Corner::*f : {&Corner::s, &Corner::t, &Corner::r, &Corner::g, &Corner::b, &Corner::a})
                    c.*f = w[0] * by->corners[0].*f + w[1] * by->corners[1].*f + w[2] * by->corners[2].*f;
            }
            // a corner the faces round it share keeps theirs (KH1's laying is not one plane across its faces)
            if (const Corner *k = by != nullptr ? nullptr : shared(pu, pv))
                c.s = k->s, c.t = k->t, c.r = k->r, c.g = k->g, c.b = k->b, c.a = k->a;
            c.ox = c.x, c.oy = c.y, c.oz = c.z, c.os = c.s, c.ot = c.t;
            c.grow = {};
            return c;
        };
        // facing as the face's: the sign of its normal along the plane's axis (u, v, a are a right-handed turn or not)
        const bool turn = det > 0;
        // (the rectangle's corners, or the polygon's, counter-clockwise on the plane's u and v; fanned)
        std::vector<std::array<float, 2>> outline = h.poly;
        if (outline.empty())
            outline = rectangle;
        float twice = 0.0F;
        for (std::size_t k = 0; k < outline.size(); ++k) {
            const auto &p = outline[k], &q = outline[(k + 1) % outline.size()];
            twice += p[0] * q[1] - q[0] * p[1];
        }
        if (twice < 0.0F)
            std::reverse(outline.begin(), outline.end());
        // the plane's face holding most of an outline edge's points, the polygon's `ref` when none does
        const auto beside = [&](const std::array<float, 2> &p, const std::array<float, 2> &q) {
            const Triangle *by = ref;
            int most = 0;
            for (const Triangle *f : plane_faces) {
                int held = 0;
                for (const float x : {0.0F, 0.25F, 0.5F, 0.75F, 1.0F})
                    held += holds_point(*f, p[0] + (q[0] - p[0]) * x, p[1] + (q[1] - p[1]) * x) ? 1 : 0;
                if (held > most)
                    most = held, by = f;
            }
            return by;
        };
        std::vector<Triangle> made;
        if (h.framed) {
            // `frame`: a strip from each side to the rectangle left open, its picture the face's beside that side
            // carried on, its light between the rectangle's corners' (an inner corner the same from both its strips)
            const std::array<std::array<float, 2>, 4> inner{{{h.inner[0], h.inner[1]},
                                                             {h.inner[2], h.inner[1]},
                                                             {h.inner[2], h.inner[3]},
                                                             {h.inner[0], h.inner[3]}}};
            std::array<Corner, 4> rim;
            for (std::size_t k = 0; k < 4; ++k)
                rim[k] = corner(rectangle[k][0], rectangle[k][1], beside(rectangle[k], rectangle[(k + 1) % 4]));
            const auto strip = [&](const std::array<float, 2> &p, const Triangle *by) {
                Corner c = corner(p[0], p[1], by);
                const float x = (p[0] - lo[u]) / (hi[u] - lo[u]), y = (p[1] - lo[v]) / (hi[v] - lo[v]);
                for (float Corner::*f : {&Corner::r, &Corner::g, &Corner::b, &Corner::a})
                    c.*f = (rim[0].*f * (1 - x) + rim[1].*f * x) * (1 - y) + (rim[3].*f * (1 - x) + rim[2].*f * x) * y;
                return c;
            };
            for (std::size_t k = 0; k < 4; ++k) {
                const std::size_t n = (k + 1) % 4;
                const Triangle *by = beside(rectangle[k], rectangle[n]);
                const Corner p = strip(rectangle[k], by), q = strip(rectangle[n], by);
                const Corner q1i = strip(inner[n], by), p1i = strip(inner[k], by);
                Triangle t = src;
                t.corners = {p, turn ? q : q1i, turn ? q1i : q};
                made.push_back(t);
                t.corners = {p, turn ? q1i : p1i, turn ? p1i : q1i};
                made.push_back(t);
            }
        } else if (h.poly.empty()) {
            std::vector<Corner> r;
            for (const auto &p : outline)
                r.push_back(corner(p[0], p[1]));
            for (std::size_t k = 1; k + 1 < r.size(); ++k) {
                Triangle t = src;
                t.corners = {r[0], r[turn ? k : k + 1], r[turn ? k + 1 : k]};
                made.push_back(t);
            }
        } else {
            // a polygon fanned from its middle, so that each triangle has one edge of its outline: laid wholly as the
            // plane's face holding that edge lays it (KH1 lays each face its own way, its repeats wrapping at their
            // edges), the face holding most of the edge's points when none holds it all, the polygon's `ref` last
            std::array<float, 2> mid{};
            for (const auto &p : outline)
                mid[0] += p[0] / static_cast<float>(outline.size()),
                    mid[1] += p[1] / static_cast<float>(outline.size());
            for (std::size_t k = 0; k < outline.size(); ++k) {
                const auto &p = outline[k], &q = outline[(k + 1) % outline.size()];
                const Triangle *by = beside(p, q);
                Triangle t = src;
                const Corner m = corner(mid[0], mid[1], by), c0 = corner(p[0], p[1], by), c1 = corner(q[0], q[1], by);
                t.corners = {m, turn ? c0 : c1, turn ? c1 : c0};
                made.push_back(t);
            }
        }
        from->triangles.insert(from->triangles.end(), made.begin(), made.end());
        ++shut;
    }
    if (shut != 0)
        report += " " + std::to_string(shut) + " holes shut;";
}

// `back_laid`: each corner of a back face in the box takes the picture (s, t) of the front face over it seen along the
// slab's axis, by that face's affine laying on the plane (the nearest front face's when none covers it)
void lay_backs(Map &map, std::string &report)
{
    std::size_t laid = 0;
    for (const MapBack &b : map.backs) {
        const int a = b.axis, u = a == 0 ? 2 : 0, v = a == 1 ? 2 : 1;
        const auto at = [](const Corner &c, int k) { return k == 0 ? c.x : k == 1 ? c.y : c.z; };
        const auto inside = [&](const Triangle &t) {
            for (const Corner &c : t.corners)
                for (int k = 0; k < 3; ++k) {
                    const auto ku = static_cast<std::size_t>(k);
                    if (at(c, k) < std::min(b.box[ku], b.box[ku + 3]) - 1e-4F ||
                        at(c, k) > std::max(b.box[ku], b.box[ku + 3]) + 1e-4F)
                        return false;
                }
            return true;
        };
        const auto facing = [&](const Triangle &t) { // (+1 or -1 along the axis, 0 across it)
            const Corner &p0 = t.corners[0], &p1 = t.corners[1], &p2 = t.corners[2];
            const std::array<float, 3> e1{p1.x - p0.x, p1.y - p0.y, p1.z - p0.z},
                e2{p2.x - p0.x, p2.y - p0.y, p2.z - p0.z};
            const std::array<float, 3> n{e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                                         e1[0] * e2[1] - e1[1] * e2[0]};
            const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            const float along = l > 1e-12F ? n[static_cast<std::size_t>(a)] / l : 0.0F;
            return along > 0.9F ? 1 : along < -0.9F ? -1 : 0;
        };
        std::vector<const Triangle *> fronts;
        for (const Packet &p : map.background)
            for (const Triangle &t : p.triangles)
                if (inside(t) && static_cast<float>(facing(t)) == b.sign)
                    fronts.push_back(&t);
        if (fronts.empty())
            continue;
        // a front face's barycentric place of (pu, pv) on the plane, and how far outside it that is (0 inside)
        const auto place = [&](const Triangle &t, float pu, float pv, float w[3]) {
            const Corner &q0 = t.corners[0], &q1 = t.corners[1], &q2 = t.corners[2];
            const float du1 = at(q1, u) - at(q0, u), dv1 = at(q1, v) - at(q0, v);
            const float du2 = at(q2, u) - at(q0, u), dv2 = at(q2, v) - at(q0, v);
            const float det = du1 * dv2 - du2 * dv1;
            if (std::fabs(det) < 1e-12F)
                return INFINITY;
            const float qu = pu - at(q0, u), qv = pv - at(q0, v);
            w[1] = (qu * dv2 - du2 * qv) / det, w[2] = (du1 * qv - qu * dv1) / det, w[0] = 1.0F - w[1] - w[2];
            return std::max({0.0F, -w[0], -w[1], -w[2]});
        };
        std::vector<Corner *> backs;
        for (Packet &p : map.background)
            for (Triangle &t : p.triangles)
                if (inside(t) && static_cast<float>(facing(t)) == -b.sign)
                    for (Corner &c : t.corners)
                        backs.push_back(&c);
        for (Corner *c : backs) {
            const Triangle *best = nullptr;
            float off = INFINITY, w[3]{}, bw[3]{};
            for (const Triangle *t : fronts)
                if (const float o = place(*t, at(*c, u), at(*c, v), w); o < off) {
                    off = o, best = t;
                    std::copy(w, w + 3, bw);
                }
            if (best == nullptr)
                continue;
            c->s = bw[0] * best->corners[0].s + bw[1] * best->corners[1].s + bw[2] * best->corners[2].s;
            c->t = bw[0] * best->corners[0].t + bw[1] * best->corners[1].t + bw[2] * best->corners[2].t;
            c->os = c->s, c->ot = c->t;
            ++laid;
        }
    }
    if (laid != 0)
        report += " " + std::to_string(laid) + " back corners laid as their fronts;";
}

namespace {

// The distance from `p` to a triangle (the model's units of the room)
float triangle_distance(const Triangle &t, const std::array<float, 3> &p)
{
    using V = std::array<float, 3>;
    const auto corner = [&](std::size_t i) { return V{t.corners[i].x, t.corners[i].y, t.corners[i].z}; };
    const auto sub = [](const V &a, const V &b) { return V{a[0] - b[0], a[1] - b[1], a[2] - b[2]}; };
    const auto dot = [](const V &a, const V &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    const V a = corner(0), e = sub(corner(1), a), f = sub(corner(2), a), q = sub(p, a);
    const float ee = dot(e, e), ef = dot(e, f), ff = dot(f, f), qe = dot(q, e), qf = dot(q, f), d = ee * ff - ef * ef;
    const float u = d > 1e-12F ? (ff * qe - ef * qf) / d : -1.0F, v = d > 1e-12F ? (ee * qf - ef * qe) / d : -1.0F;
    if (u >= 0.0F && v >= 0.0F && u + v <= 1.0F) {
        const V at{q[0] - u * e[0] - v * f[0], q[1] - u * e[1] - v * f[1], q[2] - u * e[2] - v * f[2]};
        return std::sqrt(dot(at, at));
    }
    float best = 1e30F;
    for (std::size_t i = 0; i < 3; ++i) { // (its edges)
        const V from = corner(i), along = sub(corner((i + 1) % 3), from), to = sub(p, from);
        const float k = std::clamp(dot(to, along) / std::max(dot(along, along), 1e-12F), 0.0F, 1.0F);
        const V at{to[0] - k * along[0], to[1] - k * along[1], to[2] - k * along[2]};
        best = std::min(best, std::sqrt(dot(at, at)));
    }
    return best;
}

// A KH1 room's effects that burn on a piece `move_pieces` moves (it the nearest of the map's, within a unit): moved
// with it, so a lamp's flame stays in its lamp
std::size_t effects_on_named(Map &map, const std::vector<Triangle *> &all, const std::vector<std::size_t> &piece_of,
                             const std::vector<int> &line)
{
    constexpr float kOnIt = 1.0F, kSame = 0.1F; // (as near the ground as its lamp: the lamp's)
    if (std::all_of(line.begin(), line.end(), [](int n) { return n < 0; }))
        return 0;
    std::size_t taken = 0;
    for (Kh1EffectStart &s : map.kh1_effects) {
        const std::array<float, 3> p{s.place[0] * kDaysPerKh2, -s.place[1] * kDaysPerKh2, -s.place[2] * kDaysPerKh2};
        float best = kOnIt;
        for (std::size_t i = 0; i < all.size(); ++i)
            if (const float d = triangle_distance(*all[i], p) + (line[piece_of[i]] < 0 ? kSame : 0.0F); d < best) {
                best = d;
                s.mover = line[piece_of[i]];
            }
        taken += s.mover >= 0 ? 1U : 0U;
    }
    return taken;
}

// `move_pieces`: each piece of joined triangles with a corner at a line's place, moved as a part is and held;
// `hide_pieces`: taken out
void move_named(Map &map, std::string &report)
{
    if (map.named.empty())
        return;
    std::vector<Triangle *> all;
    for (Packet &p : map.background)
        for (Triangle &t : p.triangles)
            if (!t.held)
                all.push_back(&t);
    const std::vector<std::size_t> piece_of = joined(all);
    const NamedCorners corners(map.named);
    std::vector<int> line(all.size(), -1);
    for (std::size_t i = 0; i < all.size(); ++i)
        for (const Corner &c : all[i]->corners)
            if (const int n = line[piece_of[i]] < 0 ? corners.line({c.x, c.y, c.z}) : -1; n >= 0)
                line[piece_of[i]] = n;
    const auto gone = [&](int n) { return n >= 0 && map.named[static_cast<std::size_t>(n)].piece.gone; };
    std::vector<int> moving = line;
    std::replace_if(moving.begin(), moving.end(), gone, -1);
    const std::size_t effects = effects_on_named(map, all, piece_of, moving);
    std::vector<std::size_t> moved(map.named.size(), 0);
    std::unordered_map<const Triangle *, std::size_t> hidden; // (and its line)
    for (std::size_t i = 0; i < all.size(); ++i) {
        const int n = line[piece_of[i]];
        if (n < 0)
            continue;
        ++moved[static_cast<std::size_t>(n)];
        if (gone(n)) {
            hidden.emplace(all[i], static_cast<std::size_t>(n));
            continue;
        }
        std::vector<Triangle> one{*all[i]};
        move_piece(map.named[static_cast<std::size_t>(n)].piece, one);
        *all[i] = one[0];
        all[i]->held = true;
        if (map.named[static_cast<std::size_t>(n)].seat > 0.0F)
            all[i]->seat = static_cast<std::int16_t>(n);
    }
    for (Packet &p : map.background) {
        std::vector<Triangle> kept;
        for (const Triangle &t : p.triangles)
            if (const auto at = hidden.find(&t);
                at == hidden.end() || !takes(map.named[at->second].piece.textures, p.texture))
                kept.push_back(t);
        p.triangles = std::move(kept);
    }
    std::size_t sum = 0;
    for (std::size_t n = 0; n < moved.size(); ++n) {
        sum += moved[n];
        if (moved[n] == 0)
            report += " `move_pieces` or `hide_pieces` line " + std::to_string(n + 1) +
                      ": none of the map's has a corner there;";
    }
    report += " " + std::to_string(sum) + " triangles of named pieces moved";
    report += effects > 0 ? ", " + std::to_string(effects) + " effects with them;" : ";";
}

} // namespace

// `move_part`: each of the background's triangles wholly in a part's box (`joined`: each piece of joined ones) moved
// with it (the first that holds it) and left where it is by the stretches
void move_parts(Map &map, std::string &report)
{
    for (std::size_t k = 0; k < map.parts.size(); ++k) {
        const MapPiece &part = map.parts[k];
        std::vector<Triangle *> wanted;
        for (Packet &p : map.background)
            if (part.takes(p.texture))
                for (Triangle &t : p.triangles)
                    if (!t.held && (part.joined || wholly_in(part, t)))
                        wanted.push_back(&t);
        if (part.joined) {
            const std::vector<std::size_t> piece_of = joined(wanted);
            std::vector<char> out(wanted.size(), 0); // the pieces that reach out of the box, or are another's (`apart`)
            for (const auto &[first, shape] : shapes_of(wanted, piece_of))
                out[first] = part.own(shape) ? 0 : 1;
            for (std::size_t i = 0; i < wanted.size(); ++i)
                if (!wholly_in(part, *wanted[i]))
                    out[piece_of[i]] = 1;
            std::vector<Triangle *> whole;
            for (std::size_t i = 0; i < wanted.size(); ++i)
                if (out[piece_of[i]] == 0)
                    whole.push_back(wanted[i]);
            wanted = std::move(whole);
        }
        const std::size_t moved = wanted.size();
        if (part.gone) {
            const std::unordered_set<const Triangle *> out(wanted.begin(), wanted.end());
            for (Packet &p : map.background) {
                std::vector<Triangle> kept;
                for (const Triangle &t : p.triangles)
                    if (out.count(&t) == 0)
                        kept.push_back(t);
                p.triangles = std::move(kept);
            }
            report += " part " + std::to_string(k + 1) + " taken out (" + std::to_string(moved) + " triangles);";
            continue;
        }
        for (Triangle *t : wanted) {
            std::vector<Triangle> one{*t};
            move_piece(part, one);
            *t = one[0];
            t->held = true;
        }
        report += " part " + std::to_string(k + 1) + " moved (" + std::to_string(moved) + " triangles);";
    }
    move_named(map, report);
}

namespace {

// A hole's sides fade to this much of the wall's colours at their end (Days's own hidden passage's: its jambs' vertex
// colours go from 0.68 to 0.42, Beast's Castle's room 0, bb_06_16)
constexpr float kHoleEnd = 0.62F;

} // namespace

// `hole`: the background's walls cut open, their sides of the wall's own picture, carried on round the corner
void cut_holes(Map &map, std::string &report)
{
    const auto at = [](Corner &c, int axis) -> float & { return on_axis(c, axis); };
    for (const MapHole &hole : map.holes) {
        std::size_t cut_n = 0, sides = 0;
        const int across = hole.axis == 0 ? 2 : 0;
        for (Packet &p : map.background) {
            std::vector<Triangle> out;
            out.reserve(p.triangles.size());
            for (const Triangle &t : p.triangles) {
                HoleCut<Corner> made;
                if (!cut_hole(hole, t.corners, at, between, made)) {
                    out.push_back(t);
                    continue;
                }
                ++cut_n;
                for (const auto &poly : made.left)
                    fan(poly, t, out);
                if (p.alpha || hole.bare)
                    continue; // (a shadow's: no sides of its own)
                // how the picture's places go across the wall and up it
                Corner a = t.corners[0], b = t.corners[1], c = t.corners[2];
                const float u1 = at(b, across) - at(a, across), u2 = at(c, across) - at(a, across);
                const float v1 = b.y - a.y, v2 = c.y - a.y, det = u1 * v2 - u2 * v1;
                const auto grad = [&](float f0, float f1, float f2, bool up) {
                    return up ? (u1 * (f2 - f0) - u2 * (f1 - f0)) / det : (v2 * (f1 - f0) - v1 * (f2 - f0)) / det;
                };
                for (const auto &side : made.sides) {
                    const bool up = side.axis == 1;
                    const float ds = grad(a.s, b.s, c.s, up), dt = grad(a.t, b.t, c.t, up);
                    const auto behind = [&](Corner q) {
                        const float depth = std::fabs(on_axis(q, hole.axis) - made.behind) * (side.low ? -1.0F : 1.0F);
                        on_axis(q, hole.axis) = made.behind;
                        q.s += ds * depth, q.t += dt * depth;
                        q.r *= kHoleEnd, q.g *= kHoleEnd, q.b *= kHoleEnd;
                        return q;
                    };
                    fan({side.a, side.b, behind(side.b), behind(side.a)}, t, out);
                    ++sides;
                }
            }
            p.triangles = std::move(out);
        }
        report += " hole: " + std::to_string(cut_n) + " triangles cut, " + std::to_string(sides) + " sides made;";
    }
}

} // namespace khdays::kh2_map
