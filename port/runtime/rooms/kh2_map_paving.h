// A drawn-out map's paving laid again (`pave_disc`, `pave_rings`, `pave_path`, docs/KH2_MAPS.md): KH1 lays a court's
// stones in circles, which bent with the court no relaying lays true (kh2_map_relay.h: a circle's rows turn all the
// way round), and a path's in rows across it, which a bent path's relaying leaves waving. A bank's edge stones run along
// its edge (`pave_edge`), and a wall's in level rows along it (`pave_wall`), smeared where the bank is drawn out wider.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <istream>
#include <string>
#include <vector>

namespace khdays::kh2_map {

enum class PavingKind { disc, rings, path, edge, wall };

struct Paving final {
    PavingKind kind = PavingKind::rings;
    double x = 0.0, z = 0.0; // the middle
    double turn = 0.0;       // a disc's, radians
    double across = 1.0,
           along = 1.0; // a ring's picture's size from the middle out (s) and along its rows (t); a disc's
    double from = 0.0, to = 1.0, width = 0.0; // an edge's: the picture's s at it and at the strip's other side
    // a disc's four pictures (a quarter of it, its stones' middle at the inner one's s 1 t 0): the inner, the one
    // beside it, the one below, the far corner's; the others' floors are all drawn in the first one
    std::vector<int> textures;
    std::vector<std::array<double, 2>> line; // a path's middle, its rows across it; an edge
    std::vector<std::array<double, 2>> in;   // the plan's polygon whose floors are laid
};

struct PavingCorner final {
    std::array<double, 3> share{}; // of the triangle's three corners
    std::array<double, 2> uv{};    // in whole pictures
};
struct PavingPiece final {
    std::array<PavingCorner, 3> corners{};
    int texture = 0;
    bool laid = true; // false: past an edge's strip, left as it was
};

// Places of the plan, two numbers each, until `stop` or the line's end
inline bool read_plan(std::istream &words, const char *stop, std::vector<std::array<double, 2>> &out)
{
    std::vector<double> numbers;
    for (std::string item; words >> item && item != stop;) {
        char *end = nullptr;
        numbers.push_back(std::strtod(item.c_str(), &end));
        if (end == item.c_str() || *end != '\0')
            return false;
    }
    for (std::size_t i = 0; i + 1 < numbers.size(); i += 2)
        out.push_back({numbers[i], numbers[i + 1]});
    return numbers.size() % 2 == 0;
}

// The words after `pave_disc`: `<x> <z> <turn degrees> <size> <inner> <beside> <below> <far> in <x z> ...`, after
// `pave_rings`: `<x> <z> <across> <along> <texture> ... in <x z> ...`, after `pave_path`: `<along the path> <across it>
// <texture> ... line <x z> <x z> ... in <x z> ...`, after `pave_edge`: `<along> <s at the edge> <s past the strip>
// <width> <texture> ... line <x z> <x z> ... in <x z> ...`, its strip on the line's side of growing x where it runs to -z, after
// `pave_wall`: as `pave_path`'s, the second size the picture's up the wall
inline bool read_paving(std::istream &words, PavingKind kind, Paving &p)
{
    p.kind = kind;
    const bool lined = kind == PavingKind::path || kind == PavingKind::edge || kind == PavingKind::wall;
    if (!lined && !(words >> p.x >> p.z))
        return false;
    if (kind == PavingKind::disc) {
        if (!(words >> p.turn >> p.across))
            return false;
        p.turn *= 3.14159265358979323846 / 180.0, p.along = p.across;
    } else if (kind == PavingKind::edge) {
        if (!(words >> p.along >> p.from >> p.to >> p.width) || p.width <= 0.0)
            return false;
    } else if (!(words >> p.across >> p.along)) {
        return false;
    }
    const std::string after = lined ? "line" : "in";
    for (std::string item; words >> item && item != after;) {
        char *end = nullptr;
        p.textures.push_back(static_cast<int>(std::strtol(item.c_str(), &end, 10)));
        if (end == item.c_str() || *end != '\0')
            return false;
    }
    if (lined && (!read_plan(words, "in", p.line) || p.line.size() < 2))
        return false;
    return read_plan(words, "", p.in) && p.across > 0.0 && p.along > 0.0 && p.in.size() >= 3 &&
           (kind == PavingKind::disc ? p.textures.size() == 4 : !p.textures.empty());
}

inline bool paving_holds(const Paving &p, double x, double z)
{
    bool in = false;
    for (std::size_t i = 0, j = p.in.size() - 1; i < p.in.size(); j = i++) {
        const auto &a = p.in[i], &b = p.in[j];
        if ((a[1] > z) != (b[1] > z) && x < (b[0] - a[0]) * (z - a[1]) / (b[1] - a[1]) + a[0])
            in = !in;
    }
    return in;
}

// A wall's triangle (its corners' x y z) cut where its line turns (`pave_wall`): its picture along the line and upright
inline std::vector<PavingPiece> pave_wall(const Paving &p, const std::array<std::array<double, 3>, 3> &t)
{
    using Share = std::array<double, 3>;
    const auto place = [&](const Share &s) {
        std::array<double, 3> at{};
        for (std::size_t k = 0; k < 3; ++k)
            at[k] = s[0] * t[0][k] + s[1] * t[1][k] + s[2] * t[2][k];
        return at;
    };
    std::vector<PavingPiece> out;
    std::vector<Share> rest{{1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}};
    double gone = 0.0;
    for (std::size_t i = 0; i + 1 < p.line.size() && rest.size() >= 3; ++i) {
        const auto &a = p.line[i], &b = p.line[i + 1];
        const double l = std::max(std::hypot(b[0] - a[0], b[1] - a[1]), 1e-9);
        const std::array<double, 2> way{(b[0] - a[0]) / l, (b[1] - a[1]) / l};
        // (to the line halving its turn at `b`, the last part on past the end)
        std::array<double, 2> over{};
        const bool last = i + 2 == p.line.size();
        if (!last) {
            const auto &c = p.line[i + 2];
            const double m = std::max(std::hypot(c[0] - b[0], c[1] - b[1]), 1e-9);
            over = {way[0] + (c[0] - b[0]) / m, way[1] + (c[1] - b[1]) / m};
        }
        std::vector<Share> here, past;
        for (std::size_t k = 0; k < rest.size(); ++k) {
            const Share &u = rest[k], &v = rest[(k + 1) % rest.size()];
            const auto off = [&](const Share &s) {
                const auto at = place(s);
                return last ? -1.0 : over[0] * (at[0] - b[0]) + over[1] * (at[2] - b[1]);
            };
            const double du = off(u), dv = off(v);
            (du <= 0.0 ? here : past).push_back(u);
            if ((du < 0.0 && dv > 0.0) || (du > 0.0 && dv < 0.0)) {
                const double f = du / (du - dv);
                const Share cut{u[0] + (v[0] - u[0]) * f, u[1] + (v[1] - u[1]) * f, u[2] + (v[2] - u[2]) * f};
                here.push_back(cut), past.push_back(cut);
            }
        }
        for (std::size_t k = 1; k + 1 < here.size(); ++k) {
            PavingPiece &made = out.emplace_back();
            const std::array<Share, 3> triangle{here[0], here[k], here[k + 1]};
            for (std::size_t n = 0; n < triangle.size(); ++n) {
                const auto at = place(triangle[n]);
                const double along = way[0] * (at[0] - a[0]) + way[1] * (at[2] - a[1]);
                made.corners[n] = {triangle[n], {(gone + along) / p.across, -at[1] / p.along}};
            }
        }
        rest = std::move(past);
        gone += l;
    }
    return out;
}

// A triangle (its corners' x z) cut where the paving's pictures join, each piece with its picture places
inline std::vector<PavingPiece> pave(const Paving &p, const std::array<std::array<double, 2>, 3> &t)
{
    constexpr double kOn = 1e-5, kPi = 3.14159265358979323846;
    constexpr int kSides = 60; // a ring is drawn of so many straight parts
    using Share = std::array<double, 3>;
    using Piece = std::vector<Share>;
    const double cs = std::cos(p.turn), sn = std::sin(p.turn);
    const auto place = [&](const Share &s) {
        const double x = s[0] * t[0][0] + s[1] * t[1][0] + s[2] * t[2][0] - p.x;
        const double z = s[0] * t[0][1] + s[1] * t[1][1] + s[2] * t[2][1] - p.z;
        return std::array<double, 2>{cs * x + sn * z, cs * z - sn * x};
    };
    // the side of a piece where nx x + nz z is over d (way 1) or under it (-1)
    const auto side = [&](const Piece &from, double nx, double nz, double d, double way) {
        Piece out;
        for (std::size_t i = 0; i < from.size(); ++i) {
            const Share &a = from[i], &b = from[(i + 1) % from.size()];
            const auto pa = place(a), pb = place(b);
            const double da = way * (nx * pa[0] + nz * pa[1] - d), db = way * (nx * pb[0] + nz * pb[1] - d);
            if (da >= -kOn)
                out.push_back(a);
            if ((da > kOn && db < -kOn) || (da < -kOn && db > kOn)) {
                const double s = da / (da - db);
                out.push_back({a[0] + (b[0] - a[0]) * s, a[1] + (b[1] - a[1]) * s, a[2] + (b[2] - a[2]) * s});
            }
        }
        return out;
    };
    const auto reach = [&](const Piece &piece, double nx, double nz) {
        std::array<double, 2> r{INFINITY, -INFINITY};
        for (const Share &s : piece) {
            const auto at = place(s);
            r[0] = std::min(r[0], nx * at[0] + nz * at[1]), r[1] = std::max(r[1], nx * at[0] + nz * at[1]);
        }
        return r;
    };
    std::vector<PavingPiece> out;
    const auto add = [&](const Piece &piece, int texture, const auto &uv) {
        for (std::size_t i = 1; i + 1 < piece.size(); ++i) {
            const auto a = place(piece[0]), b = place(piece[i]), c = place(piece[i + 1]);
            if (std::fabs((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])) < 1e-8)
                continue;
            PavingPiece &made = out.emplace_back();
            made.texture = texture;
            const std::array<Share, 3> triangle{piece[0], piece[i], piece[i + 1]};
            for (std::size_t k = 0; k < triangle.size(); ++k)
                made.corners[k] = {triangle[k], uv(place(triangle[k]))};
        }
    };
    const Piece whole{{1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}};
    if (p.kind == PavingKind::disc) {
        // quarter by quarter, the pictures mirrored over its two lines; past two pictures the far one mirrored on
        for (const double wx : {1.0, -1.0})
            for (const double wz : {1.0, -1.0}) {
                const Piece quarter = side(side(whole, wx, 0.0, 0.0, 1.0), 0.0, wz, 0.0, 1.0);
                if (quarter.size() < 3)
                    continue;
                const auto rx = reach(quarter, wx, 0.0), rz = reach(quarter, 0.0, wz);
                for (int i = 0; i * p.across < rx[1] - kOn; ++i)
                    for (int j = 0; j * p.across < rz[1] - kOn; ++j) {
                        Piece piece =
                            side(side(quarter, wx, 0.0, i * p.across, 1.0), wx, 0.0, (i + 1) * p.across, -1.0);
                        piece = side(side(piece, 0.0, wz, j * p.across, 1.0), 0.0, wz, (j + 1) * p.across, -1.0);
                        const int at = std::min(i, 1) + 2 * std::min(j, 1);
                        add(piece, p.textures[static_cast<std::size_t>(at)], [&](const std::array<double, 2> &q) {
                            double u = wx * q[0] / p.across - i, v = wz * q[1] / p.across - j;
                            u = i > 1 && i % 2 == 0 ? 1.0 - u : u, v = j > 1 && j % 2 == 0 ? 1.0 - v : v;
                            return std::array<double, 2>{std::clamp(1.0 - u, 0.004, 0.996),
                                                         std::clamp(v, 0.004, 0.996)};
                        });
                    }
            }
        return out;
    }
    if (p.kind == PavingKind::path || p.kind == PavingKind::edge) {
        // part by part of the line, each between the two lines halving its turns: its rows fan out evenly from one to
        // the other, so they meet where the parts do
        const auto unit = [](const std::array<double, 2> &a, const std::array<double, 2> &b) {
            const double l = std::max(std::hypot(b[0] - a[0], b[1] - a[1]), 1e-9);
            return std::array<double, 3>{(b[0] - a[0]) / l, (b[1] - a[1]) / l, l};
        };
        const std::size_t parts = p.line.size() - 1;
        std::vector<std::array<double, 2>> halving; // each point's: the way on through it
        for (std::size_t i = 0; i <= parts; ++i) {
            const auto in = unit(p.line[i == 0 ? 0 : i - 1], p.line[i == 0 ? 1 : i]);
            const auto on = unit(p.line[i == parts ? parts - 1 : i], p.line[i == parts ? parts : i + 1]);
            const double l = std::max(std::hypot(in[0] + on[0], in[1] + on[1]), 1e-9);
            halving.push_back({(in[0] + on[0]) / l, (in[1] + on[1]) / l});
        }
        double gone = 0.0;
        // (`edge`: each part's strip cut out of what is left, that in lengths of a unit; the rest as it was)
        std::vector<Piece> rest{whole};
        const auto cut_out = [&](double nx, double nz, double d, double way, std::vector<Piece> &pieces,
                                 std::vector<Piece> &past) {
            std::vector<Piece> in;
            for (const Piece &piece : pieces) {
                if (Piece out_of = side(piece, nx, nz, d, -way); out_of.size() >= 3)
                    past.push_back(std::move(out_of));
                if (Piece within = side(piece, nx, nz, d, way); within.size() >= 3)
                    in.push_back(std::move(within));
            }
            pieces = std::move(in);
        };
        for (std::size_t i = 0; i < parts; ++i) {
            const auto way = unit(p.line[i], p.line[i + 1]);
            const auto &a = halving[i], &b = halving[i + 1];
            const double from = a[0] * p.line[i][0] + a[1] * p.line[i][1];
            const double to = b[0] * p.line[i + 1][0] + b[1] * p.line[i + 1][1];
            const auto uv = [&](const std::array<double, 2> &q) {
                const double before = a[0] * q[0] + a[1] * q[1] - from, after = to - b[0] * q[0] - b[1] * q[1];
                const double sum = before + after;
                // (past the line's ends, or where two halving lines meet, straight on)
                const double share = sum > 1e-6 && before >= 0.0 && after >= 0.0
                                         ? before / sum
                                         : ((q[0] - p.line[i][0]) * way[0] + (q[1] - p.line[i][1]) * way[1]) / way[2];
                const double off = (q[1] - p.line[i][1]) * way[0] - (q[0] - p.line[i][0]) * way[1];
                const double on = gone + share * way[2];
                return p.kind == PavingKind::edge
                           ? std::array<double, 2>{p.from + (p.to - p.from) * off / p.width, on / p.along}
                           : std::array<double, 2>{on / p.across, off / p.along};
            };
            if (p.kind == PavingKind::edge) {
                const double edge = p.line[i][1] * way[0] - p.line[i][0] * way[1];
                std::vector<Piece> strip = std::move(rest);
                rest.clear();
                cut_out(a[0], a[1], from, 1.0, strip, rest);
                cut_out(b[0], b[1], to, -1.0, strip, rest);
                cut_out(-way[1], way[0], edge, 1.0, strip, rest);
                cut_out(-way[1], way[0], edge + p.width, -1.0, strip, rest);
                const double start = way[0] * p.line[i][0] + way[1] * p.line[i][1];
                for (const Piece &piece : strip) {
                    const auto r = reach(piece, way[0], way[1]);
                    for (double at = std::floor(r[0] - start); at < r[1] - start - kOn; at += 1.0) {
                        const Piece bit =
                            side(side(piece, way[0], way[1], start + at, 1.0), way[0], way[1], start + at + 1.0, -1.0);
                        if (bit.size() >= 3)
                            add(bit, 0, uv);
                    }
                }
                gone += way[2];
                continue;
            }
            Piece piece = whole;
            if (i != 0)
                piece = side(piece, a[0], a[1], from, 1.0);
            if (i + 1 != parts)
                piece = side(piece, b[0], b[1], to, -1.0);
            if (piece.size() >= 3)
                add(piece, 0, uv);
            gone += way[2];
        }
        if (p.kind == PavingKind::edge && !out.empty()) {
            const std::size_t strips = out.size();
            for (const Piece &piece : rest)
                add(piece, 0, [](const std::array<double, 2> &) { return std::array<double, 2>{}; });
            for (std::size_t i = strips; i < out.size(); ++i)
                out[i].laid = false;
        }
        return out;
    }
    for (int k = 0; k < kSides; ++k) {
        const double from = 2.0 * kPi * k / kSides, to = 2.0 * kPi * (k + 1) / kSides, mid = (from + to) / 2.0;
        Piece part = side(whole, -std::sin(from), std::cos(from), 0.0, 1.0);
        part = side(part, -std::sin(to), std::cos(to), 0.0, -1.0);
        if (part.size() < 3 || reach(part, std::cos(mid), std::sin(mid))[1] <= kOn)
            continue;
        const auto r = reach(part, std::cos(mid), std::sin(mid));
        for (int ring = std::max(0, static_cast<int>(std::floor(r[0] / p.across))); ring * p.across < r[1] - kOn;
             ++ring) {
            Piece piece = side(part, std::cos(mid), std::sin(mid), ring * p.across, 1.0);
            piece = side(piece, std::cos(mid), std::sin(mid), (ring + 1) * p.across, -1.0);
            if (piece.size() < 3)
                continue;
            // (whole pictures round the ring; every other ring started a third on, or their joints would make rays)
            const double round = std::max(1.0, std::round(2.0 * kPi * (ring + 0.5) * p.across / p.along));
            add(piece, 0, [&](const std::array<double, 2> &q) {
                const double angle = std::remainder(std::atan2(q[1], q[0]) - mid, 2.0 * kPi) + mid;
                return std::array<double, 2>{(std::cos(mid) * q[0] + std::sin(mid) * q[1]) / p.across,
                                             angle / (2.0 * kPi) * round + ring * 0.37};
            });
        }
    }
    return out;
}

} // namespace khdays::kh2_map
