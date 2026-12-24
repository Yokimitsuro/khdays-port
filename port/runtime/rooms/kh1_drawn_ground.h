// A KH1 map's own drawn faces walked on (`bank_drawn`, docs/KH2_MAPS.md, "Collision"): a hill drawn with KH1's shape,
// which neither Days's collision nor KH1's coarser one follows. Of one picture, laid as the drawing lays them
// (`stretch_mesh`, `lay_ground`), cut off at a plan's edge, each turned to its front: KH1 draws them from both
// sides, their turns mixed.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <istream>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "khdays/assets/days_collision_build.h" // GroundLay
#include "khdays/assets/plan_mesh.h"

namespace khdays::kh2_map {

struct DrawnGround final {
    using Point = std::array<double, 3>;
    using Face = std::array<Point, 3>;
    int picture = 0;             // the map's, as the drawing's settings number it
    std::uint64_t groups = 0;    // the draw groups taken
    bool wholes = false;         // `whole <y> <x0> <z0> <x1> <z1>`: a face wholly over that height, its middle
    double high = 0.0;           // in the box, is taken whole (what hangs out over the plan's edge)
    std::array<double, 4> box{}; //
    std::vector<std::array<double, 2>> in; // the plan (convex) the others are cut off at
    Point by{};                            // `by <x> <y> <z>`: then moved so (a rock the drawing's `move_pieces` moves)
};

// Reads `<picture> <groups> [whole <y> <x0> <z0> <x1> <z1>] [by <x> <y> <z>] <x> <z> <x> <z> <x> <z> ...`
inline bool parse_drawn_ground(std::istream &words, DrawnGround &out)
{
    std::string groups, word;
    if (!(words >> out.picture >> groups) || out.picture < 0)
        return false;
    char *end = nullptr;
    out.groups = std::strtoull(groups.c_str(), &end, 16);
    if (end == nullptr || *end != '\0' || out.groups == 0)
        return false;
    std::vector<double> plan;
    while (words >> word) {
        if (word == "whole" && plan.empty() && !out.wholes) {
            out.wholes = true;
            if (!(words >> out.high >> out.box[0] >> out.box[1] >> out.box[2] >> out.box[3]))
                return false;
            continue;
        }
        if (word == "by" && plan.empty()) {
            if (!(words >> out.by[0] >> out.by[1] >> out.by[2]))
                return false;
            continue;
        }
        plan.push_back(std::strtod(word.c_str(), &end));
        if (*end != '\0' || !std::isfinite(plan.back()))
            return false;
    }
    for (std::size_t k = 0; k + 1 < plan.size(); k += 2)
        out.in.push_back({plan[k], plan[k + 1]});
    return plan.size() % 2 == 0 && out.in.size() >= 3;
}

inline double upward(const DrawnGround::Face &f) // (its normal's y, not to length)
{
    return (f[1][2] - f[0][2]) * (f[2][0] - f[0][0]) - (f[1][0] - f[0][0]) * (f[2][2] - f[0][2]);
}

// The faces (one a triangle, a second of the same corners dropped) turned as the ones they share a side with, each
// joined piece by its highest one, which looks up
inline std::vector<DrawnGround::Face> turned_alike(const std::vector<DrawnGround::Face> &faces)
{
    using Key = std::array<long, 3>;
    const auto key = [](const DrawnGround::Point &p) {
        return Key{std::lround(p[0] * 200.0), std::lround(p[1] * 200.0), std::lround(p[2] * 200.0)};
    };
    std::vector<DrawnGround::Face> out;
    std::vector<std::array<Key, 3>> keys;
    std::set<std::array<Key, 3>> seen;
    for (const DrawnGround::Face &f : faces) {
        const std::array<Key, 3> k{key(f[0]), key(f[1]), key(f[2])};
        std::array<Key, 3> sorted = k;
        std::sort(sorted.begin(), sorted.end());
        if (sorted[0] == sorted[1] || sorted[1] == sorted[2] || !seen.insert(sorted).second)
            continue;
        out.push_back(f);
        keys.push_back(k);
    }
    std::map<std::pair<Key, Key>, std::vector<std::size_t>> sides;
    for (std::size_t i = 0; i < out.size(); ++i)
        for (std::size_t c = 0; c < 3; ++c)
            sides[std::minmax(keys[i][c], keys[i][(c + 1) % 3])].push_back(i);
    std::vector<std::size_t> order(out.size());
    for (std::size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    const auto height = [&](std::size_t i) { return out[i][0][1] + out[i][1][1] + out[i][2][1]; };
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return height(a) > height(b); });
    std::vector<bool> done(out.size());
    const auto turn = [&](std::size_t i) {
        std::swap(out[i][1], out[i][2]);
        std::swap(keys[i][1], keys[i][2]);
    };
    for (const std::size_t first : order) {
        if (done[first])
            continue;
        if (upward(out[first]) < 0.0)
            turn(first);
        done[first] = true;
        std::vector<std::size_t> open{first};
        while (!open.empty()) {
            const std::size_t i = open.back();
            open.pop_back();
            for (std::size_t c = 0; c < 3; ++c) {
                const Key a = keys[i][c], b = keys[i][(c + 1) % 3];
                const std::vector<std::size_t> &beside = sides[std::minmax(a, b)];
                if (beside.size() != 2)
                    continue; // (an edge, or a place three sheets meet: no saying which goes on)
                const std::size_t j = beside[0] == i ? beside[1] : beside[0];
                if (done[j])
                    continue;
                for (std::size_t d = 0; d < 3; ++d)
                    if (keys[j][d] == a && keys[j][(d + 1) % 3] == b) {
                        turn(j); // (two faces turned alike go along their side each its own way)
                        break;
                    }
                done[j] = true;
                open.push_back(j);
            }
        }
    }
    return out;
}

