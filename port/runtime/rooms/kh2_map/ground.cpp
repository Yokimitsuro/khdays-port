// A map's ground laid on the room's, its paving, its plan's mesh and the faces the settings add.
#include "geometry.h"
#include "loading.h"
#include "map.h"
#include "../kh2_map_relay.h"
#include "../kh2_map_seat.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace khdays::kh2_map {

// The ways (1 s, 2 t) a packet's picture is carried on across a stretch: those named for its texture (`stretch_tile`),
// else those it is repeated on past one picture
int carried_on(const Map &map, const Packet &p)
{
    float lo[2] = {INFINITY, INFINITY}, hi[2] = {-INFINITY, -INFINITY};
    for (const Triangle &t : p.triangles)
        for (const Corner &c : t.corners) {
            lo[0] = std::fmin(lo[0], c.s), hi[0] = std::fmax(hi[0], c.s);
            lo[1] = std::fmin(lo[1], c.t), hi[1] = std::fmax(hi[1], c.t);
        }
    constexpr float kSlack = kTexels / 256.0F;
    int ways = (p.repeat_s && (lo[0] < -kSlack || hi[0] > kTexels + kSlack) ? 1 : 0) |
               (p.repeat_t && (lo[1] < -kSlack || hi[1] > kTexels + kSlack) ? 2 : 0);
    for (const auto &[texture, listed] : map.stretch_tiles)
        if (texture == p.texture)
            ways = listed == 0 ? 0 : ways | listed;
    return ways;
}

// The ways a packet's texture is named for (`stretch_tile`): its picture then repeated on them
int listed_ways(const Map &map, const Packet &p)
{
    int listed = 0;
    for (const auto &[texture, ways] : map.stretch_tiles)
        listed |= texture == p.texture ? ways : 0;
    return listed;
}

namespace {

// The triangle of an `add_point_faces` line at its points' `i`th
Triangle point_face(const Map &map, const PointFaces &faces, std::size_t i)
{
    Triangle t;
    t.held = !faces.paved;
    for (std::size_t k = 0; k < 3; ++k) {
        const auto &from = map.added_points[faces.points[i + k]];
        Corner &c = t.corners[k];
        c.x = from[0], c.y = from[1], c.z = from[2], c.s = from[3] * kTexels, c.t = from[4] * kTexels;
        c.r = from[5], c.g = from[6], c.b = from[7];
    }
    return t;
}

// Whether a KH1 room's triangle the settings add lies level enough to take shadows (KH1's take them on the collision's
// faces up, kh1_receivers; a floor laid in both windings faces down once)
bool kh1_level(const Triangle &t)
{
    const Corner &o = t.corners[0], &a = t.corners[1], &b = t.corners[2];
    const float u[3] = {a.x - o.x, a.y - o.y, a.z - o.z}, v[3] = {b.x - o.x, b.y - o.y, b.z - o.z};
    const float n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
    const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    return length > 1e-9F && std::fabs(n[1]) / length > 0.7F;
}

// An entry of no group (drawn whatever the map's groups are) for the packet `index`
kh2::DrawOctreeEntry faces_entry(const Packet &packet, int index)
{
    kh2::DrawOctreeEntry entry;
    entry.group = -1;
    entry.packets.push_back(index);
    entry.box = {INFINITY, INFINITY, INFINITY, -INFINITY, -INFINITY, -INFINITY};
    for (const Triangle &t : packet.triangles)
        for (const Corner &c : t.corners) {
            const float w[3] = {c.x / kDaysPerKh2, -c.y / kDaysPerKh2, -c.z / kDaysPerKh2}; // (KH2's world axes)
            for (int k = 0; k < 3; ++k) {
                entry.box[k] = std::min(entry.box[k], w[k]);
                entry.box[k + 3] = std::max(entry.box[k + 3], w[k]);
            }
        }
    return entry;
}

} // namespace

