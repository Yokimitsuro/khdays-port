"""lay_fit.py: the `lay_ground` lines of al rooms 3 and 14 (their settings, after cave_fit.py's grid): KH1's
sand laid on Days's ground (its collision, dcn8.txt), and at FEET, where a cutscene stands or walks an actor over
that ground, on the actor's feet."""

from pathlib import Path
import numpy as np
from lib import MADE
import cave_fit as cf

REACH, FADE = 0.8, 6.0
WALKS = [
    (-16.5, -5),
    (-15.5, -13.5),
    (-13.5, -16),
    (-10.5, -17.5),
    (-8, -17),
    (-6.6, -13.5),
    (-4.5, -10.5),
    (-3.4, -7.2),
    (0, -6.2),
    (3.4, -7.2),
    (4.5, -10.5),
    (6.6, -13.5),
    (8, -17),
    (10.5, -17.5),
    (13, -15),
    (15.2, -9),
    (15.2, -2),
    (14, 4),
    (14, 12),
    (8, 16.5),
    (6.5, 17.5),
    (6.5, 27),
    (-6.5, 27),
    (-6.5, 17.5),
    (-9.5, 16),
    (-13, 11.5),
    (-15.8, 4),
]
# the pit under the sand drawn over it (KH1's groups 1 and 5): a little inside the cover's rim, which is laid
RIM = [
    (-0.18, 0.49),
    (2.26, 1.53),
    (3.15, 3.81),
    (2.26, 6.29),
    (-0.18, 7.09),
    (-2.62, 6.29),
    (-3.51, 3.81),
    (-2.62, 1.53),
]
# (the actor's path, feet's height at each end, how far out the sand is Days's again): EV_AL#50's Roxas walks out of
# the corridor at y -1.02, 0.05 over Days's own ground
FEET = [((5.95, 0.4), (4.95, 0.22), -1.003, 1.9)]


def clip(poly, a, b):
    """The side of a convex polygon (x y z) left of a -> b on the plan."""
    d = lambda p: (b[0] - a[0]) * (p[2] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])
    out = []
    for p, q in zip(poly, poly[1:] + poly[:1]):
        u, v = d(p), d(q)
        if u >= -1e-9:
            out.append(p)
        if (u > 1e-9 and v < -1e-9) or (u < -1e-9 and v > 1e-9):
            out.append(p + (q - p) * (u / (u - v)))
    return out


def turn(t):
    return (t[1][0] - t[0][0]) * (t[2][2] - t[0][2]) - (t[1][2] - t[0][2]) * (t[2][0] - t[0][0])


def fans(p):
    return [np.array([p[0], p[i], p[i + 1]]) for i in range(1, len(p) - 1) if abs(turn([p[0], p[i], p[i + 1]])) > 1e-4]


def sheet():
    F = []
    for l in open("dcn8.txt"):
        if not l.startswith("ground"):
            continue
        v = np.array(l.split("#")[0].split()[2:], float).reshape(-1, 3)
        if v[:, 1].min() > 1.9 and v[:, 2].max() < -6:
            continue  # the tiger's lip and what is behind its head
        F += fans(list(v))
    # past Days's own south end its slope's height kept on (its exit; the map's own again from there)
    a, b, c = np.array((-24.4102, 3.3828, 17.7305)), np.array((0, 1.627, 27.6875)), np.array((24.4102, 3.3828, 17.7305))
    d, e = np.array((-24.4102, 1.627, 45)), np.array((24.4102, 1.627, 45))
    F += [np.array(t) for t in ((a, b, d), (b, c, e), (b, e, d))]
    for A, B, y, r in FEET:
        A, B = np.array(A), np.array(B)
        u = (A - B) / np.linalg.norm(A - B)
        w0 = np.arctan2(u[1], u[0])
        ring = [A + r * np.array((np.cos(w0 + t), np.sin(w0 + t))) for t in np.linspace(-np.pi / 2, np.pi / 2, 4)] + [
            B + r * np.array((np.cos(w0 + t), np.sin(w0 + t))) for t in np.linspace(np.pi / 2, 3 * np.pi / 2, 4)
        ]
        out, rim = [], []
        for f in F:
            inside, pasts = list(f), []
            for p, q in zip(ring, ring[1:] + ring[:1]):
                pasts += fans(past) if len(past := clip(inside, q, p)) > 2 else []
                inside = clip(inside, p, q)
                if len(inside) < 3:
                    break
            met = len(inside) > 2 and fans(inside)
            out += pasts if met else [f]
            rim += inside if met else []
        hull = []  # what lies on the ring, in its order: its corners and where Days's creases cross it
        for k, (p, q) in enumerate(zip(ring, ring[1:] + ring[:1])):
            on = sorted(
                (round(float(np.dot(v[[0, 2]] - p, q - p) / np.dot(q - p, q - p)), 5), *v)
                for v in rim
                if abs((q - p)[0] * (v[2] - p[1]) - (q - p)[1] * (v[0] - p[0])) / np.linalg.norm(q - p) < 1e-6
            )
            hull += [np.array(v[1:]) for v in on if -1e-6 < v[0] < 1 - 1e-5]
        hull = [v for i, v in enumerate(hull) if np.linalg.norm(v - hull[i - 1]) > 1e-4]
        ends = [np.array((A[0], y, A[1])), np.array((B[0], y, B[1]))]
        near = [int(np.dot(v[[0, 2]] - (A + B) / 2, u) < 0) for v in hull]
        for i, v in enumerate(hull):
            q, n, m = hull[(i + 1) % len(hull)], near[i], near[(i + 1) % len(hull)]
            out.append(np.array((v, q, ends[n])))
            if n != m:
                out.append(np.array((ends[n], q, ends[m])))
        F = out
    P = np.array(WALKS)
    lo, hi = P.min(0) - FADE, P.max(0) + FADE
    return [
        f
        for f in F
        if f[:, 0].max() > lo[0] and f[:, 0].min() < hi[0] and f[:, 2].max() > lo[1] and f[:, 2].min() < hi[1]
    ]


def main():
    F = sheet()
    g = lambda q: f"{q:.3f}".rstrip("0").rstrip(".").replace("-0", "-0") if abs(q) > 5e-4 else "0"
    at = lambda p: f"{g(p[0] - cf.T[0])} {g(p[1] - cf.T[2])}"
    mid = np.mean(RIM, 0)
    pit = [tuple(mid + (np.array(p) - mid) * 0.97) for p in RIM]
    text = f"""# KH1's sand (its picture 17100, its ground kind) cut along the creases of Days's ground and put on it, its heights
# as drawn and stood on (tools/hd/kh1_rooms/al/lay_fit.py):
# where the player goes, KH1's own again {FADE:g} past there and under the tiger's
# head; the pit under the sand shut over it left. About the room's 5.5 0.3 the sand meets Roxas's feet (EV_AL#50).
lay_ground {REACH:g} {FADE:g} tex {TEX} walk {" ".join(map(at, WALKS))} bare {" ".join(map(at, cf.HEAD))} pit {" ".join(map(at, pit))}
""" + "".join(
        "lay_ground_face " + "  ".join(f"{g(v[0] - cf.T[0])} {g(v[1] - cf.T[1])} {g(v[2] - cf.T[2])}" for v in f) + "\n"
        for f in F
    )
    for name in (cf.MODEL, cf.COL):
        cf.write(name, Path(MADE, name + ".kh2map.txt").read_text(encoding="utf-8") + text)


TEX = 11
if __name__ == "__main__":
    main()
