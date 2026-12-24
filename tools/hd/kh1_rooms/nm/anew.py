"""anew.py: the ground, walls, rims and grass KH1's one bent mesh gave, made new on Days's outline (room 0's units): floors as
Days's, walls on its wall lines, grass in one piece with them, KH1's pictures at their own size, lit by the bent mesh's light
(base.txt). `build(room)` -> Geo, its lines for the settings."""

import numpy as np
import os
from drawn_vs import FL, GR, Q, grid
from lib import KEPT, NEW_LIGHT
from nm_fit import KP, KT, comp, raw
from heights import days_ground, ys
from scipy.spatial import Delaunay, cKDTree
from scipy import ndimage as nd
from scipy.interpolate import LinearNDInterpolator
import scipy.sparse as sp, scipy.sparse.linalg as sl
from collections import defaultdict

A = lambda v: np.array(v, float)


# ---- the light of the bent mesh (base.txt, drawn with it): per picture its corners and colours
def _base():
    V = []
    C = []
    N = []
    T = []
    for l in open("base.txt"):
        w = l.split()
        if len(w) < 32 or w[3] != "1" or int(w[1]) < 0:
            continue
        c = A(list(map(float, w[5:20]))).reshape(3, 5)[:, :3]
        k = A(list(map(float, w[20:32]))).reshape(3, 4)[:, :3]
        m = np.cross(c[1] - c[0], c[2] - c[0])
        L = np.linalg.norm(m)
        if L < 1e-6:
            continue
        V.append(c)
        C.append(k)
        N.append(m / L)
        T.append(int(w[1]))
    return A(V), A(C), A(N), np.array(T)


BV, BC, BN, BT = _base()


class Light:
    """the colour about a place: near corners of those pictures, weighed by how near"""

    def __init__(s, tex, up, sigma, k=24, scale=(1, 1, 1)):
        m = np.isin(BT, tex) & ((abs(BN[:, 1]) > 0.6) if up else (abs(BN[:, 1]) < 0.5))
        s.w = A(scale)
        V = BV[m].reshape(-1, 3)
        s.c = BC[m].reshape(-1, 3)
        # (a long face's middle and edges too: its corners alone stand far apart)
        F = BV[m]
        G = BC[m]
        e = [(F[:, i] + F[:, (i + 1) % 3]) / 2 for i in range(3)] + [F.mean(1)]
        g = [(G[:, i] + G[:, (i + 1) % 3]) / 2 for i in range(3)] + [G.mean(1)]
        s.t = cKDTree(np.vstack([V] + e) * s.w)
        s.c = np.vstack([s.c] + g)
        s.s = sigma
        s.k = k

    def at(s, P):
        d, i = s.t.query(A(P) * s.w, k=s.k)
        w = np.exp(-((d - d[:, :1]) ** 2) / (2 * s.s**2) - d * 0) + 1e-9
        return (s.c[i] * w[..., None]).sum(1) / w.sum(1)[:, None]


FLOORT = (8, 30, 43, 22, 19, 15, 46)
L_floor = Light(FLOORT, True, 0.7, scale=(1, 1.5, 1))
L_wall = Light((2, 4), False, 1.1, k=40, scale=(1, 0.8, 1))
L_grass = Light((1,), True, 1.5)
# the rims': KH1 has no such long low walls, and the colours of its short ones' corners (a lamp's white by a pink) stood side by side
L_rim = Light(FLOORT, True, 3.0, k=240)


def _kept():
    """the light of the settings already made, by place and picture spot: a corner that stays keeps its colour"""
    o = {}
    for f in (
        () if NEW_LIGHT else ("nm00_01_drawing.txt", "wd_nm#3/mdl/nm_01_1.kh2map.txt", "wd_nm#13/mdl/nm_00.kh2map.txt")
    ):
        for l in open(os.path.join(KEPT, "graphics/mi/wd", f), encoding="utf-8"):
            if l.startswith("add_points "):
                for q in l[11:].split("  "):
                    v = tuple(map(float, q.split()))
                    o.setdefault(v[:5], set()).add(v[5:])
    return o


_KEPT = _kept()
_TAKEN = {}


def kept(p, st, c):
    at = (round(p[0], 2), round(p[1], 3), round(p[2], 2), round(st[0], 3), round(st[1], 3))
    k = _KEPT.get(at)
    if not k:
        return c
    of = _TAKEN.setdefault(at, {})
    c = tuple(round(v, 2) for v in c[:3])
    if c not in of:
        of[c] = min(
            k - set(of.values()) or k, key=lambda q: sum(abs(a - b) for a, b in zip(q, c))
        )  # (two lights there: one each)
    return of[c]


class Geo:
    def __init__(s):
        s.P = []
        s.F = defaultdict(list)
        s.ix = {}

    def pt(s, p, st=(0, 0), c=(1, 1, 1)):
        c = kept(p, st, c)
        k = (
            round(p[0], 2),
            round(p[1], 3),
            round(p[2], 2),
            round(st[0], 3),
            round(st[1], 3),
            round(c[0], 2),
            round(c[1], 2),
            round(c[2], 2),
        )
        if k not in s.ix:
            s.ix[k] = len(s.P)
            s.P.append(k)
        return s.ix[k]

    def tri(s, key, a, b, c):
        if len({a, b, c}) == 3:
            s.F[key].append((a, b, c))

    def quad(s, tex, P, uv, C):
        """corners in order round it, clockwise as it is looked at (its front, KH1's pictures', then the other way round)"""
        i = [s.pt(p, t, c) for p, t, c in zip(P, uv, C)]
        s.tri(tex, i[0], i[2], i[1])
        s.tri(tex, i[0], i[3], i[2])

    def lines(s):
        g = lambda v: ("%.3f" % v).rstrip("0").rstrip(".") or "0"
        o = []
        g_ = lambda v: "0" if g(v) == "-0" else g(v)
        for i in range(0, len(s.P), 4):
            o.append("add_points " + "  ".join(" ".join(map(g_, p)) for p in s.P[i : i + 4]))
        for (t), f in s.F.items():
            h = "add_point_faces %d%s" % ((t[0], " paved") if isinstance(t, tuple) else (t, ""))
            for i in range(0, len(f), 9):
                o.append(h + " " + "  ".join("%d %d %d" % q for q in f[i : i + 9]))
        return o

    def dump(s):
        return A([p[:3] for p in s.P])


cw = lambda a, b, c: (
    (b[0] - a[0]) * (c[2] - a[2]) - (b[2] - a[2]) * (c[0] - a[0])
)  # >0: clockwise seen from above (x east, z south)


# ---- floors: Days's drawn floor, at its collision's height where the two are near
def floor_faces(room):
    G = days_ground(room)
    o = []
    for t in Q[FL]:
        if t[:, 1].max() > 5.2:
            continue
        o.append(t.copy())
    return np.array(o), G