// `add_face`: triangles of the map's own pictures it lacks, each texture's in a packet of their own drawn as the map's
// largest opaque one of it is (its octree entry's group and, if none of its is opaque, none), the picture repeated
void add_faces(Map &map, std::string &report)
{
    std::map<std::pair<int, std::string>, std::vector<Triangle>> made;
    for (const auto &[texture, corners] : map.added)
        for (std::size_t i = 0; i + 2 < corners.size(); i += 3) {
            Triangle &t = made[{texture, ""}].emplace_back();
            t.held = true;
            for (std::size_t k = 0; k < 3; ++k) {
                const auto &from = corners[i + k];
                Corner &c = t.corners[k];
                c.x = from[0], c.y = from[1], c.z = from[2], c.s = from[3] * kTexels, c.t = from[4] * kTexels;
                c.r = from[5], c.g = from[6], c.b = from[7];
            }
        }
    for (const PointFaces &faces : map.added_faces)
        for (std::size_t i = 0; !faces.paved && i + 2 < faces.points.size(); i += 3)
            made[{faces.texture, faces.during}].push_back(point_face(map, faces, i));
    const bool kh1 = map.kh1 || map.file.ends_with(".bin"); // (a prop's map is not loaded as one)
    for (auto &[key, triangles] : made) {
        const int texture = key.first;
        int like = -1;
        for (std::size_t i = 0; i < map.background.size(); ++i) {
            const Packet &p = map.background[i];
            if (p.texture == texture && !p.alpha &&
                (like < 0 || p.triangles.size() > map.background[static_cast<std::size_t>(like)].triangles.size()))
                like = static_cast<int>(i);
        }
        if (like < 0) {
            report += " `add_face " + std::to_string(texture) + "`: the map draws nothing solid in that texture;";
            continue;
        }
        report += " " + std::to_string(triangles.size()) + " faces added in texture " + std::to_string(texture) + ";";
        // on a KH1 room the level ones take shadows, the rest none, as KH1's floors and walls (on_kh1_receiver):
        // like's mark was worked out from KH1's collision where its own triangles lie
        std::vector<Triangle> parts[2];
        for (Triangle &t : triangles)
            parts[kh1 && !kh1_level(t) ? 1 : 0].push_back(std::move(t));
        for (int k = 0; k < 2; ++k) {
            if (parts[k].empty())
                continue;
            Packet p = map.background[static_cast<std::size_t>(like)];
            p.triangles = std::move(parts[k]);
            p.repeat_s = p.repeat_t = true;
            p.during = key.second;
            if (kh1)
                p.no_shadow = k == 1;
            const int at = static_cast<int>(map.background.size());
            const auto entry =
                std::find_if(map.octree.entries.begin(), map.octree.entries.end(), [&](const kh2::DrawOctreeEntry &e) {
                    return std::find(e.packets.begin(), e.packets.end(), like) != e.packets.end();
                });
            if (entry != map.octree.entries.end() && entry->group >= 0 && ((map.groups >> entry->group) & 1U) == 0)
                map.octree.entries.push_back(faces_entry(p, at)); // (its group is left out: these are the room's own)
            else if (entry != map.octree.entries.end())
                entry->packets.push_back(at);
            map.background.push_back(std::move(p));
        }
    }
}

