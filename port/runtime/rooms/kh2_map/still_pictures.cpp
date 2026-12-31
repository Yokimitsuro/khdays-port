// `stretch_still`: parts of a stretched map whose pictures stay in their place and size.
#include "geometry.h"
#include "loading.h"
#include "map.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace khdays::kh2_map {

namespace {

// `stretch_still ... like ... tile <w> <h>`: a wall's picture (its plane across `drop`) made whole repeats to each
// tile, as it is at the corner of the map's grid of tiles (from 0) nearest the place: no drift from tile to tile
void tile_picture(PicturePlace &place, const MapStill &still, std::size_t drop)
{
    const std::size_t along = drop == 0 ? 2 : 0;
    const std::array<std::pair<std::size_t, float>, 2> axes{{{along, still.tile[0]}, {1, still.tile[1]}}};
    std::array<float, 3> corner = still.at;
    for (const auto &[a, size] : axes)
        corner[a] = std::round(still.at[a] / size) * size;
    for (std::size_t k = 0; k < 2; ++k) {
        const float there = place.value(k, corner);
        for (const auto &[a, size] : axes)
            if (const float n = std::round(place.grow[k][a] * size / kTexels); n != 0.0F)
                place.grow[k][a] = n * kTexels / size;
        place.st[k] = there;
    }
    place.at = corner;
}

// `stretch_still` without `like`: each corner keeps its place and picture, and the growth of its picture there (s and t
// over the plane: the mean of the triangles' meeting at it with that picture, by area); it then takes its own picture
// moved by that growth as far as it moves. Shared corners stay alike, unmoved ones as they were (each triangle's own
// growth split KH1's narrowed timbers' grain where their corners met; one growth a face, its posts' unlike tiles)
void corner_pictures(const std::vector<Triangle *> &taken, int ways)
{
    std::vector<PicturePlace> own(taken.size());
    std::vector<float> area(taken.size(), 0.0F);
    // (s's growth by corners of one place and s, t's of one place and t: across a repeat's seam in the other alike)
    std::map<std::array<long long, 8>, std::array<double, 4>> at; // growth x area, and the area
    const auto key = [](const Corner &c, const std::array<float, 3> &n, std::size_t k) {
        return std::array<long long, 8>{std::llround(c.x * 1000.0),
                                        std::llround(c.y * 1000.0),
                                        std::llround(c.z * 1000.0),
                                        static_cast<long long>(k),
                                        std::llround((k == 0 ? c.s : c.t) / (kTexels * 0.002F)),
                                        std::llround(n[0] * 100.0),
                                        std::llround(n[1] * 100.0),
                                        std::llround(n[2] * 100.0)};
    };
    std::vector<std::array<float, 3>> normal(taken.size());
    for (std::size_t i = 0; i < taken.size(); ++i) {
        std::array<std::array<float, 5>, 3> cs{};
        for (std::size_t k = 0; k < 3; ++k) {
            const Corner &c = taken[i]->corners[k];
            cs[k] = {c.x, c.y, c.z, c.s, c.t};
        }
        const LitFace face = lit_face(taken[i]->corners);
        normal[i] = face.normal;
        std::array<float, 3> e1{}, e2{};
        for (std::size_t a = 0; a < 3; ++a)
            e1[a] = cs[1][a] - cs[0][a], e2[a] = cs[2][a] - cs[0][a];
        const std::array<float, 3> cross{e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                                         e1[0] * e2[1] - e1[1] * e2[0]};
        if (!picture_place(cs, ways, own[i]))
            continue;
        area[i] = 0.5F * std::sqrt(cross[0] * cross[0] + cross[1] * cross[1] + cross[2] * cross[2]);
        for (const Corner &c : taken[i]->corners)
            for (std::size_t k = 0; k < 2; ++k) {
                auto &sum = at[key(c, normal[i], k)];
                for (std::size_t a = 0; a < 3; ++a)
                    sum[a] += static_cast<double>(own[i].grow[k][a]) * area[i];
                sum[3] += area[i];
            }
    }
    for (std::size_t i = 0; i < taken.size(); ++i)
        for (Corner &c : taken[i]->corners) {
            for (std::size_t k = 0; k < 2; ++k) {
                const auto found = at.find(key(c, normal[i], k));
                const bool shared = found != at.end() && found->second[3] > 0.0;
                for (std::size_t a = 0; a < 3; ++a) // (a line alone: its own, none)
                    c.grow[k * 3 + a] =
                        shared ? static_cast<float>(found->second[a] / found->second[3]) : own[i].grow[k][a];
            }
            c.ox = c.x, c.oy = c.y, c.oz = c.z, c.os = c.s, c.ot = c.t;
        }
}

constexpr float kStillCell = 1.0F;

std::int64_t still_cell(int x, int y, int z)
{
    return (static_cast<std::int64_t>(x) + 0x100000) << 42 | (static_cast<std::int64_t>(y) + 0x100000) << 21 |
           (static_cast<std::int64_t>(z) + 0x100000);
}

StillSource still_source(const std::vector<Triangle *> &taken)
{
    StillSource out;
    for (const Triangle *t : taken) {
        StillSource::Face f;
        const LitFace face = lit_face(t->corners);
        f.normal = face.normal, f.offset = face.offset;
        const auto &n = f.normal;
        f.drop = std::fabs(n[1]) >= std::fabs(n[0]) && std::fabs(n[1]) >= std::fabs(n[2]) ? 1
                 : std::fabs(n[0]) > std::fabs(n[2])                                      ? 0
                                                                                          : 2;
        std::array<float, 3> lo{1e30F, 1e30F, 1e30F}, hi{-1e30F, -1e30F, -1e30F};
        for (std::size_t k = 0; k < 3; ++k) {
            const Corner &c = t->corners[k];
            f.c[k] = {c.x, c.y, c.z, c.s, c.t};
            for (std::size_t a = 0; a < 3; ++a)
                lo[a] = std::min(lo[a], f.c[k][a]), hi[a] = std::max(hi[a], f.c[k][a]);
        }
        const auto id = static_cast<std::uint32_t>(out.faces.size());
        out.faces.push_back(f);
        const auto cell = [](float v) { return static_cast<int>(std::floor(v / kStillCell)); };
        for (int x = cell(lo[0]); x <= cell(hi[0]); ++x)
            for (int y = cell(lo[1]); y <= cell(hi[1]); ++y)
                for (int z = cell(lo[2]); z <= cell(hi[2]); ++z)
                    out.cells[still_cell(x, y, z)].push_back(id);
    }
    return out;
}

// The picture `source` had where a corner of a triangle facing `normal` now lies, each a whole repeat from `estimate`
// to it; false when no face of that plane lay there
bool still_picture_at(const StillSource &source, const std::array<float, 3> &p, const std::array<float, 3> &normal,
                      const std::array<float, 2> &estimate, std::array<float, 2> &out)
{
    const auto cell = [](float v) { return static_cast<int>(std::floor(v / kStillCell)); };
    const auto found = source.cells.find(still_cell(cell(p[0]), cell(p[1]), cell(p[2])));
    if (found == source.cells.end())
        return false;
    float best = 1e30F;
    for (std::uint32_t id : found->second) {
        const StillSource::Face &f = source.faces[id];
        if (f.normal[0] * normal[0] + f.normal[1] * normal[1] + f.normal[2] * normal[2] < 0.999F ||
            std::fabs(f.normal[0] * p[0] + f.normal[1] * p[1] + f.normal[2] * p[2] - f.offset) > 0.003F)
            continue;
        const std::size_t a = f.drop == 0 ? 1 : 0, b = f.drop == 2 ? 1 : 2;
        const auto &q = f.c;
        const float d = (q[1][a] - q[0][a]) * (q[2][b] - q[0][b]) - (q[2][a] - q[0][a]) * (q[1][b] - q[0][b]);
        if (std::fabs(d) < 1e-9F)
            continue;
        const float b1 = ((p[a] - q[0][a]) * (q[2][b] - q[0][b]) - (q[2][a] - q[0][a]) * (p[b] - q[0][b])) / d;
        const float b2 = ((q[1][a] - q[0][a]) * (p[b] - q[0][b]) - (p[a] - q[0][a]) * (q[1][b] - q[0][b])) / d;
        if (std::min({1.0F - b1 - b2, b1, b2}) < -1e-4F)
            continue;
        std::array<float, 2> v{};
        float off = 0.0F;
        for (std::size_t k = 0; k < 2; ++k) {
            const float at = q[0][3 + k] + b1 * (q[1][3 + k] - q[0][3 + k]) + b2 * (q[2][3 + k] - q[0][3 + k]);
            v[k] = at + kTexels * std::round((estimate[k] - at) / kTexels);
            off += std::fabs(v[k] - estimate[k]);
        }
        if (off < best)
            best = off, out = v;
    }
    return best < 1e30F;
}

} // namespace