def cells(t, size):
    """a triangle's polygons on a grid of the plan"""
    out = [[v for v in t]]
    for ax in (0, 2):
        nx = []
        for p in out:
            lo = min(v[ax] for v in p)
            hi = max(v[ax] for v in p)
            k = np.floor(lo / size + 1) * size
            while k < hi - 1e-4 and len(p) > 2:
                if k > lo + 1e-4:
                    a, b = [], []
                    for i in range(len(p)):
                        u, w = p[i], p[(i + 1) % len(p)]
                        (a if u[ax] <= k else b).append(u)
                        if (u[ax] - k) * (w[ax] - k) < -1e-12:
                            c = u + (w - u) * ((k - u[ax]) / (w[ax] - u[ax]))
                            a.append(c)
                            b.append(c)
                        elif u[ax] == k and w[ax] > k:
                            b.append(u)
                        elif w[ax] == k and u[ax] > k:
                            pass
                    if len(a) > 2:
                        nx.append(a)
                    p = b
                k += size
            if len(p) > 2:
                nx.append(p)
        out = nx
    return out


def in_poly(x, z, P):
    P = A(P)
    o = False
    j = len(P) - 1
    for i in range(len(P)):
        if (P[i, 1] > z) != (P[j, 1] > z) and x < (P[j, 0] - P[i, 0]) * (z - P[i, 1]) / (P[j, 1] - P[i, 1]) + P[i, 0]:
            o = not o
        j = i
    return o


# ---- the outline: Days's walls (its front faces' feet) as lines (x z foot top), the top its stones' (its picture's spikes taken off)
B = lambda y0, y1: y0 + 0.77 * (y1 - y0)
WALL = {  # name: (its line, the side its front is on seen along it: 1 right (z down, x east), -1 left, thickness, both sides seen, spikes)
    "west": (
        [
            (-21.76, -24.29, 2.54, B(2.54, 9.39)),
            (-27.76, -15.05, 2.39, B(2.39, 11.85)),
            (-28.40, 2.36, 1.46, B(1.46, 14.12)),
            (-16.70, 23.14, 1.02, B(1.02, 13.47)),
            (-2.69, 20.2, 1.02, B(1.02, 12.5)),
            (12.7, 16.98, 1.02, B(1.02, 11.33)),
        ],
        -1,
        0.9,
        False,
        True,
    ),
    "door w": (
        [(-33.81, -26.01, 2.61, B(2.61, 10.22)), (-8.21, -22.14, 2.88, 7.28), (-5.78, -23.63, 2.86, 7.28)],
        1,
        0.5,
        True,
        True,
    ),
    # over the doorway between them, as KH1's: its lintel from the opening's top (KH1's 3.44 over the door's foot; the door's
    # foot DOOR_FOOT, put by gen.py) to the walls' top, its underside drawn (the user, 2026-12-21)
    "door top": ([(-5.78, -23.63, None, 7.28), (-4.09, -24.66, None, 7.27)], 1, 0.5, True, True),
    "door e": (
        [(-4.09, -24.66, 2.82, 7.27), (-0.34, -26.96, 2.73, 7.25), (11.35, -27.28, 2.27, 7.1)],
        1,
        0.5,
        True,
        True,
    ),
    "gate e": ([(15.80, -27.16, 2.16, 7.15), (25.14, -24.16, 1.63, 6.95)], 1, 0.5, True, True),
    "lane w": ([(24.28, -44.9, 1.89, 7.7), (25.66, -21.2, 1.63, 6.95)], -1, 0.5, True, True),
    "lane e": (
        [
            (32.48, -44.9, 1.66, B(1.66, 9.5)),
            (35.86, -8.02, 1.40, B(1.4, 8.09)),
            (28.93, 6.77, 0.96, B(0.96, 7.52)),
            (18.2, 10.35, 1.08, B(1.08, 8.4)),
        ],
        1,
        0.6,
        True,
        True,
    ),
    "grave n": (
        [
            (-30.5, -32.75, 3.15, B(3.15, 8.9)),
            (-20.96, -33.09, 1.66, B(1.66, 8.44)),
            (-5.18, -41.98, 2.86, B(2.86, 8.6)),
            (24.6, -44.32, 2.61, B(2.61, 9.48)),
        ],
        1,
        0.7,
        True,
        True,
    ),
    "cross": ([(-5.18, -41.98, 2.86, 7.3), (-0.53, -27.1, 2.73, 7.27)], 1, 0.5, True, True),
    "path n": ([(65.1, -9.35, 1.30, 5.0), (29.97, 10.83, 1.52, 5.15), (18.6, 11.02, 1.35, 5.5)], -1, 1.0, True, True),
    "path s": (
        [(12.6, 17.81, 1.33, 6.0), (29.84, 17.67, 1.3, 5.3), (56.25, 7.06, 1.29, 4.95), (71.16, 1.08, 1.27, 4.75)],
        -1,
        1.0,
        True,
        True,
    ),
}
# rims (line x z foot top), their front on the right hand along the line as it is seen from the low side
RIM_ = [
    [
        (-13.55, -6.19, 3.02, 3.02),
        (-9.72, -1.94, -0.98, 1.88),
        (-8.2, 4.66, -0.78, 1.16),
        (-1.44, 9.42, -0.58, 1.05),
        (7.31, 9.42, 1.02, 1.02),
    ][::-1],
    [(-5.34, -9.885, 1.02, 1.02), (-3.38, -7.77, -0.98, 1.02)],
    [(-5.34, -9.885, 1.02, 1.02), (-7.3, -12.0, 1.02, 3.02)],  # (beside the west steps)
    [(-3.38, -7.77, -0.98, 1.02), (2.94, -12.53, -0.39, 0.91)],
    [(2.94, -12.53, -0.39, 0.91), (6.06, -11.86, -0.19, 0.86), (5.42, -9.0, -0.27, -0.27)],
    [(8.33, -8.31, -0.11, -0.11), (9.06, -11.22, 0, 0.81), (13.48, -5.48, 0.11, 0.91), (13.48, 3.25, 1.25, 1.25)],
    [
        (-7.3, -12.0, 1.02, 3.02),
        (2.11, -19.73, 1.28, 2.78),
        (13.09, -19.5, 1.31, 2.34),
        (20.12, -8.8, 1.33, 1.72),
        (13.48, 3.25, 1.25, 1.25),
    ],
]
BRICK = {2: (5.2, 4.6), 4: (5.2, 5.0)}