namespace {

using Point3 = khdays::assets::days::GroundLay::Point;

// How much of its picture an upright triangle shows a unit up it and a unit along it (s, t each); none of a level one
struct PictureWays final {
    std::array<double, 2> up{}, along{};
};

PictureWays picture_ways(const Triangle &t)
{
    const Corner &o = t.corners[0], &a = t.corners[1], &b = t.corners[2];
    const double u[3] = {a.x - o.x, a.y - o.y, a.z - o.z}, v[3] = {b.x - o.x, b.y - o.y, b.z - o.z};
    const double n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
    const double twice = std::hypot(n[0], n[1], n[2]), flat = twice > 1e-5 ? n[1] / twice : 1.0;
    if (std::fabs(flat) > 0.5)
        return {};
    const auto dot = [](const double *p, const double *q) { return p[0] * q[0] + p[1] * q[1] + p[2] * q[2]; };
    const double uu = dot(u, u), uv = dot(u, v), vv = dot(v, v), det = uu * vv - uv * uv;
    const auto grow = [&](const double *way, double length) { // (the way on its plane as shares of its two sides)
        const double su = (dot(way, u) * vv - dot(way, v) * uv) / det, sv = (dot(way, v) * uu - dot(way, u) * uv) / det;
        return std::array<double, 2>{(su * (a.s - o.s) + sv * (b.s - o.s)) / length,
                                     (su * (a.t - o.t) + sv * (b.t - o.t)) / length};
    };
    const double rise = 1.0 - flat * flat, level = std::hypot(n[0], n[2]) / twice;
    const double up[3] = {-flat * n[0] / twice, rise, -flat * n[2] / twice};
    const double along[3] = {n[2] / twice, 0.0, -n[0] / twice};
    return {grow(up, rise), grow(along, level)};
}

// An upright triangle whose picture hardly changes up it (a side KH1 has next to flat): its picture's other way, at
// the size it has along it, put up it
void fill_up(Triangle &t)
{
    const PictureWays ways = picture_ways(t);
    if (std::hypot(ways.up[0], ways.up[1]) > 0.25 * std::hypot(ways.along[0], ways.along[1]))
        return;
    for (Corner &c : t.corners) {
        c.s += static_cast<float>(-ways.along[1] * c.y);
        c.t += static_cast<float>(ways.along[0] * c.y);
    }
}

// `lay_ground ... flat`: what is no ground but meets it where it lay (`ground`, before it was laid: a rim's side, a
// wall's foot) goes with it there: those corners put as the ground's, a side of both cut where the ground's is cut
std::size_t follow_ground(Map &map, const std::vector<std::array<Point3, 3>> &ground)
{
    const khdays::assets::days::GroundLay &lay = map.lay;
    const GroundMet met(ground);
    const auto on_ground = [&met](const Point3 &p) { return met.holds(p); };
    std::size_t moved = 0;
    for (Packet &p : map.background) {
        const bool named = std::find(lay.textures.begin(), lay.textures.end(), p.texture) != lay.textures.end();
        std::vector<Triangle> out;
        out.reserve(p.triangles.size());
        for (const Triangle &t : p.triangles) {
            std::array<Point3, 3> at{};
            for (std::size_t c = 0; c < 3; ++c)
                at[c] = {t.corners[c].x, t.corners[c].y, t.corners[c].z};
            std::array<bool, 3> on{};
            if (!t.held && !(named && lay.takes(at)))
                for (std::size_t c = 0; c < 3; ++c)
                    on[c] = on_ground(at[c]);
            if (!on[0] && !on[1] && !on[2]) {
                out.push_back(t);
                continue;
            }
            ++moved;
            std::vector<Corner> ring;
            const bool tiled = p.repeat_s && p.repeat_t;
            const auto grows = tiled ? picture_ways(t).up : std::array<double, 2>{};
            const auto put = [&](Corner c) {
                const auto to = lay.put({c.x, c.y, c.z});
                c.s += static_cast<float>(grows[0] * (to[1] - c.y)),
                    c.t += static_cast<float>(grows[1] * (to[1] - c.y));
                c.x = static_cast<float>(to[0]), c.y = static_cast<float>(to[1]), c.z = static_cast<float>(to[2]);
                ring.push_back(c);
            };
            for (std::size_t c = 0; c < 3; ++c) {
                const std::size_t d = (c + 1) % 3;
                if (on[c])
                    put(t.corners[c]);
                else
                    ring.push_back(t.corners[c]);
                if (!on[c] || !on[d])
                    continue;
                for (const double s : lay.crossings(at[c], at[d]))
                    if (Corner cut = between(t.corners[c], t.corners[d], static_cast<float>(s));
                        on_ground({cut.x, cut.y, cut.z})) {
                        cut.x = std::round(cut.x * 1024.0F) / 1024.0F; // (GroundLay::corner's grid)
                        cut.z = std::round(cut.z * 1024.0F) / 1024.0F;
                        put(cut);
                    }
            }
            if (ring.size() == 3) {
                std::copy(ring.begin(), ring.end(), out.emplace_back(t).corners.begin());
                if (tiled)
                    fill_up(out.back());
                continue;
            }
            const Corner middle = between(between(t.corners[0], t.corners[1], 0.5F), t.corners[2], 1.0F / 3.0F);
            for (std::size_t i = 0; i < ring.size(); ++i) {
                out.emplace_back(t).corners = {middle, ring[i], ring[(i + 1) % ring.size()]};
                if (tiled)
                    fill_up(out.back());
            }
        }
        p.triangles = std::move(out);
    }
    return moved;
}

} // namespace