StillPictures still_pictures(Map &map)
{
    StillPictures out;
    std::vector<PicturePlace> &places = out.places;
    const auto place_of = [](const Triangle &t, int ways, PicturePlace &place) {
        std::array<std::array<float, 5>, 3> corners{};
        for (std::size_t k = 0; k < 3; ++k) {
            const Corner &c = t.corners[k];
            corners[k] = {c.x, c.y, c.z, c.s, c.t};
        }
        return picture_place(corners, ways, place);
    };
    for (const MapStill &still : map.stills)
        for (const auto &[texture, ways] : still.textures) {
            const auto in = [&](const Triangle &t, const Packet &p) {
                return texture == p.texture && !t.held && t.still < 0 &&
                       std::all_of(
                           t.corners.begin(), t.corners.end(), [&](const Corner &c) { return in_box(still.box, c); });
            };
            // (`like`: the one laying of the triangle holding the place, seen from above or along its plane; of those,
            // the one whose plane passes nearest it: a wall's place lies in a corner's return face too, seen so)
            int shared = -1;
            std::size_t shared_drop = 1;
            float nearest = 0.0F;
            for (const Packet &p : map.background)
                for (const Triangle &t : p.triangles) {
                    if (!still.like || !in(t, p))
                        continue;
                    const LitFace face = lit_face(t.corners);
                    const std::size_t drop = std::fabs(face.normal[1]) >= std::fabs(face.normal[0]) &&
                                                     std::fabs(face.normal[1]) >= std::fabs(face.normal[2])
                                                 ? 1
                                             : std::fabs(face.normal[0]) > std::fabs(face.normal[2]) ? 0
                                                                                                     : 2;
                    const std::size_t a = drop == 0 ? 1 : 0, b = drop == 2 ? 1 : 2;
                    const auto &q = face.place;
                    const float d =
                        (q[1][a] - q[0][a]) * (q[2][b] - q[0][b]) - (q[2][a] - q[0][a]) * (q[1][b] - q[0][b]);
                    if (std::fabs(d) < 1e-9F)
                        continue;
                    const float u = still.at[a], v = still.at[b];
                    const float b1 = ((u - q[0][a]) * (q[2][b] - q[0][b]) - (q[2][a] - q[0][a]) * (v - q[0][b])) / d;
                    const float b2 = ((q[1][a] - q[0][a]) * (v - q[0][b]) - (u - q[0][a]) * (q[1][b] - q[0][b])) / d;
                    const float off = std::fabs(face.normal[0] * still.at[0] + face.normal[1] * still.at[1] +
                                                face.normal[2] * still.at[2] - face.offset);
                    PicturePlace place;
                    if (std::min({1.0F - b1 - b2, b1, b2}) >= -1e-4F && (shared < 0 || off < nearest) &&
                        place_of(t, ways, place)) {
                        if (shared < 0) {
                            shared = static_cast<int>(places.size());
                            places.push_back(place);
                        } else {
                            places[static_cast<std::size_t>(shared)] = place;
                        }
                        nearest = off, shared_drop = drop;
                    }
                }
            if (shared >= 0 && still.tile[0] > 0.0F && shared_drop != 1)
                tile_picture(places[static_cast<std::size_t>(shared)], still, shared_drop);
            if (shared >= 0) {
                for (Packet &p : map.background)
                    for (Triangle &t : p.triangles)
                        if (in(t, p))
                            t.still = shared;
                continue;
            }
            std::vector<Triangle *> taken;
            for (Packet &p : map.background)
                for (Triangle &t : p.triangles)
                    if (in(t, p))
                        taken.push_back(&t);
            corner_pictures(taken, ways);
            PicturePlace by_corner;
            by_corner.ways = ways;
            by_corner.by_corner = true;
            by_corner.source = static_cast<int>(out.sources.size());
            out.sources.push_back(still_source(taken));
            for (Triangle *t : taken)
                t->still = static_cast<int>(places.size());
            places.push_back(by_corner);
        }
    return out;
}