def face(g, light, pts, n, tex, top=None, step=2.0, lo=0.12, dark=1.0, s0=0.0, hole=None):
    """an upright face along pts [(x,z,foot,top)] looking to n's side (+1: its front on the right of the line, z down x east);
    its picture level, hung from `top` or each place's own foot grid, `lo` under its foot; `hole` (breach.py) cut from it"""
    W, H = BRICK[tex] if tex in BRICK else (4, 4)
    s = s0
    pts = [A(p) for p in pts]
    base = max(p[3] for p in pts) if top is None else top
    for si, (a, b) in enumerate(zip(pts, pts[1:])):
        L = np.hypot(*(b - a)[:2])
        k = max(1, int(np.ceil(L / step)))
        skip = []
        for i in range(k):
            p, q = a + (b - a) * i / k, a + (b - a) * (i + 1) / k
            u, v = (s + L * i / k) / W, (s + L * (i + 1) / k) / W
            if (
                hole is not None
                and s <= hole[0][:, 0].min()
                and s + L >= hole[0][:, 0].max()
                and s + L * (i + 1) / k > hole[0][:, 0].min() - 0.05
                and s + L * i / k < hole[0][:, 0].max() + 0.05
            ):
                skip.append(i)
                continue
            hp, hq = p[3] - p[2] + lo, q[3] - q[2] + lo
            m = max(1, int(np.ceil(max(hp, hq) / 2.4)))
            for j in range(m):
                y = lambda w, f: w[3] - (w[3] - w[2] + lo) * f
                c = [
                    (p[0], y(p, j / m), p[1]),
                    (q[0], y(q, j / m), q[1]),
                    (q[0], y(q, (j + 1) / m), q[1]),
                    (p[0], y(p, (j + 1) / m), p[1]),
                ]
                uv = [
                    (u, (base - c[0][1]) / H),
                    (v, (base - c[1][1]) / H),
                    (v, (base - c[2][1]) / H),
                    (u, (base - c[3][1]) / H),
                ]
                C = light.at(c) * dark
                if n < 0:
                    c = [c[1], c[0], c[3], c[2]]
                    uv = [uv[1], uv[0], uv[3], uv[2]]
                    C = C[[1, 0, 3, 2]]
                g.quad(tex, c, uv, C)
        if skip:
            broken(g, light, a, b, s, L, skip[0] / k, (skip[-1] + 1) / k, hole, base, W, H, lo, dark, n, tex)
        s += L


def broken(g, light, a, b, s, L, f0, f1, hole, base, W, H, lo, dark, n, tex):
    """the columns f0..f1 of a face's segment a-b with breach.py's hole cut out, and the hole's broken sides back to
    the patch behind it (both ways round: seen through the hole from either hand)"""
    import breach

    Hh, dep, _ = hole
    F = np.linspace(f0, f1, int(round((f1 - f0) * 50)) + 1)
    outer = [(s + L * f, a[2] + (b[2] - a[2]) * f - lo) for f in F] + [
        (s + L * f, a[3] + (b[3] - a[3]) * f) for f in F[::-1]
    ]
    P2, T2 = breach.cut(outer, Hh)
    d = (b - a)[:2] / L
    m = A((d[1], -d[0])) * (1 if n < 0 else -1)  # (the front's normal)
    at = lambda S, Y: A((a[0] + d[0] * (S - s), Y, a[1] + d[1] * (S - s)))
    c = [at(s, 1), at(s + 1, 1), at(s + 1, 0), at(s, 0)]
    if n < 0:
        c = [c[1], c[0], c[3], c[2]]
    ref = np.cross(c[2] - c[0], c[1] - c[0])  # (the turn Geo.quad stores this face's triangles in)
    for t in T2:
        c = [at(*P2[j]) for j in t]
        uv = [(P2[j][0] / W, (base - P2[j][1]) / H) for j in t]
        C = light.at(c) * dark
        i = [g.pt(p, u, cc) for p, u, cc in zip(c, uv, C)]
        if np.cross(c[1] - c[0], c[2] - c[0]) @ ref < 0:
            i = [i[0], i[2], i[1]]
        g.tri(tex, *i)
    turn = -1.0 if 0.5 * np.sum(Hh[:, 0] * np.roll(Hh[:, 1], -1) - np.roll(Hh[:, 0], -1) * Hh[:, 1]) > 0 else 1.0
    for j in range(len(Hh)):
        p, q = Hh[j], Hh[(j + 1) % len(Hh)]
        l = np.hypot(*(q - p))
        fp, fq = at(*p), at(*q)
        bp = fp + A((m[0], 0, m[1])) * (dep(*p) - 0.03)
        bq = fq + A((m[0], 0, m[1])) * (dep(*q) - 0.03)
        c = [fp, fq, bq, bp]
        t = (q - p) / max(l, 1e-9)
        i = A((t[1], -t[0])) * turn  # (into the hole, along the front)
        # the front's own picture, unfolded over the edge: as deep in it as the side is (carried along the wall alone, a
        # level side had one row of it drawn out over its whole depth: the user, 2026-12-21)
        at_ = lambda v, k: ((v[0] + i[0] * k) / W, (base - v[1] - i[1] * k) / H)
        uv = [at_(p, 0), at_(q, 0), at_(q, abs(dep(*q))), at_(p, abs(dep(*p)))]
        C = light.at(c) * dark * 0.8
        g.quad(tex, c, uv, C)
        g.quad(tex, c[::-1], uv[::-1], C[::-1])


def offset(pts, d):
    """the line beside pts, d to its left hand (seen from above, z down), its corners mitred"""
    P = A(pts)[:, :2]
    o = []
    for i in range(len(P)):
        u = P[i] - P[i - 1] if i else P[1] - P[0]
        v = P[i + 1] - P[i] if i < len(P) - 1 else P[i] - P[i - 1]
        u = u / np.linalg.norm(u)
        v = v / np.linalg.norm(v)
        n = u + v
        n = n / np.linalg.norm(n)
        m = A((n[1], -n[0]))
        c = max(0.45, n @ u)
        o.append(P[i] + m * d / c)
    return A(o)