// `lay_ground`: the map's ground (its pictures named) cut along the faces and put on them, its picture as it was; its
// steep triangles too, however steep (left out, their corners stayed where the ground beside them had been: holes). A
// picture blended over another lies a hair over it: al00_07 has two such quads split across each other, which fought
void lay_ground(Map &map, std::string &report)
{
    const khdays::assets::days::GroundLay &lay = map.lay;
    if (lay.faces.empty())
        return;
    std::size_t laid = 0, made = 0;
    std::vector<std::array<Point3, 3>> ground; // (as it lay: what meets it follows it)
    for (Packet &p : map.background) {
        if (std::find(lay.textures.begin(), lay.textures.end(), p.texture) == lay.textures.end())
            continue;
        const double up = p.alpha ? map.mesh_over.value_or(kBlendOver) : 0.0;
        std::vector<Triangle> out;
        out.reserve(p.triangles.size());
        for (const Triangle &t : p.triangles) {
            std::array<std::array<double, 3>, 3> at{};
            for (std::size_t c = 0; c < 3; ++c)
                at[c] = {t.corners[c].x, t.corners[c].y, t.corners[c].z};
            const auto pieces = t.held || !lay.takes(at) ? decltype(lay.cut(at)){} : lay.cut(at);
            if (pieces.empty()) {
                out.push_back(t);
                continue;
            }
            if (lay.flat)
                ground.push_back(at);
            ++laid;
            made += pieces.size();
            for (const auto &shares : pieces) {
                Triangle &piece = out.emplace_back(t);
                for (std::size_t k = 0; k < 3; ++k) {
                    const auto &share = shares[k];
                    const double two = share[0] + share[1];
                    Corner &c = piece.corners[k];
                    c = two > 0.0 ? between(between(t.corners[0], t.corners[1], static_cast<float>(share[1] / two)),
                                            t.corners[2], static_cast<float>(share[2]))
                                  : t.corners[2];
                    const auto to = lay.corner(at, share);
                    c.x = static_cast<float>(to[0]), c.y = static_cast<float>(to[1] + up),
                    c.z = static_cast<float>(to[2]);
                }
            }
        }
        p.triangles = std::move(out);
    }
    if (lay.flat)
        report += " " + std::to_string(follow_ground(map, ground)) + " triangles following it;";
    report += " " + std::to_string(laid) + " ground triangles laid on the room's (" + std::to_string(made) + ");";
}

