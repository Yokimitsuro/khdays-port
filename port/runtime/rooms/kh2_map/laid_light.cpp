// The light of what is laid or copied: taken from the map's own surface where it is put.
#include "loading.h"
#include "map.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace khdays::kh2_map {

LitFace lit_face(const std::array<Corner, 3> &cs)
{
    LitFace l;
    for (std::size_t k = 0; k < 3; ++k) {
        l.place[k] = {cs[k].x, cs[k].y, cs[k].z};
        l.colour[k] = {cs[k].r, cs[k].g, cs[k].b, cs[k].a};
    }
    const auto &p = l.place;
    const float e1[3] = {p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2]};
    const float e2[3] = {p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2]};
    l.normal = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
    const float length = std::hypot(l.normal[0], l.normal[1], l.normal[2]);
    for (float &n : l.normal)
        n /= std::max(length, 1e-12F);
    l.offset = l.normal[0] * p[0][0] + l.normal[1] * p[0][1] + l.normal[2] * p[0][2];
    return l;
}

// A `laid ... light` copy's triangles lit as the map's own surface in their plane is where they are put (its first
// `before` packets, before the stretches: a doorway's planks carried over it take the wall's light about it)
void light_laid(const Map &map, std::size_t before, std::vector<Triangle> &kept)
{
    std::vector<LitFace> room;
    for (std::size_t p = 0; p < before && p < map.background.size(); ++p)
        for (const Triangle &t : map.background[p].triangles)
            room.push_back(lit_face(t.corners));
    for (Triangle &t : kept) {
        const LitFace own = lit_face(t.corners);
        for (Corner &c : t.corners)
            light_from(room, own, c);
    }
}

// A corner given the colours of the face of `faces` in `own`'s plane that holds it (or the nearest), within its own
void light_from(const std::vector<LitFace> &faces, const LitFace &own, Corner &c)
{
    // (the plane seen along its normal's largest axis)
    const std::size_t drop = std::fabs(own.normal[0]) > std::fabs(own.normal[1])
                                 ? (std::fabs(own.normal[0]) > std::fabs(own.normal[2]) ? 0 : 2)
                                 : (std::fabs(own.normal[1]) > std::fabs(own.normal[2]) ? 1 : 2);
    const std::size_t a = drop == 0 ? 1 : 0, b = drop == 2 ? 1 : 2;
    const float point[3] = {c.x, c.y, c.z}, u = point[a], v = point[b];
    float best = -INFINITY;
    std::array<float, 3> w{};
    const LitFace *in = nullptr;
    // (outside them all: the faces' nearest colours blended by how near, so a gap is lit from either side evenly)
    std::array<double, 4> sum{};
    double weights = 0.0;
    for (const LitFace &l : faces) {
        const float facing = l.normal[0] * own.normal[0] + l.normal[1] * own.normal[1] + l.normal[2] * own.normal[2];
        if (facing < 0.999F || std::fabs(l.offset - own.offset) > 1e-3F)
            continue;
        const auto &q = l.place;
        const float d = (q[1][a] - q[0][a]) * (q[2][b] - q[0][b]) - (q[2][a] - q[0][a]) * (q[1][b] - q[0][b]);
        if (std::fabs(d) < 1e-9F)
            continue;
        const float b1 = ((u - q[0][a]) * (q[2][b] - q[0][b]) - (q[2][a] - q[0][a]) * (v - q[0][b])) / d;
        const float b2 = ((q[1][a] - q[0][a]) * (v - q[0][b]) - (u - q[0][a]) * (q[1][b] - q[0][b])) / d;
        if (const float least = std::min({1.0F - b1 - b2, b1, b2}); least > best)
            best = least, w = {1.0F - b1 - b2, b1, b2}, in = &l;
        std::array<float, 3> near{std::max(0.0F, 1.0F - b1 - b2), std::max(0.0F, b1), std::max(0.0F, b2)};
        const float total = near[0] + near[1] + near[2];
        for (float &n : near)
            n /= total;
        const float du = near[0] * q[0][a] + near[1] * q[1][a] + near[2] * q[2][a] - u;
        const float dv = near[0] * q[0][b] + near[1] * q[1][b] + near[2] * q[2][b] - v;
        const double weight = 1.0 / std::pow(static_cast<double>(du * du + dv * dv) + 1e-6, 2.0);
        for (std::size_t i = 0; i < 4; ++i)
            sum[i] += weight * (near[0] * l.colour[0][i] + near[1] * l.colour[1][i] + near[2] * l.colour[2][i]);
        weights += weight;
    }
    if (in == nullptr)
        return;
    float *to[4] = {&c.r, &c.g, &c.b, &c.a};
    for (std::size_t i = 0; i < 4; ++i) {
        const auto &k = in->colour;
        *to[i] = best >= -1e-3F
                     ? std::clamp(w[0] * k[0][i] + w[1] * k[1][i] + w[2] * k[2][i],
                                  std::min({k[0][i], k[1][i], k[2][i]}), std::max({k[0][i], k[1][i], k[2][i]}))
                     : static_cast<float>(sum[i] / weights);
    }
}

} // namespace khdays::kh2_map