def wall(g, name):
    pts, side, th, both, spike = WALL[name]
    tex = 4 if name in ("lane e", "path s", "grave n") else 2
    if name == "door top":
        pts = [(x, z, DOOR_FOOT + 3.44, t) for x, z, _, t in pts]
    P = A(pts)
    far = offset(pts, th * side)  # (the front on the right: its back to the left)
    R = np.hstack([far, P[:, 2:]])
    # an uneven top, as KH1's: a little up and down along it, the same for both faces
    hole = None
    if name == "west":  # (its broken stretch behind the three pumpkin stalks, as KH1's: breach.py)
        import breach

        hole = (*breach.opening(pts), breach.SEG)
        pts = breach.raised(pts)
        P = A(pts)
        far = offset(pts, th * side)
        R = np.hstack([far, P[:, 2:]])
    face(g, L_wall, P, side, tex, hole=hole)
    if both:
        face(g, L_wall, R, -side, tex)
    L = 0
    for i in range(len(P) - 1):  # the cap
        a, b, c, d = P[i], P[i + 1], R[i + 1], R[i]
        l = np.hypot(*(b - a)[:2])
        k = max(1, int(np.ceil(l / 2)))
        for j in range(k):
            f0, f1 = j / k, (j + 1) / k
            q = [a + (b - a) * f0, a + (b - a) * f1, d + (c - d) * f1, d + (c - d) * f0]
            C = [(v[0], v[3], v[1]) for v in q]
            u0, u1 = (L + l * f0) / 5.2, (L + l * f1) / 5.2
            w = th / 4.6
            col = np.clip(L_wall.at(C) * 1.25 + 0.03, 0, 1)
            uv = [(u0, 0.30), (u1, 0.30), (u1, 0.30 - w), (u0, 0.30 - w)]
            if cw(C[0], C[1], C[2]) < 0:
                C, uv, col = C[::-1], uv[::-1], col[::-1]
            g.quad(tex, C, uv, col)
        L += l
    for e, r, s in ((P[0], R[0], side), (P[-1], R[-1], -side)):  # its ends
        face(g, L_wall, [r, e] if s > 0 else [e, r], 1, tex)
    if name == "door top":  # (its underside, seen from below)
        C = [(v[0], v[2], v[1]) for v in (P[0], P[1], R[1], R[0])]
        uv = [(0, 0.3), (1.98 / 5.2, 0.3), (1.98 / 5.2, 0.3 - th / 4.6), (0, 0.3 - th / 4.6)]
        col = np.clip(L_wall.at(C) * 0.8, 0, 1)
        if cw(C[0], C[1], C[2]) > 0:
            C, uv, col = C[::-1], uv[::-1], col[::-1]
        g.quad(tex, C, uv, col)
    if spike:
        spikes(g, (P[:, :2] + R[:, :2]) / 2, P[:, 3])


DOOR_FOOT = 2.86


def spikes(g, line, top, W=1.93, H=1.45, col=(0.31, 0.28, 0.35)):
    """KH1's spikes (picture 29, its stones' width and height its own) along a wall's top, both sides: one run of
    pictures along the whole line, cut where it bends (a short slope keeps its pictures' width, not one squeezed)"""
    line = A(line)
    top = A(top)
    S = np.r_[0, np.cumsum(np.hypot(*np.diff(line, axis=0).T))]
    n = max(1, round(S[-1] / W))
    w = S[-1] / n
    cuts = np.unique(np.r_[np.arange(n + 1) * w, S])
    C = [A(col)] * 4
    at = lambda v: (np.interp(v, S, line[:, 0]), np.interp(v, S, top), np.interp(v, S, line[:, 1]))
    for u0, u1 in zip(cuts, cuts[1:]):
        if u1 - u0 < 1e-4:
            continue
        (px, y0, pz), (qx, y1, qz) = at(u0), at(u1)
        k = np.floor((u0 + u1) / 2 / w)
        f0, f1 = u0 / w - k, u1 / w - k
        c = [(px, y0 + H - 0.06, pz), (qx, y1 + H - 0.06, qz), (qx, y1 - 0.06, qz), (px, y0 - 0.06, pz)]
        uv = [(f0, 0.03), (f1, 0.03), (f1, 1), (f0, 1)]
        g.quad(29, c, uv, C)
        g.quad(29, [c[1], c[0], c[3], c[2]], [uv[1], uv[0], uv[3], uv[2]], C)


def rims(g):
    G = days_ground(0)
    for k, r in enumerate(RIM_):
        if k == 2:
            continue  # (beside the west steps' upper half: extra.steps draws that side under its treads; this one's
        # top ran along Days's ramp and stood out of them, a slope over the steps: the user, 2026-12-21)
        # the low side is on the right hand; its top as the floor behind it
        A(r)[:, :2]
        b = offset(r, 0.6)
        r = [(x, z, f, level_at(G, (x, y, z), (q[0], y, q[1]))) for (x, z, f, y), q in zip(r, b)]
        face(g, L_rim, r, 1, 4, step=1.5, dark=1.12)
        # a strip of the same paving just under the floor's edge: no hairline between the two
        b = offset(r, 0.2)
        T = [A((x, y - 0.02, z)) for x, z, _, y in r]
        I = [A((q[0], y - 0.02, q[1])) for (_, _, _, y), q in zip(r, b)]
        for i in range(len(r) - 1):
            put_floor(g, A([T[i], T[i + 1], I[i + 1]]), (8, True))
            put_floor(g, A([T[i], I[i + 1], I[i]]), (8, True))


# ---- grass: one field outside the walls, and the banks inside them
OUT = [
    (31.6, -51.0),
    (31.6, -45.0),
    (32.8, -45.0),
    (36.15, -8.0),
    (29.2, 7.1),
    (18.6, 10.65),
    (29.7, 10.4),
    (64.6, -9.6),
    (65.3, -9.5),
    (65.5, -12.0),
    (69.2, -16.9),
    (76.3, -20.6),
    (84.5, -17.0),
    (87.9, -9.3),
    (85.3, 0.8),
    (71.0, 1.65),
    (56.4, 7.5),
    (30.0, 18.1),
    (12.6, 18.2),
    (-2.6, 20.65),
    (-16.95, 23.6),
    (-28.85, 2.5),
    (-28.2, -15.2),
    (-22.1, -24.6),
    (-20.4, -24.4),
    (-20.3, -27.3),
    (-22.1, -33.2),
    (-20.8, -33.45),
    (-5.0, -42.35),
    (24.4, -44.7),
    (25.2, -45.0),
    (25.2, -51.0),
]
COURT = [
    (65.3, -9.5),
    (65.5, -12.0),
    (69.2, -16.9),
    (76.3, -20.6),
    (84.5, -17.0),
    (87.9, -9.3),
    (85.3, 0.8),
    (71.0, 1.65),
]
MOUND = [
    (-13.9, -37.3),
    (-2.2, -26.3),
    (-0.5, -27.3),
    (3.5, -27.6),
    (4.7, -27.5),
    (5.3, -36.9),
    (14.3, -39.6),
    (20.2, -32.8),
    (21.8, -25.5),
    (25.2, -24.4),
    (25.6, -22.4),
    (26.3, -25.4),
    (25.75, -35.6),
    (26.3, -45.0),
    (24.4, -44.7),
    (-5.0, -42.35),
]
LANE = [(28.6, -14.3), (31.9, -21.6), (31.2, -35.7), (28.0, -45.0), (32.8, -45.0), (35.75, -13.0)]
# heights the field goes through: behind the walls, the court's crest (Days's), the mound west of the graveyard
CTRL = [
    (-31.4, -10.4, 3.2),
    (-29, -29.8, 7.0),
    (-20.5, -27.3, 2.93),
    (-22.3, -33.2, 2.66),
    (-20.6, -24.5, 2.95),
    (-24.5, -25.6, 4.5),
    (-23.7, -39.2, 3.4),
    (-20.8, -34.5, 3.0),
    (-26.5, -33.5, 5.4),
    (72.3, 4.6, 6.6),
    (87.4, 3.3, 6.6),
    (91.5, -9.4, 6.6),
    (86.8, -19.2, 4.9),
    (75.8, -23.5, 5.35),
    (66.3, -18, 5.9),
    (62.6, -12.6, 5.2),
    (80, 3.0, 6.2),
    (90.2, -3, 6.6),
    (89.6, -14.5, 5.7),
    (81.2, -21.5, 5.1),
    (70.8, -21, 5.6),
    (32, -45.6, 5.35),
    (32, -51, 5.45),
    (25, -51, 5.45),
    (28.4, -51.5, 5.45),
    (28, -54, 5.5),
    (24.6, -45.6, 5.35),
]
# behind a wall: its line on the outline, the grass at it, then 4 units on (under the wall's top, so that it never shows through)
BACK = [
    ([(-22.4, -25.2), (-28.4, -15.3), (-28.85, 2.5), (-16.95, 23.6), (-2.6, 20.65), (12.0, 18.3)], 3.6, 4.4),
    ([(15.5, 18.25), (30, 18.1), (56.4, 7.5), (70.6, 2.0)], 3.75, 6.3),
    ([(61.2, -7.9), (29.8, 10.2)], 3.9, 5.5),
    ([(19.4, 10.5), (28.6, 7.4)], 4.0, 4.4),
    ([(29.4, 6.7), (36.1, -8.0), (32.9, -44.6)], 4.3, 5.3),
    ([(24.2, -44.75), (-5.0, -42.4), (-19, -34.4)], 3.9, 4.9),
]