// `faces` (the map's, upright, the room's units) as `mesh` and then `lay` put them, those of `ground` it takes
inline std::vector<DrawnGround::Face> drawn_ground(const std::vector<DrawnGround::Face> &faces,
                                                   const khdays::assets::days::PlanMesh &mesh,
                                                   const khdays::assets::days::GroundLay &lay,
                                                   const DrawnGround &ground)
{
    using Mesh = khdays::assets::days::PlanMesh;
    const auto put = [&](const DrawnGround::Point &p) {
        const DrawnGround::Point q = mesh.empty() ? p : mesh.put(p);
        return lay.faces.empty() ? q : lay.put(q);
    };
    double around = 0.0; // (the plan's turn: its inside the side its area is on)
    for (std::size_t k = 0; k < ground.in.size(); ++k) {
        const auto &a = ground.in[k], &b = ground.in[(k + 1) % ground.in.size()];
        around += a[0] * b[1] - b[0] * a[1];
    }
    const auto cut_off = [&](std::vector<DrawnGround::Point> poly) {
        for (std::size_t k = 0; k < ground.in.size() && poly.size() >= 3; ++k) {
            const auto &a = ground.in[k], &b = ground.in[(k + 1) % ground.in.size()];
            const auto side = [&](const DrawnGround::Point &p) {
                const double s = (b[0] - a[0]) * (p[2] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]);
                return around > 0.0 ? s : -s;
            };
            std::vector<DrawnGround::Point> next;
            for (std::size_t i = 0; i < poly.size(); ++i) {
                const DrawnGround::Point &p = poly[i], &q = poly[(i + 1) % poly.size()];
                const double sp = side(p), sq = side(q);
                if (sp >= 0.0)
                    next.push_back(p);
                if ((sp > 0.0 && sq < 0.0) || (sp < 0.0 && sq > 0.0)) {
                    const double t = sp / (sp - sq);
                    next.push_back({p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t, p[2] + (q[2] - p[2]) * t});
                }
            }
            poly = std::move(next);
        }
        return poly;
    };
    std::vector<DrawnGround::Face> out;
    for (const DrawnGround::Face &f : turned_alike(faces)) {
        std::vector<DrawnGround::Face> laid;
        const auto cut = mesh.empty() ? std::vector<Mesh::Shares>{} : mesh.cut(f);
        for (const Mesh::Shares &shares : cut)
            laid.push_back(
                {put(Mesh::corner(f, shares[0])), put(Mesh::corner(f, shares[1])), put(Mesh::corner(f, shares[2]))});
        if (cut.empty())
            laid.push_back({put(f[0]), put(f[1]), put(f[2])});
        double low = INFINITY, x = 0.0, z = 0.0;
        for (const DrawnGround::Point &p : f) {
            const DrawnGround::Point q = put(p);
            low = std::min(low, q[1]);
            x += q[0] / 3.0;
            z += q[2] / 3.0;
        }
        if (ground.wholes && low > ground.high && x >= ground.box[0] && x <= ground.box[2] && z >= ground.box[1] &&
            z <= ground.box[3]) {
            out.insert(out.end(), laid.begin(), laid.end());
            continue;
        }
        for (const DrawnGround::Face &piece : laid) {
            const auto poly = cut_off({piece[0], piece[1], piece[2]});
            for (std::size_t k = 1; k + 1 < poly.size(); ++k) {
                DrawnGround::Face made{poly[0], poly[k], poly[k + 1]};
                // (ground at its foot looks up: a second sheet KH1 lays there is a piece of its own, turned any way)
                if (upward(made) < 0.0 && (!ground.wholes || made[0][1] < ground.high))
                    std::swap(made[1], made[2]);
                out.push_back(made);
            }
        }
    }
    for (DrawnGround::Face &f : out)
        for (DrawnGround::Point &p : f)
            for (std::size_t a = 0; a < 3; ++a)
                p[a] += ground.by[a];
    return out;
}

} // namespace khdays::kh2_map
