// A drawn-out map's pictures laid again at their own size (`stretch_mesh_tile`, docs/KH2_MAPS.md): bricks and paving
// repeated over a longer wall or a wider floor, not drawn out with it.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <deque>
#include <map>
#include <tuple>
#include <vector>

namespace khdays::kh2_map {

// A triangle before and after it was moved, its picture places in whole pictures; `family`: pictures laid as one (two
// brick pictures of one wall), `picture` which of them, `ways` the ways it repeats (bit 0 s, bit 1 t), `size` how many
// times its own size it is to be (a floor of a map drawn larger)
struct RelayTriangle final {
    int family = 0, picture = 0, ways = 3;
    double size = 1.0;
    bool turns = false; // its rows free to turn with the floor's bends (`turn`): at its own size whichever way it lies
    std::array<std::array<double, 3>, 3> was{}, now{};
    std::array<std::array<double, 2>, 3> uv{};
};

// The picture place each corner would have from corner 0 if the picture had only turned with the triangle: its slope on
// the triangle as it was, turned as the move turns it (the polar part of the move), over its sides as they are
struct RelayIdeal final {
    std::array<std::array<double, 2>, 2> sides{}, now{}, slope{}; // (the triangle's sides on its plane; the picture's
    double area = 0.0;                                            // slope there)
};

inline bool relay_ideal(const RelayTriangle &t, RelayIdeal &out)
{
    auto &[sides, now, along, area] = out;
    using P3 = std::array<double, 3>;
    const auto frame = [](const std::array<P3, 3> &p, std::array<std::array<double, 2>, 2> &m) {
        P3 a{}, b{};
        for (std::size_t k = 0; k < 3; ++k)
            a[k] = p[1][k] - p[0][k], b[k] = p[2][k] - p[0][k];
        const double l = std::hypot(a[0], a[1], a[2]);
        const P3 n{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
        const double twice = std::hypot(n[0], n[1], n[2]);
        if (l < 1e-6 || twice < 1e-7)
            return 0.0;
        m = {{{l, 0.0}, {(a[0] * b[0] + a[1] * b[1] + a[2] * b[2]) / l, twice / l}}}; // (each side's two coordinates)
        return twice;
    };
    std::array<std::array<double, 2>, 2> was{};
    const double before = frame(t.was, was);
    area = frame(t.now, now);
    if (before <= 0.0 || area <= 0.0)
        return false;
    // the old frame's coordinates to the shares of the two sides, then to the new frame's: the move on the plane
    const double det = was[0][0] * was[1][1] - was[0][1] * was[1][0];
    const std::array<std::array<double, 2>, 2> back{
        {{was[1][1] / det, -was[1][0] / det}, {-was[0][1] / det, was[0][0] / det}}};
    std::array<std::array<double, 2>, 2> move{}, slope{};
    for (std::size_t r = 0; r < 2; ++r)
        for (std::size_t c = 0; c < 2; ++c) {
            move[r][c] = now[0][r] * back[0][c] + now[1][r] * back[1][c];
            slope[r][c] = (t.uv[1][r] - t.uv[0][r]) * back[0][c] + (t.uv[2][r] - t.uv[0][r]) * back[1][c];
        }
    double cs = move[0][0] + move[1][1], sn = move[1][0] - move[0][1];
    const double l = std::hypot(cs, sn);
    cs = l > 1e-12 ? cs / l : 1.0, sn = l > 1e-12 ? sn / l : 0.0;
    for (std::size_t s = 0; s < 2; ++s) { // (turned back into the old frame, then along the slope)
        const double x = cs * now[s][0] + sn * now[s][1], y = -sn * now[s][0] + cs * now[s][1];
        for (std::size_t r = 0; r < 2; ++r)
            sides[s][r] = (slope[r][0] * x + slope[r][1] * y) / t.size;
    }
    for (std::size_t r = 0; r < 2; ++r)
        along[r] = {(slope[r][0] * cs - slope[r][1] * sn) / t.size, (slope[r][0] * sn + slope[r][1] * cs) / t.size};
    return true;
}

// The ideal turned on its plane to lie nearest the places its corners have: what they give, taken back through the
// slope to the plane, over its sides there
inline void relay_turned(RelayIdeal &ideal, const std::array<std::array<double, 2>, 2> &given)
{
    const auto &m = ideal.slope;
    const double det = m[0][0] * m[1][1] - m[0][1] * m[1][0];
    if (std::fabs(det) < 1e-9)
        return;
    double cs = 0.0, sn = 0.0;
    for (std::size_t s = 0; s < 2; ++s) {
        const double x = (m[1][1] * given[s][0] - m[0][1] * given[s][1]) / det;
        const double y = (m[0][0] * given[s][1] - m[1][0] * given[s][0]) / det;
        cs += ideal.now[s][0] * x + ideal.now[s][1] * y, sn += ideal.now[s][0] * y - ideal.now[s][1] * x;
    }
    const double l = std::hypot(cs, sn);
    if (l < 1e-12)
        return;
    cs /= l, sn /= l;
    for (std::size_t s = 0; s < 2; ++s) {
        const double x = cs * ideal.now[s][0] - sn * ideal.now[s][1], y = sn * ideal.now[s][0] + cs * ideal.now[s][1];
        for (std::size_t r = 0; r < 2; ++r)
            ideal.sides[s][r] = m[r][0] * x + m[r][1] * y;
    }
}

// Lays each triangle's picture again: corners joined where the map joins them (a place, a family and picture places
// whole pictures apart), all solved as one by least squares toward each triangle's own ideal. A place where two
// pictures of a family meet at a whole picture keeps meeting at one; a loop (a wall round a court) closes by whole ones.
inline void relay_pictures(std::vector<RelayTriangle> &triangles)
{
    constexpr double kWhole = 0.02; // (KH1's quads run 64 to 16256 of 16384)
    const auto whole = [](double v) { return std::fabs(v - std::round(v)) < kWhole; };
    // each corner's class (place, family, picture places but for whole pictures) and how many whole ones it is off it
    struct Class final {
        std::array<double, 2> uv{};
        std::vector<std::array<std::size_t, 2>> corners; // (triangle, corner)
    };
    std::vector<Class> classes;
    std::map<std::array<long long, 4>, std::vector<std::size_t>> at;
    std::vector<std::array<std::size_t, 3>> class_of(triangles.size());
    for (std::size_t i = 0; i < triangles.size(); ++i)
        for (std::size_t c = 0; c < 3; ++c) {
            const RelayTriangle &t = triangles[i];
            auto &here = at[{t.family, std::llround(t.was[c][0] * 2e3), std::llround(t.was[c][1] * 2e3),
                             std::llround(t.was[c][2] * 2e3)}];
            auto found = std::find_if(here.begin(), here.end(), [&](std::size_t k) {
                return whole(t.uv[c][0] - classes[k].uv[0]) && whole(t.uv[c][1] - classes[k].uv[1]);
            });
            if (found == here.end()) {
                found = here.insert(here.end(), classes.size());
                classes.push_back({t.uv[c], {}});
            }
            classes[*found].corners.push_back({i, c});
            class_of[i][c] = *found;
        }
    // the triangles walked from one to the next, each shifted whole pictures so that their places run on; a corner come
    // back to by another way a whole number off is a node of its own there, the two a loop's ends
    using Sheet = std::array<long long, 2>;
    const auto off = [&](std::size_t i, std::size_t c) {
        const auto &from = classes[class_of[i][c]].uv;
        return Sheet{std::llround(triangles[i].uv[c][0] - from[0]), std::llround(triangles[i].uv[c][1] - from[1])};
    };
    std::vector<Sheet> shift(triangles.size());
    std::vector<int> island(triangles.size(), -1);
    std::vector<std::map<Sheet, std::size_t>> sheets(classes.size());
    struct Node final {
        int island = 0;
        std::array<double, 2> was{}, u{};
        std::array<bool, 2> whole{}; // where two pictures of the family meet at a whole one
    };
    std::vector<Node> nodes;
    std::vector<std::array<std::size_t, 3>> node_of(triangles.size());
    struct Loop final {
        std::size_t first, again;
        Sheet apart;
    };
    std::vector<Loop> loops;
    int islands = 0;
    for (std::size_t seed = 0; seed < triangles.size(); ++seed) {
        if (island[seed] >= 0)
            continue;
        island[seed] = islands;
        std::deque<std::size_t> next{seed};
        while (!next.empty()) {
            const std::size_t i = next.front();
            next.pop_front();
            for (std::size_t c = 0; c < 3; ++c) {
                const std::size_t k = class_of[i][c];
                const Sheet o = off(i, c), sheet{o[0] + shift[i][0], o[1] + shift[i][1]};
                const auto [found, fresh] = sheets[k].try_emplace(sheet, nodes.size());
                if (fresh) {
                    Node n;
                    n.island = islands;
                    for (std::size_t a = 0; a < 2; ++a)
                        n.was[a] = classes[k].uv[a] + static_cast<double>(sheet[a]);
                    if (sheets[k].size() > 1) {
                        const auto &first = sheets[k].begin()->second == nodes.size() ? *std::next(sheets[k].begin())
                                                                                      : *sheets[k].begin();
                        loops.push_back(
                            {first.second, nodes.size(), {sheet[0] - first.first[0], sheet[1] - first.first[1]}});
                    }
                    nodes.push_back(n);
                }
                node_of[i][c] = found->second;
                for (const auto &[j, d] : classes[k].corners) {
                    if (island[j] >= 0)
                        continue;
                    // (over a side first: two classes shared)
                    std::size_t shared = 0;
                    for (const std::size_t other : class_of[j])
                        shared += std::count(class_of[i].begin(), class_of[i].end(), other) > 0 ? 1U : 0U;
                    const Sheet oj = off(j, d);
                    island[j] = islands;
                    shift[j] = {sheet[0] - oj[0], sheet[1] - oj[1]};
                    shared > 1 ? next.push_front(j) : next.push_back(j);
                }
            }
        }
        ++islands;
    }
    for (std::size_t k = 0; k < classes.size(); ++k) {
        const auto &corners = classes[k].corners;
        const bool meet = std::any_of(corners.begin(), corners.end(), [&](const auto &c) {
            return triangles[c[0]].picture != triangles[corners[0][0]].picture;
        });
        for (const auto &[sheet, n] : sheets[k])
            for (std::size_t a = 0; a < 2 && meet; ++a)
                nodes[n].whole[a] = whole(nodes[n].was[a]);
    }
    struct Edge final {
        std::size_t to;
        std::array<double, 2> want; // to's place - this one's
        double weight;
    };
    std::vector<std::vector<Edge>> edges(nodes.size());
    const auto join = [&](std::size_t i, std::size_t j, const std::array<double, 2> &want, double weight) {
        edges[i].push_back({j, want, weight});
        edges[j].push_back({i, {-want[0], -want[1]}, weight});
    };
    std::vector<int> ways(static_cast<std::size_t>(islands), 3);
    std::vector<RelayIdeal> ideals(triangles.size());
    bool turning = false;
    for (std::size_t i = 0; i < triangles.size(); ++i) {
        const RelayTriangle &t = triangles[i];
        ways[static_cast<std::size_t>(island[i])] &= t.ways;
        if (!relay_ideal(t, ideals[i])) {
            for (std::size_t s = 0; s < 2; ++s)
                for (std::size_t a = 0; a < 2; ++a)
                    ideals[i].sides[s][a] = t.uv[s + 1][a] - t.uv[0][a];
            ideals[i].area = 1e-6, ideals[i].slope = {};
        }
        turning = turning || t.turns;
    }
    const auto join_all = [&] {
        for (auto &e : edges)
            e.clear();
        for (std::size_t i = 0; i < triangles.size(); ++i) {
            const RelayTriangle &t = triangles[i];
            const auto &sides = ideals[i].sides;
            const std::array<std::array<double, 2>, 3> ideal{{{0.0, 0.0}, sides[0], sides[1]}};
            for (std::size_t c = 0; c < 3; ++c) {
                const std::size_t d = (c + 1) % 3, i0 = node_of[i][c], i1 = node_of[i][d];
                if (i0 == i1)
                    continue;
                double l2 = 1e-4;
                for (std::size_t k = 0; k < 3; ++k)
                    l2 += (t.now[d][k] - t.now[c][k]) * (t.now[d][k] - t.now[c][k]);
                join(i0, i1, {ideal[d][0] - ideal[c][0], ideal[d][1] - ideal[c][1]},
                     std::max(ideals[i].area, 1e-4) / l2);
            }
        }
    };
    join_all();
    // (L + anchors) u = b by conjugate gradients, an incomplete Cholesky factor of it dividing out, each axis alone
    std::vector<std::array<double, 2>> pin(nodes.size(), {1e-6, 1e-6}), to(nodes.size());
    for (std::size_t n = 0; n < nodes.size(); ++n)
        to[n] = nodes[n].u = nodes[n].was;
    // (the factor is kept while the sides' weights and the pins are: `settle` changes what the sides want alone)
    const std::size_t count = nodes.size();
    std::vector<std::size_t> begin(count + 1), column;
    std::vector<double> off_diagonal, weight(count), bound(count);
    std::array<std::vector<double>, 2> lowers, diagonals;
    const auto factor = [&] {
        column.clear(), off_diagonal.clear();
        std::fill(weight.begin(), weight.end(), 0.0);
        for (std::size_t i = 0; i < count; ++i) {
            begin[i] = column.size(); // (each place's neighbours before it, once each, their sides' weights added up)
            std::map<std::size_t, double> row;
            for (const Edge &e : edges[i]) {
                weight[i] += e.weight;
                if (e.to < i)
                    row[e.to] += e.weight;
            }
            for (const auto &[j, w] : row)
                column.push_back(j), off_diagonal.push_back(-w);
        }
        begin[count] = column.size();
        for (std::size_t a = 0; a < 2; ++a) {
            std::vector<double> &lower = lowers[a] = off_diagonal, &diagonal = diagonals[a];
            diagonal.assign(count, 0.0);
            for (std::size_t i = 0; i < count; ++i) {
                diagonal[i] = (weight[i] + pin[i][a]) * 1.001;
                for (std::size_t k = begin[i]; k < begin[i + 1]; ++k) {
                    const std::size_t j = column[k];
                    double sum = off_diagonal[k];
                    for (std::size_t m = begin[i], n = begin[j]; m < k && n < begin[j + 1];)
                        if (column[m] == column[n])
                            sum -= lower[m++] * lower[n++];
                        else
                            column[m] < column[n] ? ++m : ++n;
                    lower[k] = sum / diagonal[j];
                    diagonal[i] -= lower[k] * lower[k];
                }
                diagonal[i] = std::sqrt(std::max(diagonal[i], 1e-3 * (weight[i] + pin[i][a])));
            }
        }
    };
    std::vector<double> x(count), r(count), p(count), q(count), z(count);
    // (`near`: the square of how far out, in pictures, a place may be left)
    const auto solve = [&](int most, double near) {
        for (std::size_t a = 0; a < 2; ++a) {
            const std::vector<double> &lower = lowers[a], &diagonal = diagonals[a];
            const auto apply = [&](const std::vector<double> &v, std::vector<double> &out) {
                for (std::size_t i = 0; i < count; ++i) {
                    double sum = (weight[i] + pin[i][a]) * v[i];
                    for (std::size_t k = begin[i]; k < begin[i + 1]; ++k)
                        sum += off_diagonal[k] * v[column[k]], out[column[k]] += off_diagonal[k] * v[i];
                    out[i] = sum;
                }
            };
            const auto divide = [&] {
                for (std::size_t i = 0; i < count; ++i) {
                    double sum = r[i];
                    for (std::size_t k = begin[i]; k < begin[i + 1]; ++k)
                        sum -= lower[k] * z[column[k]];
                    z[i] = sum / diagonal[i];
                }
                for (std::size_t i = count; i-- > 0;) {
                    z[i] /= diagonal[i];
                    for (std::size_t k = begin[i]; k < begin[i + 1]; ++k)
                        z[column[k]] -= lower[k] * z[i];
                }
            };
            for (std::size_t i = 0; i < count; ++i)
                x[i] = nodes[i].u[a];
            apply(x, q);
            double rz = 0.0, scale = 0.0;
            for (std::size_t i = 0; i < count; ++i) {
                bound[i] = pin[i][a] * to[i][a];
                for (const Edge &e : edges[i])
                    bound[i] -= e.weight * e.want[a]; // (an edge i->j wants u_j - u_i = want)
                r[i] = bound[i] - q[i];
            }
            divide();
            p = z;
            for (std::size_t i = 0; i < count; ++i)
                rz += r[i] * z[i], scale += weight[i];
            for (int k = 0; k < most && rz > near * scale; ++k) {
                apply(p, q);
                double pq = 0.0;
                for (std::size_t i = 0; i < count; ++i)
                    pq += p[i] * q[i];
                if (!(pq > 0.0))
                    break;
                const double alpha = rz / pq;
                for (std::size_t i = 0; i < count; ++i)
                    x[i] += alpha * p[i], r[i] -= alpha * q[i];
                divide();
                double more = 0.0;
                for (std::size_t i = 0; i < count; ++i)
                    more += r[i] * z[i];
                for (std::size_t i = 0; i < count; ++i)
                    p[i] = z[i] + (more / rz) * p[i];
                rz = more;
            }
            for (std::size_t i = 0; i < count; ++i)
                nodes[i].u[a] = x[i];
        }
    };
    // `turns`: each such triangle's ideal turned to what the places about it came to, and all solved again, so many times
    std::vector<Edge> ends; // (the loops', joined again each time: `to` the one end, `want` the other's)
    const auto settle = [&](int times) {
        for (int k = 0; k < times && turning; ++k) {
            for (std::size_t i = 0; i < triangles.size(); ++i) {
                if (!triangles[i].turns)
                    continue;
                const auto &a = nodes[node_of[i][0]].u, &b = nodes[node_of[i][1]].u, &c = nodes[node_of[i][2]].u;
                relay_turned(ideals[i], {{{b[0] - a[0], b[1] - a[1]}, {c[0] - a[0], c[1] - a[1]}}});
            }
            join_all();
            for (std::size_t l = 0; l < ends.size(); ++l)
                join(loops[l].first, ends[l].to, ends[l].want, ends[l].weight);
            solve(40, 1e-9);
        }
    };
    factor();
    solve(1500, 1e-11);
    settle(6);
    // the loops' ends put whole pictures apart (the mean of those of one island and one way round, rounded), the
    // pictures' meetings on whole ones, and all solved again
    std::map<std::tuple<int, Sheet>, std::pair<std::array<double, 2>, int>> rounds;
    for (const Loop &l : loops) {
        auto &[sum, n] = rounds[{nodes[l.first].island, l.apart}];
        for (std::size_t a = 0; a < 2; ++a)
            sum[a] += nodes[l.again].u[a] - nodes[l.first].u[a];
        ++n;
    }
    for (const Loop &l : loops) {
        const auto &[sum, n] = rounds[{nodes[l.first].island, l.apart}];
        ends.push_back({l.again, {std::round(sum[0] / n), std::round(sum[1] / n)}, 1e3});
        join(l.first, l.again, ends.back().want, 1e3);
    }
    bool again = !loops.empty();
    for (std::size_t n = 0; n < nodes.size(); ++n)
        for (std::size_t a = 0; a < 2; ++a)
            if (nodes[n].whole[a])
                pin[n][a] = 1e3, to[n][a] = std::round(nodes[n].u[a]), again = true;
    if (again) {
        factor();
        solve(1500, 1e-11);
        settle(3);
    }
    for (std::size_t i = 0; i < triangles.size(); ++i) {
        RelayTriangle &t = triangles[i];
        for (std::size_t a = 0; a < 2; ++a) {
            if (((ways[static_cast<std::size_t>(island[i])] >> a) & 1) == 0)
                continue;
            std::array<double, 3> u{};
            for (std::size_t c = 0; c < 3; ++c)
                u[c] = nodes[node_of[i][c]].u[a];
            const double back = std::floor(std::min({u[0], u[1], u[2]})); // (small again, for a float's precision)
            for (std::size_t c = 0; c < 3; ++c)
                t.uv[c][a] = u[c] - back;
        }
    }
}

} // namespace khdays::kh2_map