def back_points():
    o = []
    for line, y0, y1 in BACK:
        for a, b in zip(line, line[1:]):
            a, b = A(a), A(b)
            L = np.hypot(*(b - a))
            u = (b - a) / L
            n = A((-u[1], u[0]))
            m = (a + b) / 2
            if in_poly(*(m + n * 0.6), OUT):
                n = -n
            for t in np.linspace(0.04, 0.96, max(2, int(L / 3))):
                for d, y in ((0, y0), (1.0, y0), (2.2, y0 + (y1 - y0) * 0.35), (4.5, y1)):
                    p = a + (b - a) * t + n * d
                    if d == 0 or (not in_poly(*p, OUT) and seg_dist([p], OUT)[0] > d * 0.8):
                        o.append((*p, y))
    return o


def seg_dist(P, poly, closed=True):
    P = A(P)
    Z = A(poly)
    E = list(zip(Z, np.roll(Z, -1, 0))) if closed else list(zip(Z, Z[1:]))
    o = np.full(len(P), 1e9)
    for a, b in E:
        d = b - a
        t = np.clip(((P - a) @ d) / max(d @ d, 1e-9), 0, 1)
        o = np.minimum(o, np.hypot(*(P - a - t[:, None] * d).T))
    return o


def inside_many(P, poly):
    P = A(P)
    Z = A(poly)
    o = np.zeros(len(P), bool)
    j = len(Z) - 1
    for i in range(len(Z)):
        with np.errstate(divide="ignore", invalid="ignore"):
            o ^= ((Z[i, 1] > P[:, 1]) != (Z[j, 1] > P[:, 1])) & (
                P[:, 0] < (Z[j, 0] - Z[i, 0]) * (P[:, 1] - Z[i, 1]) / (Z[j, 1] - Z[i, 1]) + Z[i, 0]
            )
        j = i
    return o


class Field:
    """a height over the plan, on a raster"""

    S = 2

    def __init__(s, fn, box, sm):
        x0, z0, x1, z1 = box
        s.o = A((x0, z0))
        X, Z = np.meshgrid(np.arange(x0, x1 + 0.01, 1 / s.S), np.arange(z0, z1 + 0.01, 1 / s.S))
        s.r = nd.gaussian_filter(fn(X, Z), sm * s.S)

    def at(s, x, z):
        return nd.map_coordinates(s.r, [(A(z) - s.o[1]) * s.S, (A(x) - s.o[0]) * s.S], order=1, mode="nearest")


_G1 = BV[(BT == 1) & (abs(BN[:, 1]) > 0.25)]
HULL = _G1.reshape(-1, 3)[:, [0, 2]]
BOX = (np.floor(HULL[:, 0].min()), np.floor(HULL[:, 1].min()), np.ceil(HULL[:, 0].max()), np.ceil(HULL[:, 1].max()))


def _outer():
    g = grid(_G1, BOX[0], BOX[1], BOX[2], BOX[3], 1)
    zz, xx = np.mgrid[0 : g.shape[0] : 3, 0 : g.shape[1] : 3]
    p = np.stack([xx.ravel() + BOX[0] + 0.5, zz.ravel() + BOX[1] + 0.5], -1)
    y = g[::3, ::3].ravel()
    k = ~np.isnan(y) & ~inside_many(p, OUT) & (seg_dist(p, OUT) > 11)
    C = A(CTRL + back_points())
    rim = []
    for a, b in zip(COURT, COURT[1:]):
        for f in np.linspace(0, 1, 9):
            rim.append((*(A(a) + (A(b) - a) * f), 1.25))
    # (inside the outline the field is nobody's: it only has to be smooth there)
    V = np.vstack([C[:, :2], A(rim)[:, :2], p[k]])
    H = np.concatenate([C[:, 2], A(rim)[:, 2], y[k]])
    L = LinearNDInterpolator(V, H)
    near = cKDTree(V)

    def fn(X, Z):
        v = L(X, Z)
        m = np.isnan(v)
        v[m] = H[near.query(np.stack([X[m], Z[m]], -1))[1]]
        return v

    return Field(fn, BOX, 0.6)


def _inner(tri, box):
    T = Q[GR]
    T = T[[i for i, t in enumerate(T) if abs(t[:, 0]).max() < 60 and t[:, 0].min() > -34]]

    def fn(X, Z):
        g = grid(T, box[0] - 1, box[1] - 1, box[2] + 1, box[3] + 1, 8)
        ix = ((X - box[0] + 1) * 8).astype(int).clip(0, g.shape[1] - 1)
        iz = ((Z - box[1] + 1) * 8).astype(int).clip(0, g.shape[0] - 1)
        v = g[iz, ix]
        m = np.isnan(v)
        v[m] = v[~m][cKDTree(np.stack([X[~m], Z[~m]], -1)).query(np.stack([X[m], Z[m]], -1))[1]]
        return v

    return Field(fn, box, 0.45)