// `move_pieces ... seat`: those pieces' feet carried down to the ground of `lay_ground`'s pictures as it now is
// (kh2_map_seat.h), their picture going on down them at its own size
void seat_named(Map &map, std::string &report)
{
    std::map<int, std::vector<Triangle *>> seated; // (by their line)
    std::vector<std::array<Point3, 3>> ground;
    for (Packet &p : map.background) {
        const bool lies =
            std::find(map.lay.textures.begin(), map.lay.textures.end(), p.texture) != map.lay.textures.end();
        for (Triangle &t : p.triangles) {
            if (t.seat >= 0)
                seated[t.seat].push_back(&t);
            else if (lies && !t.held)
                ground.push_back({{{t.corners[0].x, t.corners[0].y, t.corners[0].z},
                                   {t.corners[1].x, t.corners[1].y, t.corners[1].z},
                                   {t.corners[2].x, t.corners[2].y, t.corners[2].z}}});
        }
    }
    if (seated.empty())
        return;
    // (the ground by tiles a unit wide, those under the seated pieces alone: a walk through all of it for every place
    // took room 1 of Halloween Town three seconds)
    double low[2] = {INFINITY, INFINITY}, high[2] = {-INFINITY, -INFINITY};
    for (const auto &[n, all] : seated)
        for (const Triangle *t : all)
            for (const Corner &c : t->corners) {
                low[0] = std::min(low[0], static_cast<double>(c.x)),
                high[0] = std::max(high[0], static_cast<double>(c.x));
                low[1] = std::min(low[1], static_cast<double>(c.z)),
                high[1] = std::max(high[1], static_cast<double>(c.z));
            }
    const auto tile = [](double v) { return static_cast<int>(std::floor(v)); };
    std::map<std::pair<int, int>, std::vector<std::size_t>> tiles;
    for (std::size_t i = 0; i < ground.size(); ++i) {
        const auto &g = ground[i];
        const auto [x0, x1] = std::minmax({g[0][0], g[1][0], g[2][0]});
        const auto [z0, z1] = std::minmax({g[0][2], g[1][2], g[2][2]});
        for (int x = tile(std::max<double>(x0, low[0]) - 0.01); x <= tile(std::min<double>(x1, high[0]) + 0.01); ++x)
            for (int z = tile(std::max<double>(z0, low[1]) - 0.01); z <= tile(std::min<double>(z1, high[1]) + 0.01);
                 ++z)
                tiles[{x, z}].push_back(i);
    }
    const auto height = [&](double x, double z, double y, double reach) {
        double best = NAN;
        const auto here = tiles.find({tile(x), tile(z)});
        if (here == tiles.end())
            return best;
        for (const std::size_t i : here->second) {
            const auto &g = ground[i];
            const double ux = g[1][0] - g[0][0], uz = g[1][2] - g[0][2], vx = g[2][0] - g[0][0], vz = g[2][2] - g[0][2],
                         all = ux * vz - uz * vx, px = x - g[0][0], pz = z - g[0][2];
            if (std::fabs(all) < 1e-9)
                continue;
            const double u = (px * vz - pz * vx) / all, v = (ux * pz - uz * px) / all;
            if (u < -1e-4 || v < -1e-4 || u + v > 1.0001)
                continue;
            const double at = g[0][1] + u * (g[1][1] - g[0][1]) + v * (g[2][1] - g[0][1]);
            if (std::fabs(at - y) <= reach && !(std::fabs(best - y) <= std::fabs(at - y)))
                best = at;
        }
        return best;
    };
    std::size_t feet = 0;
    for (const auto &[n, all] : seated) {
        std::vector<FootSeat::Face> piece;
        for (const Triangle *t : all)
            piece.push_back({{{t->corners[0].x, t->corners[0].y, t->corners[0].z},
                              {t->corners[1].x, t->corners[1].y, t->corners[1].z},
                              {t->corners[2].x, t->corners[2].y, t->corners[2].z}}});
        const auto to = FootSeat::lowered(piece, map.named[static_cast<std::size_t>(n)].seat, height);
        feet += to.size();
        for (Triangle *t : all) {
            const auto ways = picture_ways(*t).up;
            for (Corner &c : t->corners)
                if (const auto at = to.find(FootSeat::key({c.x, c.y, c.z})); at != to.end()) {
                    const double down = at->second - c.y;
                    c.s += static_cast<float>(ways[0] * down), c.t += static_cast<float>(ways[1] * down);
                    c.y = static_cast<float>(at->second);
                }
            t->seat = -1;
        }
    }
    report += " " + std::to_string(feet) + " corners of moved pieces' feet put down to the ground;";
}

namespace {

// A triangle's corner at shares of its three
Corner corner_at(const Triangle &t, const std::array<double, 3> &share)
{
    const double two = share[0] + share[1];
    return two > 0.0 ? between(between(t.corners[0], t.corners[1], static_cast<float>(share[1] / two)), t.corners[2],
                               static_cast<float>(share[2]))
                     : t.corners[2];
}

std::array<std::array<double, 3>, 3> places(const Triangle &t)
{
    std::array<std::array<double, 3>, 3> at{};
    for (std::size_t c = 0; c < 3; ++c)
        at[c] = {t.corners[c].x, t.corners[c].y, t.corners[c].z};
    return at;
}

// Whether a triangle is a floor (less than 60 degrees steep)
bool level(const std::array<std::array<double, 3>, 3> &t)
{
    std::array<double, 3> u{}, v{};
    for (std::size_t k = 0; k < 3; ++k)
        u[k] = t[1][k] - t[0][k], v[k] = t[2][k] - t[0][k];
    const double x = u[1] * v[2] - u[2] * v[1], y = u[2] * v[0] - u[0] * v[2], z = u[0] * v[1] - u[1] * v[0];
    return std::fabs(y) > 0.5 * std::hypot(x, y, z);
}

// The solid packet of each texture with the most triangles, a texture's new ones put with them; for `floors` on a KH1
// room one that takes shadows first (on_kh1_receiver split its packets): paved tiles in a wall's packet took none
std::map<int, std::size_t> solid_packets(const Map &map, bool floors = false)
{
    std::map<int, std::size_t> of;
    const auto rank = [&](const Packet &p) { return floors && map.kh1 && !p.no_shadow ? 1 : 0; };
    for (std::size_t i = 0; i < map.background.size(); ++i) {
        const Packet &p = map.background[i];
        if (p.alpha)
            continue;
        if (const auto [at, fresh] = of.try_emplace(p.texture, i); !fresh) {
            const Packet &q = map.background[at->second];
            if (rank(q) < rank(p) || (rank(q) == rank(p) && q.triangles.size() < p.triangles.size()))
                at->second = i;
        }
    }
    return of;
}

} // namespace

