// The KH2 camera against a room made from a KINGDOM HEARTS map (docs/KH2_MAPS.md, "Camera"): its line, as KH2 tests it,
// and KH1's camera sphere after it. Both meet a face in its true place and from its front alone; Days's wall cast
// (Coll_TestSweptSphereFace) reads a wall by x and z only, and met a leaning one where its plane crosses height 0.
#include "kh2_collision.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace khdays::kh2_collision {

namespace {
// Whether `q`, on the face's plane, lies in it (sub_1401902D0: whichever way the corners wind, on the same side of
// every edge), `slack` past an edge at most
bool in_face(const BodyFace &f, const double *q, double slack)
{
    int sign = 0;
    for (int c = 0; c < f.count; ++c) {
        const double *a = f.v[c], *b = f.v[(c + 1) % f.count];
        const double e[3]{b[0] - a[0], b[1] - a[1], b[2] - a[2]}, t[3]{q[0] - a[0], q[1] - a[1], q[2] - a[2]};
        const double x[3]{e[1] * t[2] - e[2] * t[1], e[2] * t[0] - e[0] * t[2], e[0] * t[1] - e[1] * t[0]};
        const double s = x[0] * f.n[0] + x[1] * f.n[1] + x[2] * f.n[2];
        const double least = slack * std::sqrt(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]) + 1e-9;
        const int now = s > least ? 1 : (s < -least ? -1 : 0);
        if (now != 0 && sign != 0 && now != sign)
            return false;
        sign = now != 0 ? now : sign;
    }
    return true;
}
} // namespace

std::optional<CameraHit> camera_line(const BodyRoom &room, const double from[3], const double motion[3],
                                     const std::function<bool(const BodyFace &)> &off)
{
    constexpr double slack = 0.001; // (the corners' rounding to 1/4096: no line between two joined faces)
    std::optional<CameraHit> best;
    double lo[3], hi[3];
    for (int k = 0; k < 3; ++k) {
        lo[k] = std::min(from[k], from[k] + motion[k]) - slack;
        hi[k] = std::max(from[k], from[k] + motion[k]) + slack;
    }
    for (const BodyFace &f : room.faces) {
        if (!camera_face(f.key) || f.lo[0] > hi[0] || f.hi[0] < lo[0] || f.lo[1] > hi[1] || f.hi[1] < lo[1] ||
            f.lo[2] > hi[2] || f.hi[2] < lo[2])
            continue;
        // (the game's own, a gate's, while up. In their true shape too: its floor cast takes a point 1/32 past an edge,
        // seen from above, so a sliver nearly on edge (nm room 7's by the bridge) was a wall right across the room)
        if (game_face(f.key) && (!off || off(f)))
            continue;
        const double along = motion[0] * f.n[0] + motion[1] * f.n[1] + motion[2] * f.n[2];
        const double before = from[0] * f.n[0] + from[1] * f.n[1] + from[2] * f.n[2] - f.d;
        if (along >= -1e-9 || before < 0.0 || before > -along)
            continue;
        const double at = before / -along;
        if (best && at >= best->fraction)
            continue;
        const double q[3]{from[0] + motion[0] * at, from[1] + motion[1] * at, from[2] + motion[2] * at};
        if (in_face(f, q, slack))
            best = CameraHit{at, &f};
    }
    return best;
}

bool camera_keep(const BodyRoom &room, double p[3], const std::function<bool(const BodyFace &)> &off)
{
    if (room.camera_reach <= 0.0)
        return false;
    const double r = room.camera_reach, tested = r - 0.008 * 0.01; // (KH1's r - 0.008: dword_1423527D0)
    const auto dot = [](const double *a, const double *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    bool any = false;
    std::vector<const BodyFace *> listed;
    for (int round = 0; round < 4; ++round) { // (sub_140196560: four rounds at most, until nothing moves)
        bool moved = false;
        listed.clear();
        for (const BodyFace &f : room.faces) {
            if (!camera_face(f.key) || p[0] < f.lo[0] - r || p[0] > f.hi[0] + r || p[1] < f.lo[1] - r ||
                p[1] > f.hi[1] + r || p[2] < f.lo[2] - r || p[2] > f.hi[2] + r)
                continue;
            if (game_face(f.key) && (!off || off(f)))
                continue; // (as its casts: al room 4's col_wall00, across both alcoves, held the eye while off)
            const double d = dot(p, f.n) - f.d;
            if (d < 0.0 || d > tested)
                continue; // (from its front alone: sub_140190080)
            const double foot[3]{p[0] - f.n[0] * d, p[1] - f.n[1] * d, p[2] - f.n[2] * d};
            if (in_face(f, foot, 0.0)) {
                for (int k = 0; k < 3; ++k)
                    p[k] = foot[k] + f.n[k] * r;
                moved = true;
            } else {
                listed.push_back(&f);
            }
        }
        for (const BodyFace *f : listed) { // (sub_14018FCA0: the nearest edge's foot, else corner, within r')
            double best = tested * tested, q[3]{};
            bool found = false;
            for (int c = 0; c < f->count; ++c) {
                const double *a = f->v[c], *b = f->v[(c + 1) % f->count];
                const double e[3]{b[0] - a[0], b[1] - a[1], b[2] - a[2]}, t[3]{p[0] - a[0], p[1] - a[1], p[2] - a[2]};
                const double ee = dot(e, e), s = ee > 0.0 ? std::clamp(dot(t, e) / ee, 0.0, 1.0) : 0.0;
                const double foot[3]{a[0] + e[0] * s, a[1] + e[1] * s, a[2] + e[2] * s};
                const double g[3]{p[0] - foot[0], p[1] - foot[1], p[2] - foot[2]}, gg = dot(g, g);
                if (gg < best && gg > 1e-12) {
                    best = gg;
                    std::copy(foot, foot + 3, q);
                    found = true;
                }
            }
            if (!found)
                continue;
            const double g = std::sqrt(best);
            for (int k = 0; k < 3; ++k)
                p[k] = q[k] + (p[k] - q[k]) / g * r;
            moved = true;
        }
        if (!moved)
            break;
        any = true;
    }
    return any;
}

} // namespace khdays::kh2_collision