F_out = _outer()
F_in = _inner(None, (-20, -46, 37, -12))


def spread(poly, outside, steps):
    """places over a region: its edge at `steps[0]`, then coarser away from it: [(distance, spacing)]"""
    Z = A(poly)
    P = []
    for a, b in zip(Z, np.roll(Z, -1, 0)):
        k = max(1, int(np.ceil(np.hypot(*(b - a)) / 1.3)))
        P += [a + (b - a) * i / k for i in range(k)]
    n = len(P)
    lo = 0
    for d, s in steps:
        if outside:
            x0, z0, x1, z1 = BOX
        else:
            x0, z0 = Z.min(0)
            x1, z1 = Z.max(0)
        h = s * 0.866
        R = [
            (x0 + (i + 0.5 * (j % 2)) * s, z0 + j * h)
            for j in range(int((z1 - z0) / h) + 1)
            for i in range(int((x1 - x0) / s) + 1)
        ]
        R = A(R)
        m = inside_many(R, poly) != outside
        D = seg_dist(R, poly)
        R = R[m & (D > max(lo, 0.62 * steps[0][1])) & (D <= d)]
        if len(P) > n and len(R):
            R = R[cKDTree(A(P)).query(R)[0] > 0.6 * s]
        P += list(R)
        lo = d
    return A(P), n


def lscm(P, F):
    """places on a picture for a surface, its angles kept (least squares conformal)"""
    n = len(P)
    I = []
    J = []
    D = []
    r = 0
    for a, b, c in F:
        p, q, s = P[a], P[b], P[c]
        x = (q - p) / np.linalg.norm(q - p)
        N = np.cross(q - p, s - p)
        ar = np.linalg.norm(N)
        y = np.cross(N / ar, x)
        X = [0, np.linalg.norm(q - p), (s - p) @ x]
        Y = [0, 0, (s - p) @ y]
        w = 1 / np.sqrt(ar)
        W = [(X[2] - X[1], Y[2] - Y[1]), (X[0] - X[2], Y[0] - Y[2]), (X[1] - X[0], Y[1] - Y[0])]
        for k, v in enumerate((a, b, c)):
            wr, wi = W[k][0] * w, W[k][1] * w
            I += [r, r, r + 1, r + 1]
            J += [v, v + n, v, v + n]
            D += [wr, -wi, wi, wr]
        r += 2
    M_ = sp.csr_matrix((D, (I, J)), shape=(r, 2 * n))
    i0 = int(np.argmin(P[:, 0] + P[:, 2]))
    i1 = int(np.argmax(P[:, 0] + P[:, 2]))
    pin = [i0, i1, i0 + n, i1 + n]
    val = A([P[i0, 0], P[i1, 0], P[i0, 2], P[i1, 2]])
    free = np.setdiff1d(np.arange(2 * n), pin)
    x = np.zeros(2 * n)
    x[pin] = val
    b = -M_[:, pin] @ val
    K = M_[:, free]
    x[free] = sl.spsolve((K.T @ K).tocsc(), K.T @ b)
    return np.stack([x[:n], x[n:]], -1)


GRASS = 7.5
RING_C = A((30.0, -15.0))


def ring():
    """the horizon: a smooth loop about KH1's ring of flat trees as the mesh bends it, [(x z)] each `STEP` or so, and the
    grass's height along it. KH1's trees stand at its grass's end; ours ended in 9 m saw teeth (the user, 2026-12-21)"""
    if "r" in _RING:
        return _RING["r"]
    q = np.unique(BV[BT == 44].reshape(-1, 3)[:, [0, 2]].round(2), axis=0)
    a = np.arctan2(q[:, 1] - RING_C[1], q[:, 0] - RING_C[0])
    r = np.hypot(*(q - RING_C).T)
    M = lambda t: np.stack([np.ones_like(t)] + [f(k * t) for k in range(1, 4) for f in (np.cos, np.sin)], -1)
    co = np.linalg.lstsq(M(a), r, rcond=None)[0]
    t = np.linspace(0, 2 * np.pi, 4001)
    R = (M(t) @ co)[:, None] * np.stack([np.cos(t), np.sin(t)], -1) + RING_C
    S = np.r_[0, np.cumsum(np.hypot(*np.diff(R, axis=0).T))]
    n = 2 * round(S[-1] / 12)
    s = np.arange(n) * S[-1] / n
    P = np.stack([np.interp(s, S, R[:, i]) for i in (0, 1)], -1)  # (two a tree picture, 12 wide)
    y = nd.gaussian_filter1d(F_out.at(P[:, 0], P[:, 1]), 3, mode="wrap")
    _RING["r"] = (P, y)
    return P, y


_RING = {}


def beyond(P, d):
    """the loop d further out"""
    u = P - RING_C
    return P + u / np.linalg.norm(u, axis=1)[:, None] * d


def horizon(g):
    """KH1's flat trees (picture 44, a row of them, its two ends joining) on the loop: one whole picture each 12, 4.5 high,
    their feet .5 in the grass, seen from inside; its own colours"""
    P, y = ring()
    n = len(P)
    C = [A((0.25, 0.23, 0.34))] * 4
    for i in range(n):
        j = (i + 1) % n
        a, b = P[i], P[j]
        u = 0.5 * (i % 2)
        g.quad(
            44,
            [(a[0], y[i] + 4.0, a[1]), (b[0], y[j] + 4.0, b[1]), (b[0], y[j] - 0.5, b[1]), (a[0], y[i] - 0.5, a[1])],
            [(u, 0.008), (u + 0.5, 0.008), (u + 0.5, 1), (u, 1)],
            C,
        )