// `pave_disc`, `pave_rings`, `pave_path`: the floors of their pictures in their polygon paved anew (kh2_map_paving.h), a disc's put
// with the solid packet drawing the picture of the quarter they fall in
void lay_paving(Map &map, std::string &report)
{
    const std::map<int, std::size_t> packet_of = solid_packets(map, true);
    for (const Paving &paving : map.pavings) {
        const bool disc = paving.kind == PavingKind::disc;
        if (std::any_of(paving.textures.begin(), disc ? paving.textures.end() : paving.textures.begin() + 1,
                        [&](int t) { return packet_of.count(t) == 0; })) {
            report += " a paving names a texture the map draws nothing in;";
            continue;
        }
        std::size_t laid = 0;
        std::map<std::size_t, std::vector<Triangle>> made;
        for (std::size_t pk = 0; pk < map.background.size(); ++pk) {
            Packet &p = map.background[pk];
            if (p.alpha ||
                std::find(paving.textures.begin(), paving.textures.end(), p.texture) == paving.textures.end())
                continue;
            std::vector<Triangle> &out = made[pk];
            for (const Triangle &t : p.triangles) {
                std::array<std::array<double, 3>, 3> at{};
                std::array<std::array<double, 2>, 3> plan{};
                for (std::size_t c = 0; c < 3; ++c) {
                    at[c] = {t.corners[c].x, t.corners[c].y, t.corners[c].z};
                    plan[c] = {at[c][0], at[c][2]};
                }
                if (t.held || t.paved || !level(at) ||
                    !paving_holds(paving, (plan[0][0] + plan[1][0] + plan[2][0]) / 3.0,
                                  (plan[0][1] + plan[1][1] + plan[2][1]) / 3.0)) {
                    out.push_back(t);
                    continue;
                }
                const std::vector<PavingPiece> pieces = pave(paving, plan);
                if (pieces.empty()) {
                    out.push_back(t);
                    continue;
                }
                ++laid;
                for (const PavingPiece &piece : pieces) {
                    const int texture = disc ? piece.texture : paving.textures.front();
                    Triangle &to = made[piece.laid ? packet_of.at(texture) : pk].emplace_back(t);
                    to.paved = piece.laid && paving.kind == PavingKind::edge;
                    for (std::size_t c = 0; c < 3; ++c) {
                        to.corners[c] = corner_at(t, piece.corners[c].share);
                        if (!piece.laid)
                            continue;
                        to.corners[c].s = static_cast<float>(piece.corners[c].uv[0] * kTexels);
                        to.corners[c].t = static_cast<float>(piece.corners[c].uv[1] * kTexels);
                    }
                }
            }
        }
        for (auto &[pk, triangles] : made) {
            map.background[pk].triangles = std::move(triangles);
            if (!disc)
                map.background[pk].repeat_s = map.background[pk].repeat_t = true;
        }
        report += " " + std::to_string(laid) +
                  (disc                               ? " triangles paved as a disc;"
                   : paving.kind == PavingKind::rings ? " triangles paved in rings;"
                   : paving.kind == PavingKind::edge  ? " triangles paved along an edge;"
                                                      : " triangles paved along a path;");
    }
}

