// A drawn-out map's floors as one (`fill_ground`, `light_ground`, docs/KH2_MAPS.md): whether a place has one, and how
// light the ones about it are. What fills a gap in them, and a patch darkened for a thing since moved away, take it.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <istream>
#include <string>
#include <vector>

#include "khdays/assets/plan_grid.h"

namespace khdays::kh2_map {

using FloorPlan = std::vector<std::array<double, 2>>; // a polygon of the floor plan, x z

// `fill_ground <texture> in <x> <z> ...`: the room's own ground there drawn where the map has no floor on it
struct GroundFill final {
    int texture = 0;
    FloorPlan in;
};

inline bool read_floor_plan(std::istream &words, FloorPlan &plan)
{
    for (std::array<double, 2> p{}; words >> p[0];) {
        if (!(words >> p[1]))
            return false;
        plan.push_back(p);
    }
    return words.eof() && plan.size() >= 3;
}

inline bool on_floor_plan(const FloorPlan &plan, double x, double z)
{
    bool in = false;
    for (std::size_t i = 0, j = plan.size() - 1; i < plan.size(); j = i++) {
        const auto &a = plan[i], &b = plan[j];
        if ((a[1] > z) != (b[1] > z) && x < (b[0] - a[0]) * (z - a[1]) / (b[1] - a[1]) + a[0])
            in = !in;
    }
    return in;
}

struct FloorFace final {
    std::array<std::array<double, 3>, 3> place{};
    std::array<std::array<float, 4>, 3> colour{};
};

class Floors final {
public:
    std::vector<FloorFace> faces;

    // Whether a floor lies at a place, no more than `below` under it or `above` over it
    bool at(double x, double y, double z, double below, double above) const
    {
        for (const std::size_t i : near({x, z, x, z})) {
            const auto s = shares(faces[i], x, z);
            const double up = height(faces[i], s) - y;
            if (std::min({s[0], s[1], s[2]}) >= -1e-4 && up >= -below && up <= above)
                return true;
        }
        return false;
    }

    // The colours of the floors about a place, each by how near it is, the nearest mostly: one at the place
    // itself gives its own there. False when none is within `kFar`, or at its height (`kRise`).
    bool light(double x, double y, double z, std::array<float, 4> &out) const
    {
        double least = kSame;
        for (const std::size_t i : near({x, z, x, z})) {
            const auto s = shares(faces[i], x, z);
            const double off = std::fabs(height(faces[i], s) - y);
            if (std::min({s[0], s[1], s[2]}) < 0.0 || off > least)
                continue;
            least = off;
            for (std::size_t c = 0; c < 4; ++c)
                out[c] = static_cast<float>(s[0]) * faces[i].colour[0][c] +
                         static_cast<float>(s[1]) * faces[i].colour[1][c] +
                         static_cast<float>(s[2]) * faces[i].colour[2][c];
        }
        if (least < kSame)
            return true;
        for (double r = kNear; r <= kFar; r *= 2.0) {
            std::array<double, 4> sum{};
            double weights = 0.0, nearest = INFINITY;
            for (const std::size_t i : near({x - r, z - r, x + r, z + r})) {
                const FloorFace &f = faces[i];
                std::array<double, 3> s = shares(f, x, z);
                for (double &v : s)
                    v = std::max(v, 0.0);
                const double all = s[0] + s[1] + s[2];
                for (double &v : s)
                    v /= all;
                if (std::fabs(height(f, s) - y) > kRise)
                    continue;
                double d = 1e-4;
                for (const std::size_t k : {std::size_t{0}, std::size_t{2}}) {
                    const double off =
                        s[0] * f.place[0][k] + s[1] * f.place[1][k] + s[2] * f.place[2][k] - (k == 0 ? x : z);
                    d += off * off;
                }
                nearest = std::min(nearest, d);
                const double weight = 1.0 / (d * d);
                for (std::size_t c = 0; c < 4; ++c)
                    sum[c] += weight *
                              (s[0] * static_cast<double>(f.colour[0][c]) + s[1] * static_cast<double>(f.colour[1][c]) +
                               s[2] * static_cast<double>(f.colour[2][c]));
                weights += weight;
            }
            // (one found may lie past the box's side, with others as near outside it: wider once more)
            if (weights <= 0.0 || (nearest > r * r && r < kFar))
                continue;
            for (std::size_t c = 0; c < 4; ++c)
                out[c] = static_cast<float>(sum[c] / weights);
            return true;
        }
        return false;
    }

private:
    static constexpr double kNear = 1.0, kFar = 32.0, kRise = 1.5, kSame = 0.3;

    static std::array<double, 3> shares(const FloorFace &f, double x, double z)
    {
        const auto &p = f.place;
        const double d = (p[1][0] - p[0][0]) * (p[2][2] - p[0][2]) - (p[2][0] - p[0][0]) * (p[1][2] - p[0][2]);
        const double b = ((x - p[0][0]) * (p[2][2] - p[0][2]) - (p[2][0] - p[0][0]) * (z - p[0][2])) / d;
        const double c = ((p[1][0] - p[0][0]) * (z - p[0][2]) - (x - p[0][0]) * (p[1][2] - p[0][2])) / d;
        return {1.0 - b - c, b, c};
    }
    static double height(const FloorFace &f, const std::array<double, 3> &s)
    {
        return s[0] * f.place[0][1] + s[1] * f.place[1][1] + s[2] * f.place[2][1];
    }
    std::vector<std::size_t> near(const assets::days::PlanGrid::Box &at) const
    {
        return grid.near(at, faces.size(), [&](std::size_t i) {
            const auto &p = faces[i].place;
            return assets::days::PlanGrid::Box{
                std::min({p[0][0], p[1][0], p[2][0]}), std::min({p[0][2], p[1][2], p[2][2]}),
                std::max({p[0][0], p[1][0], p[2][0]}), std::max({p[0][2], p[1][2], p[2][2]})};
        });
    }
    assets::days::PlanGrid grid;
};

} // namespace khdays::kh2_map