def grass(g, poly, outside, field, steps, foot=None):
    P, n = spread(poly, outside, steps)
    if outside:  # (to the loop of trees, and 3 on)
        L, Ly = ring()
        E = beyond(L, 3)
        k = inside_many(P, L) & (seg_dist(P, L) > 4)
        P = np.vstack([P[k], L, E])
    T = Delaunay(P).simplices
    c = P[T].mean(1)
    k = inside_many(c, poly) != outside
    if outside:
        k &= inside_many(c, E)

    T = T[k]
    a = P[T]
    ar = (a[:, 1, 0] - a[:, 0, 0]) * (a[:, 2, 1] - a[:, 0, 1]) - (a[:, 1, 1] - a[:, 0, 1]) * (a[:, 2, 0] - a[:, 0, 0])
    T = T[abs(ar) > 0.02]
    ar = ar[abs(ar) > 0.02]
    T = np.where((ar < 0)[:, None], T, T[:, [0, 2, 1]])
    y = field.at(P[:, 0], P[:, 1])
    if outside:  # (its height at the loop smoothed along it, and the last 30 on the way there brought to that)
        d, i = cKDTree(L).query(P)
        w = np.clip(1 - d / 30, 0, 1)
        y = y + w * (Ly[i] - F_out.at(L[i, 0], L[i, 1]))
        m = np.arange(len(P))
        y[-2 * len(L) : -len(L)] = Ly
        y[-len(L) :] = Ly - 0.6
    V = np.stack([P[:, 0], y, P[:, 1]], -1)
    if foot is not None:
        V[:, 1] = foot(P, V[:, 1])
    used = np.unique(T)
    m = -np.ones(len(P), int)
    m[used] = np.arange(len(used))
    V = V[used]
    T = m[T]
    uv = lscm(V, T)
    e = lambda X: np.linalg.norm(
        np.cross(
            np.pad(X[T[:, 1]] - X[T[:, 0]], ((0, 0), (0, 3 - X.shape[1]))),
            np.pad(X[T[:, 2]] - X[T[:, 0]], ((0, 0), (0, 3 - X.shape[1]))),
        ),
        axis=1,
    )
    r = np.sqrt(e(V) / np.maximum(e(uv), 1e-12))
    q = np.median(r)
    uv = uv * q / GRASS
    r = r / q
    print("grass", len(T), "its picture against its size, percentiles", np.percentile(r, [1, 10, 50, 90, 99]).round(2))
    C = L_grass.at(V)
    i = [g.pt(p, t, c) for p, t, c in zip(V, uv, C)]
    for t in T:
        g.tri(1, i[t[0]], i[t[1]], i[t[2]])
    if not outside:  # a skirt under its edge: no sky between it and paving that falls away from it
        E = defaultdict(int)
        for t in T:
            for a, b in ((0, 1), (1, 2), (2, 0)):
                E[int(t[a]), int(t[b])] += 1
        for a, b in E:
            if (b, a) in E:
                continue
            d = V[b] - V[a]
            w = A((-d[2], d[0])) / max(np.hypot(d[0], d[2]), 1e-6) * 0.7 / GRASS
            lo = [g.pt(V[k] - (0, 0.7, 0), uv[k] + w, C[k] * 0.8) for k in (a, b)]
            g.tri(1, i[b], i[a], lo[0])
            g.tri(1, i[b], lo[0], lo[1])
    return V, T


def feet(poly, where, y):
    def f(P, Y):
        d = seg_dist(P, where, False)
        return np.where(d < 0.05, y, Y)

    return f


def grass_y(x, z):
    if in_poly(x, z, OUT):
        for q in (MOUND, LANE):
            if in_poly(x, z, q):
                return float(F_in.at([x], [z])[0])
        return None
    return float(F_out.at([x], [z])[0])


# ---- all of it
DISCS = [((3.03, -2.93), 11.6), ((76.162, -9.506), 12.4)]  # (gen.py's pave_disc: the four pictures of a disc lie there)
PATCH = []  # (the earth patches: filled by gen.py, triangles that take the floor's place)


def level_at(G, v, to):
    """Days's collision height at a drawn floor's corner (just inside its face), its own where none is near"""
    h = [y for y in ys(G, v[0] + (to[0] - v[0]) * 0.004, v[2] + (to[2] - v[2]) * 0.004) if abs(y - v[1]) < 0.3]
    return max(h, key=lambda y: -abs(y - v[1])) if h else v[1]


LANDING = [
    A([(25.0, -42.5), (25.0, -51.3), (31.8, -51.3)]),
    A([(25.0, -42.5), (31.8, -51.3), (31.8, -42.5)]),
]  # beyond the north gate
COURT_OUT = [
    (64.7, -9.3),
    (64.6, -12.6),
    (69, -17.4),
    (76.3, -21.2),
    (85, -17.5),
    (88.7, -9.3),
    (86.1, 1.6),
    (71.2, 2.1),
]  # the court's floor goes on under its bank


def floors(g, room):
    G = days_ground(room)
    F, _ = floor_faces(room)
    from heights import less
    from extra import RAMP, FOUNTAIN_RAMP

    o = 0
    steps = lambda t: any(
        all(abs(A(R) - v).max(1).min() < 0.1 for v in t) for R in (RAMP, FOUNTAIN_RAMP)
    )  # (a flight of steps drawn there)
    rest = [A([(*COURT_OUT[0],), (*COURT_OUT[k],), (*COURT_OUT[k + 1],)]) for k in range(1, len(COURT_OUT) - 1)]
    rest = [np.stack([t[:, 0], [1.27] * 3, t[:, 1]], -1) for t in rest]
    for u in F:
        if u[:, 0].max() > 60:
            rest = [w for s in rest for w in less(s, u)]
    for t in rest:
        for p in cells(t, 2.0):
            for k in range(1, len(p) - 1):
                emit(g, A([p[0], p[k], p[k + 1]]))
    if True:  # (both rooms: a hole to the sky in the grass by the gate, seen from the court)
        for t in LANDING:
            for p in cells(np.stack([t[:, 0], [5.56] * 3, t[:, 1]], -1), 2.0):
                for k in range(1, len(p) - 1):
                    put_floor(g, A([p[0], p[k], p[k + 1]]), (8, True))
    for t in F:  # (a hairline between two of its faces shows the same floor a little under them)
        if t[:, 1].min() < 5 and not steps(t):
            for p in cells(t, 5.0):
                for k in range(1, len(p) - 1):
                    put_floor(g, A([p[0], p[k], p[k + 1]]) - (0, 0.13, 0), (8, False))
    for t in F:
        if steps(t):
            continue  # (the west steps', KH1's own by the fountain)
        if t[:, 1].min() > 5:
            continue  # (the gate's landing: below)
        t[:, 0].mean() > 38 or (t[:, 0].min() > 12 and t[:, 2].min() > 5 and room == 4)
        for p in cells(t, 2.0):
            q = []
            for v in p:
                q.append((v[0], level_at(G, v, t.mean(0)), v[2]))
            for k in range(1, len(q) - 1):
                parts = [A([q[0], q[k], q[k + 1]])]
                for u in PATCH:
                    if max(abs(u.mean(0) - parts[0].mean(0))[[0, 2]]) < 6 if parts else False:
                        parts = [w for s in parts for w in less(s, u)]
                for s in parts:
                    emit(g, s)
                    o += 1
    return o


PIT = [
    (-9.72, -1.94),
    (-8.2, 4.66),
    (-1.44, 9.42),
    (7.31, 9.42),
    (13.48, 3.25),
    (13.48, -5.48),
    (9.06, -11.22),
    (6.06, -11.86),
    (2.94, -12.53),
    (-3.38, -7.77),
]
CIRCLE = [[(c[0] + r * np.cos(a), c[1] + r * np.sin(a)) for a in np.arange(40) * np.pi / 20] for c, r in DISCS]


