#include "khdays/assets/plan_mesh.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace khdays::assets::days {

namespace {

constexpr double kOn = 1e-4;  // a place this near a side is on it (the room's units)

// Twice the plan's area of three places, above 0 one way round
double turn(double ax, double az, double bx, double bz, double cx, double cz) {
    return (bx - ax) * (cz - az) - (bz - az) * (cx - ax);
}

// A list by height (its first number, rising) at one: in proportion between two, past the ends the end's own
template <std::size_t N> std::array<double, N> by_height(const std::vector<std::array<double, N>>& at, double y) {
    if (y <= at.front()[0])
        return at.front();
    for (std::size_t i = 1; i < at.size(); ++i) {
        if (y > at[i][0])
            continue;
        std::array<double, N> v{};
        const double share = (y - at[i - 1][0]) / (at[i][0] - at[i - 1][0]);
        for (std::size_t k = 0; k < N; ++k)
            v[k] = at[i - 1][k] + (at[i][k] - at[i - 1][k]) * share;
        return v;
    }
    return at.back();
}

// `<i> <n> <height> <value> ...` for any number of the mesh's points, heights rising, put in `lists` by point
template <std::size_t N>
bool parse_by_height(const std::string& words, std::size_t points,
                     std::vector<std::vector<std::array<double, N>>>* lists) {
    std::istringstream in(words);
    auto made = *lists;
    made.resize(points);
    std::size_t given = 0;
    for (std::size_t i = 0, n = 0; in >> i; ++given) {
        if (!(in >> n) || n == 0 || n > 4096 || i >= made.size())
            return false;
        std::vector<std::array<double, N>> at(n);
        for (std::size_t k = 0; k < n; ++k) {
            for (double& v : at[k])
                if (!(in >> v))
                    return false;
            if (k > 0 && at[k][0] <= at[k - 1][0])
                return false;
        }
        made[i] = std::move(at);
    }
    if (!in.eof() || given == 0)
        return false;
    *lists = std::move(made);
    return true;
}

}  // namespace

double PlanMesh::past(std::size_t face, double x, double z) const {
    const auto& f = faces[face];
    double most = 0.0;
    const auto &a = points[f[0]], &b = points[f[1]], &c = points[f[2]];
    const double way = turn(a[0], a[1], b[0], b[1], c[0], c[1]) > 0.0 ? 1.0 : -1.0;
    for (std::size_t k = 0; k < 3; ++k) {
        const auto &p = points[f[k]], &q = points[f[(k + 1) % 3]];
        most = std::max(most, -way * turn(p[0], p[1], q[0], q[1], x, z) / std::hypot(q[0] - p[0], q[1] - p[1]));
    }
    return most;
}

double PlanMesh::up(std::size_t point, double y) const {
    if (point >= levels.size() || levels[point].empty())
        return points[point][3];
    return by_height(levels[point], y)[1];
}

std::array<double, 2> PlanMesh::aside(std::size_t point, double y) const {
    if (point >= leans.size() || leans[point].empty())
        return {};
    const auto at = by_height(leans[point], y);
    return {at[1], at[2]};
}

const std::vector<std::size_t>& PlanMesh::near(const PlanGrid::Box& at) const {
    return grid.near(at, faces.size(), [this](std::size_t i) {
        const auto &a = points[faces[i][0]], &b = points[faces[i][1]], &c = points[faces[i][2]];
        return PlanGrid::Box{std::min({a[0], b[0], c[0]}), std::min({a[1], b[1], c[1]}), std::max({a[0], b[0], c[0]}),
                             std::max({a[1], b[1], c[1]})};
    });
}

PlanMesh::Point PlanMesh::put(const Point& p) const {
    std::size_t best = faces.size();
    double least = INFINITY;
    for (const std::size_t i : near({p[0], p[2], p[0], p[2]}))
        if (past(i, p[0], p[2]) <= 0.0) {
            least = 0.0, best = i;
            break;
        }
    for (std::size_t i = 0; i < faces.size() && least > 0.0; ++i)
        if (const double off = past(i, p[0], p[2]); off < least)
            least = off, best = i;
    if (best == faces.size())
        return p;
    const auto &a = points[faces[best][0]], &b = points[faces[best][1]], &c = points[faces[best][2]];
    const double all = turn(a[0], a[1], b[0], b[1], c[0], c[1]);
    const double sa = turn(p[0], p[2], b[0], b[1], c[0], c[1]) / all;
    const double sb = turn(a[0], a[1], p[0], p[2], c[0], c[1]) / all, sc = 1.0 - sa - sb;
    const auto& f = faces[best];
    const auto la = aside(f[0], p[1]), lb = aside(f[1], p[1]), lc = aside(f[2], p[1]);
    return {sa * (a[2] + la[0]) + sb * (b[2] + lb[0]) + sc * (c[2] + lc[0]),
            p[1] + sa * up(f[0], p[1]) + sb * up(f[1], p[1]) + sc * up(f[2], p[1]),
            sa * (a[4] + la[1]) + sb * (b[4] + lb[1]) + sc * (c[4] + lc[1])};
}

PlanMesh::Point PlanMesh::corner(const std::array<Point, 3>& t, const Point& share) {
    Point p{};
    for (std::size_t i = 0; i < 3; ++i) {
        if (share[i] == 1.0)
            return t[i];
        for (std::size_t k = 0; k < 3; ++k)
            p[k] += share[i] * t[i][k];
    }
    // (on a grid far under a pixel: two triangles work out a place of the side they share each its own way)
    constexpr double kGrid = 4096.0;
    for (double& v : p)
        v = std::round(v * kGrid) / kGrid;
    return p;
}