// `add_point_faces ... paved`: the settings' own floors, among the map's for the paving to lay
void add_floors(Map &map, std::string &report)
{
    const auto packet_of = solid_packets(map);
    std::size_t added = 0;
    for (const PointFaces &faces : map.added_faces) {
        const auto to = packet_of.find(faces.texture);
        if (!faces.paved)
            continue;
        if (to == packet_of.end()) {
            report += " `add_point_faces " + std::to_string(faces.texture) + "`: the map draws nothing solid in it;";
            continue;
        }
        std::size_t into = to->second;
        if (map.kh1 && map.background[into].no_shadow) {
            // (a KH1 room's floors take shadows: into one of that picture's that does, else a copy that does)
            into = map.background.size();
            for (std::size_t i = 0; i < map.background.size() && into == map.background.size(); ++i)
                if (const Packet &p = map.background[i]; p.texture == faces.texture && !p.alpha && !p.no_shadow)
                    into = i;
            if (into == map.background.size()) {
                Packet copy = map.background[to->second];
                copy.triangles.clear();
                copy.no_shadow = false;
                for (kh2::DrawOctreeEntry &e : map.octree.entries)
                    if (std::find(e.packets.begin(), e.packets.end(), static_cast<int>(to->second)) !=
                        e.packets.end()) {
                        e.packets.push_back(static_cast<int>(into));
                        break;
                    }
                map.background.push_back(std::move(copy));
            }
        }
        Packet &packet = map.background[into];
        packet.repeat_s = packet.repeat_t = true;
        for (std::size_t i = 0; i + 2 < faces.points.size(); i += 3, ++added)
            packet.triangles.push_back(point_face(map, faces, i));
    }
    if (added > 0)
        report += " " + std::to_string(added) + " floor faces added;";
}

// `stretch_mesh`: each triangle no part took cut along the mesh's edges and put where it goes, then the pictures named
// (`stretch_mesh_tile`) laid again at their own size (kh2_map_relay.h), the others drawn out with their triangles
void lay_mesh(Map &map, std::string &report)
{
    if (map.plan.empty())
        return;
    std::vector<RelayTriangle> relaid;
    std::vector<std::array<std::size_t, 2>> relaid_at; // (packet, triangle)
    std::size_t put = 0;
    for (std::size_t pk = 0; pk < map.background.size(); ++pk) {
        Packet &p = map.background[pk];
        int family = -1, ways = 0;
        for (std::size_t f = 0; f < map.mesh_tiles.size() && !p.alpha; ++f)
            for (const auto &[texture, listed] : map.mesh_tiles[f])
                if (texture == p.texture)
                    family = static_cast<int>(f), ways = listed;
        std::vector<Triangle> out;
        out.reserve(p.triangles.size());
        for (const Triangle &t : p.triangles) {
            if (t.held) {
                out.push_back(t);
                continue;
            }
            std::array<std::array<double, 3>, 3> at{};
            for (std::size_t c = 0; c < 3; ++c)
                at[c] = {t.corners[c].x, t.corners[c].y, t.corners[c].z};
            auto pieces = map.plan.cut(at);
            if (pieces.empty())
                pieces.push_back({{{1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}}});
            for (const auto &shares : pieces) {
                Triangle &made = out.emplace_back(t);
                RelayTriangle r;
                for (std::size_t c = 0; c < 3; ++c) {
                    Corner &o = made.corners[c] = corner_at(t, shares[c]);
                    r.was[c] = khdays::assets::days::PlanMesh::corner(at, shares[c]);
                    r.now[c] = map.plan.put(r.was[c]);
                    r.now[c][1] += p.alpha ? map.mesh_over.value_or(kBlendOver) : 0.0;
                    r.uv[c] = {o.s / kTexels, o.t / kTexels};
                    o.x = static_cast<float>(r.now[c][0]), o.y = static_cast<float>(r.now[c][1]);
                    o.z = static_cast<float>(r.now[c][2]);
                }
                ++put;
                if (family >= 0) {
                    r.family = family, r.picture = p.texture, r.ways = ways;
                    r.size = map.mesh_tile_sizes[static_cast<std::size_t>(family)];
                    r.turns = map.mesh_tile_turns[static_cast<std::size_t>(family)] && level(r.now);
                    relaid.push_back(r);
                    relaid_at.push_back({pk, out.size() - 1});
                }
            }
        }
        p.triangles = std::move(out);
        p.repeat_s = p.repeat_s || (ways & 1) != 0;
        p.repeat_t = p.repeat_t || (ways & 2) != 0;
    }
    relay_pictures(relaid);
    for (std::size_t i = 0; i < relaid.size(); ++i)
        for (std::size_t c = 0; c < 3; ++c) {
            Corner &o = map.background[relaid_at[i][0]].triangles[relaid_at[i][1]].corners[c];
            o.s = static_cast<float>(relaid[i].uv[c][0] * kTexels),
            o.t = static_cast<float>(relaid[i].uv[c][1] * kTexels);
        }
    report += " " + std::to_string(put) + " triangles put by the mesh, " + std::to_string(relaid.size()) +
              " with their pictures laid again;";
}

} // namespace khdays::kh2_map