def split(t, poly):
    """a triangle's part in a convex polygon of the plan, its parts out of it: triangles"""
    Z = A(poly)
    turn = np.sign((Z[1] - Z[0])[0] * (Z[2] - Z[1])[1] - (Z[1] - Z[0])[1] * (Z[2] - Z[1])[0])
    rest = [v for v in t]
    out = []
    for a, b in zip(Z, np.roll(Z, -1, 0)):
        e = b - a
        side = lambda v: turn * (e[0] * (v[2] - a[1]) - e[1] * (v[0] - a[0]))
        ins, off = [], []
        for i, v in enumerate(rest):
            w = rest[(i + 1) % len(rest)]
            s0, s1 = side(v), side(w)
            (ins if s0 >= 0 else off).append(v)
            if s0 * s1 < -1e-9:
                c = v + (w - v) * (s0 / (s0 - s1))
                ins.append(c)
                off.append(c)
        out += [A([off[0], off[k], off[k + 1]]) for k in range(1, len(off) - 1)]
        rest = ins
        if len(rest) < 3:
            return [], [t]
    return [A([rest[0], rest[k], rest[k + 1]]) for k in range(1, len(rest) - 1)], out


def emit(g, t, tex=(8, True)):
    if abs(cw(*t)) < 0.004:
        return
    m = t.mean(0)
    for k, q in enumerate(CIRCLE):
        if (
            tex[0] == 8
            and (k or in_poly(m[0], m[2], PIT))
            and seg_dist([m[[0, 2]]], [DISCS[k][0]] * 2)[0] < DISCS[k][1] + 3
        ):
            i, o = split(t, q)
            for u in i:
                emit(g, u, (43, True))
            for u in o:
                put_floor(g, u, tex)
            return
    put_floor(g, t, tex)


def put_floor(g, t, tex):
    if abs(cw(*t)) < 0.004:
        return
    if cw(*t) > 0:
        t = t[[0, 2, 1]]
    g.tri(tex if tex[1] else tex[0], *[g.pt(v, (v[0] / 4.5, v[2] / 4), k) for v, k in zip(t, L_floor.at(t))])


def pillars(g, d):
    """the graveyard gate's two pillars (picture 32, of KH1's one piece): with the iron things on them"""
    from court import COL
    from things import apply

    U = raw["U"]
    main = comp == 681
    for name, x0, x1 in (("iron statue w", 1.1, 2.6), ("iron statue e", 4.2, 5.8)):
        m = main & (KT == 32) & (KP[:, :, 0].min(1) > x0) & (KP[:, :, 0].max(1) < x1)
        P = apply(KP[m], *d[name][2:])
        for p, u, c in zip(P, U[m], COL[m]):
            g.tri(32, *[g.pt(p[i], u[i], c[i, :3]) for i in range(3)])


def earth(g, E, room):
    """KH1's earth patches (picture 9) in the floor, in the place of what the floor gives up to them"""
    from court import COL

    G = days_ground(room)
    U = raw["U"]
    PAVE = 0.49  # (KH1's court paving's top: its earth lies in a pit under it, 0.05-0.56)
    fl = lambda v: max([y for y in ys(G, v[0], v[2]) if y < 1.6], default=1.3)
    for P, m in E:
        K = KP[m]
        edges = {}
        for p, k1, u, c in zip(P, K, U[m], COL[m]):
            q = [(v[0], fl(v) - (PAVE - w[1]), v[2]) for v, w in zip(p, k1)]
            if cw(*A(q)) > 0:
                q, u, c = q[::-1], u[::-1], c[::-1]
            g.tri(9, *[g.pt(v, t, k[:3]) for v, t, k in zip(q, u, c)])
            for a, b in zip(q, q[1:] + q[:1]):
                e = tuple(sorted((tuple(np.round(a, 3)), tuple(np.round(b, 3)))))
                edges[e] = edges.get(e, 0) + 1
        for (
            a,
            b,
        ), n in edges.items():  # the pit's sides: the paving's broken edge down to the earth, seen from either hand
            if n != 1:
                continue
            ta, tb = fl(a), fl(b)
            if max(ta - a[1], tb - b[1]) < 0.02:
                continue
            L = np.hypot(b[0] - a[0], b[2] - a[2])
            c = [(0.30, 0.27, 0.29)] * 2 + [(0.16, 0.14, 0.15)] * 2
            Q = [(a[0], ta, a[2]), (b[0], tb, b[2]), (b[0], b[1], b[2]), (a[0], a[1], a[2])]
            uv = [(0, 0), (L / 2.6, 0), (L / 2.6, (tb - b[1]) / 2.6), (0, (ta - a[1]) / 2.6)]
            g.quad(8, Q, uv, c)
            g.quad(8, Q[::-1], uv[::-1], c[::-1])


def fences(g):
    """the court's six wood fences (KH1's three, each twice), every post as deep in the new grass as it is in KH1's"""
    from extra import put_fences
    from court import COL
    from things import apply
    from heights import raw_ground

    own, cop = put_fences()
    U = raw["U"]
    names = []
    for t, f in [(q[1], q[2]) for q in own] + cop:
        ids, ka, kb, _ = t
        m = np.isin(comp, ids)
        P = KP[m]
        V = apply(P, *f)
        ka, kb = A(ka), A(kb)
        d = kb - ka
        sy = f[3][1]
        S = np.linspace(0, 1, 9)
        T = ((P[:, :, [0, 2]] - ka) @ d) / (d @ d)
        kg = A([raw_ground(*(ka + d * s)) or np.nan for s in S])
        kg = np.polyval(np.polyfit(S[~np.isnan(kg)], kg[~np.isnan(kg)], 1), S)
        line = A([apply(A((*(ka + d * s)[:1], 0, (ka + d * s)[1])), *f)[[0, 2]] for s in S])
        tg = A([grass_y(*p) for p in line])
        tc = np.clip(T, 0, 1)
        gap = (np.polyval(np.polyfit(S, tg, 1), S) - tg).max()
        tg = np.polyval(np.polyfit(S, tg, 1), S) - max(0, gap - 0.3)
        V[:, :, 1] = np.interp(T, S, tg) + (P[:, :, 1] - np.interp(T, S, kg)) * sy - 0.06
        print(
            "fence",
            line[0].round(1),
            line[-1].round(1),
            "KH1 foot over its ground %.2f" % np.percentile(P[:, :, 1] - np.interp(tc, S, kg), 1),
            "stretch",
            round(sy, 2),
            round(f[3][0], 2),
        )
        for p, tx, u, c in zip(V, KT[m], U[m], COL[m]):
            g.tri(int(tx), *[g.pt(p[i], u[i], c[i, :3]) for i in range(3)])
        names += [i for i in ids if i not in names]
    return names