std::vector<PlanMesh::Shares> PlanMesh::cut(const std::array<Point, 3>& t) const {
    using Piece = std::vector<Point>;
    const auto place = [&t](const Point& s) {
        Point p{};
        for (std::size_t k = 0; k < 3; ++k)
            p[k] = s[0] * t[0][k] + s[1] * t[1][k] + s[2] * t[2][k];
        return p;
    };
    std::array<double, 2> lo{INFINITY, INFINITY}, hi{-INFINITY, -INFINITY};
    for (const Point& c : t)
        for (std::size_t k = 0; k < 2; ++k)
            lo[k] = std::min(lo[k], c[2 * k]), hi[k] = std::max(hi[k], c[2 * k]);
    std::vector<std::size_t> taken;
    std::vector<Shares> out;
    for (const std::size_t i : near({lo[0], lo[1], hi[0], hi[1]})) {
        const auto& f = faces[i];
        const auto &a = points[f[0]], &b = points[f[1]], &c = points[f[2]];
        if (std::min({a[0], b[0], c[0]}) > hi[0] + kOn || std::max({a[0], b[0], c[0]}) < lo[0] - kOn ||
            std::min({a[1], b[1], c[1]}) > hi[1] + kOn || std::max({a[1], b[1], c[1]}) < lo[1] - kOn)
            continue;
        const double way = turn(a[0], a[1], b[0], b[1], c[0], c[1]) > 0.0 ? 1.0 : -1.0;
        Piece piece{{1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}};
        bool clipped = false;
        for (std::size_t k = 0; k < 3 && piece.size() >= 3; ++k) {
            const auto &p = points[f[k]], &q = points[f[(k + 1) % 3]];
            const double l = std::hypot(q[0] - p[0], q[1] - p[1]);
            const auto in = [&](const Point& s) {
                const Point at = place(s);
                return way * turn(p[0], p[1], q[0], q[1], at[0], at[2]) / l;
            };
            Piece kept;
            for (std::size_t n = 0; n < piece.size(); ++n) {
                const Point &u = piece[n], &v = piece[(n + 1) % piece.size()];
                const double du = in(u), dv = in(v);
                if (du >= -kOn)
                    kept.push_back(u);
                else
                    clipped = true;
                if ((du > kOn && dv < -kOn) || (du < -kOn && dv > kOn)) {
                    const double s = du / (du - dv);
                    kept.push_back({u[0] + (v[0] - u[0]) * s, u[1] + (v[1] - u[1]) * s, u[2] + (v[2] - u[2]) * s});
                }
            }
            piece = std::move(kept);
        }
        if (piece.size() < 3)
            continue;
        if (!clipped)
            return {};
        // (what lies along a side of two faces, an upright wall's, whole: the first's alone. One that leaves it at the
        // flattest angle is each face's in part)
        if (std::any_of(taken.begin(), taken.end(), [&](std::size_t o) {
                return std::all_of(piece.begin(), piece.end(), [&](const Point& s) {
                    const Point at = place(s);
                    return past(o, at[0], at[2]) <= 1.01 * kOn;
                });
            }))
            continue;
        bool any = false;
        for (std::size_t n = 1; n + 1 < piece.size(); ++n) {
            const Point p = place(piece[0]), q = place(piece[n]), r = place(piece[n + 1]);
            Point u{}, v{};
            for (std::size_t k = 0; k < 3; ++k)
                u[k] = q[k] - p[k], v[k] = r[k] - p[k];
            const double area =
                std::hypot(u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]);
            if (area > 1e-9) {
                out.push_back({piece[0], piece[n], piece[n + 1]});
                any = true;
            }
        }
        if (any)
            taken.push_back(i);
    }
    return out;
}

bool parse_mesh_points(const std::string& words, PlanMesh* out) {
    std::istringstream in(words);
    std::vector<std::array<double, 5>> made;
    for (std::array<double, 5> p{}; in >> p[0];) {
        for (std::size_t k = 1; k < 5; ++k)
            if (!(in >> p[k]))
                return false;
        made.push_back(p);
    }
    if (!in.eof() || made.empty())
        return false;
    out->points.insert(out->points.end(), made.begin(), made.end());
    return true;
}

bool parse_mesh_faces(const std::string& words, PlanMesh* out) {
    std::istringstream in(words);
    std::vector<std::array<std::size_t, 3>> made;
    for (std::array<std::size_t, 3> f{}; in >> f[0];) {
        if (!(in >> f[1] >> f[2]) || std::max({f[0], f[1], f[2]}) >= out->points.size())
            return false;
        const auto &a = out->points[f[0]], &b = out->points[f[1]], &c = out->points[f[2]];
        if (std::fabs(turn(a[0], a[1], b[0], b[1], c[0], c[1])) < 1e-9)
            return false;
        made.push_back(f);
    }
    if (!in.eof() || made.empty())
        return false;
    out->faces.insert(out->faces.end(), made.begin(), made.end());
    return true;
}

bool parse_mesh_levels(const std::string& words, PlanMesh* out) {
    return parse_by_height(words, out->points.size(), &out->levels);
}

bool parse_mesh_leans(const std::string& words, PlanMesh* out) {
    return parse_by_height(words, out->points.size(), &out->leans);
}

}  // namespace khdays::assets::days