void put_pictures_back(Map &map, const StillPictures &still)
{
    for (Packet &p : map.background)
        for (Triangle &t : p.triangles) {
            if (t.still < 0 || t.held)
                continue;
            const PicturePlace &place = still.places[static_cast<std::size_t>(t.still)];
            const std::array<float, 3> normal = place.by_corner ? lit_face(t.corners).normal : std::array<float, 3>{};
            for (Corner &c : t.corners) {
                std::array<float, 2> v{};
                if (place.by_corner) {
                    const std::array<float, 3> moved{c.x - c.ox, c.y - c.oy, c.z - c.oz};
                    for (std::size_t k = 0; k < 2; ++k) {
                        v[k] = k == 0 ? c.os : c.ot;
                        for (std::size_t a = 0; a < 3; ++a)
                            v[k] += c.grow[k * 3 + a] * moved[a];
                    }
                    std::array<float, 2> there{};
                    if (place.source >= 0 && still_picture_at(still.sources[static_cast<std::size_t>(place.source)],
                                                              {c.x, c.y, c.z}, normal, v, there))
                        v = there;
                } else {
                    v = {place.value(0, {c.x, c.y, c.z}), place.value(1, {c.x, c.y, c.z})};
                }
                if ((place.ways & 1) != 0)
                    c.s = v[0];
                if ((place.ways & 2) != 0)
                    c.t = v[1];
            }
            p.repeat_s = p.repeat_s || (place.ways & 1) != 0;
            p.repeat_t = p.repeat_t || (place.ways & 2) != 0;
        }
    // (a `by_corner` part's corners of one picture and plane at one place: one picture, their mean, each on its own
    // repeat; a picture looked up beside one estimated, a cut's two sides, met apart)
    std::map<std::array<long long, 7>, std::vector<Corner *>> at;
    for (Packet &p : map.background)
        for (Triangle &t : p.triangles) {
            if (t.still < 0 || t.held || !still.places[static_cast<std::size_t>(t.still)].by_corner)
                continue;
            const std::array<float, 3> n = lit_face(t.corners).normal;
            for (Corner &c : t.corners)
                at[{p.texture, std::llround(n[0] * 100.0), std::llround(n[1] * 100.0), std::llround(n[2] * 100.0),
                    std::llround(c.x * 1000.0), std::llround(c.y * 1000.0), std::llround(c.z * 1000.0)}]
                    .push_back(&c);
        }
    if (at.empty())
        return;
    // (and where one not laid so, a part's or another's, meets them: its picture, kept)
    std::map<std::array<long long, 7>, const Corner *> fixed;
    for (Packet &p : map.background)
        for (Triangle &t : p.triangles) {
            if (t.still >= 0 && !t.held && still.places[static_cast<std::size_t>(t.still)].by_corner)
                continue;
            const std::array<float, 3> n = lit_face(t.corners).normal;
            for (const Corner &c : t.corners) {
                const std::array<long long, 7> key{p.texture,
                                                   std::llround(n[0] * 100.0),
                                                   std::llround(n[1] * 100.0),
                                                   std::llround(n[2] * 100.0),
                                                   std::llround(c.x * 1000.0),
                                                   std::llround(c.y * 1000.0),
                                                   std::llround(c.z * 1000.0)};
                if (at.count(key) != 0)
                    fixed.emplace(key, &c);
            }
        }
    for (auto &[key, corners] : at) {
        const auto kept = fixed.find(key);
        if (corners.size() < 2 && kept == fixed.end())
            continue;
        for (std::size_t k = 0; k < 2; ++k) {
            const auto value = [k](const Corner *c) { return k == 0 ? c->s : c->t; };
            const float first = kept != fixed.end() ? value(kept->second) : value(corners[0]);
            const auto on_first = [&](float v) { return v + kTexels * std::round((first - v) / kTexels); };
            float sum = 0.0F, most = 0.0F;
            for (const Corner *c : corners) {
                sum += on_first(value(c));
                most = std::max(most, std::fabs(on_first(value(c)) - first));
            }
            if (most > 0.25F * kTexels) // (pictures apart, not one picture met apart)
                continue;
            const float to = kept != fixed.end() ? first : sum / static_cast<float>(corners.size());
            for (Corner *c : corners)
                (k == 0 ? c->s : c->t) = to + kTexels * std::round((value(c) - to) / kTexels);
        }
    }
}

} // namespace khdays::kh2_map
