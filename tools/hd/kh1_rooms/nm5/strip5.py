"""strip5.py: the strip of room 5 made new in KH1's pictures, in the room's units: its walls with their cap stones, the ground, the
gate's brick flanks, the iron fences on the west wall; the swap wall's three states (whole, small break, opening)."""

import numpy as np
import os
from raw5 import AREA, K1, NRM
from lib import data
from collections import defaultdict
from scipy.spatial import cKDTree
import plan5

P, U, C, T = K1["P"], K1["U"], K1["C"][..., :3], K1["tex"]
A = lambda v: np.array(v, float)


# ---- KH1's light: places on its faces (many a face, their colours between its corners'), by picture and the way they look
class Light:
    def __init__(s, m, w=(1, 1, 1), k=12, sig=0.35):
        r = np.random.default_rng(5)
        Q = []
        G = []
        for q, c, a in zip(P[m], C[m], AREA[m]):
            n = int(np.clip(a * 8, 6, 400))
            b = r.dirichlet((0.8, 0.8, 0.8), n)
            b = np.vstack([b, np.eye(3)])
            Q.append(b @ q)
            G.append(b @ c)
        s.w = A(w)
        s.t = cKDTree(np.vstack(Q) * s.w)
        s.c = np.vstack(G)
        s.k = k
        s.s = sig

    def at(s, p):
        d, i = s.t.query(A(p) * s.w, k=s.k)
        w = np.exp(-((d - d[..., :1]) ** 2) / (2 * s.s**2))
        return np.clip((s.c[i] * w[..., None]).sum(-2) / w.sum(-1)[..., None], 0, 1.9)


c_ = P.mean(1)
IN = (c_[:, 2] < 20.7) & (c_[:, 2] > -11) & (c_[:, 0] > 20.3) & (c_[:, 0] < 33.2)
W2 = (T == 2) & (np.abs(NRM[:, 1]) < 0.5) & IN
CAP = (T == 22) & IN
WEST = c_[:, 0] < 25.4
EAST = c_[:, 0] > 30.3
NORTH = c_[:, 2] < -8.4
SIDE = {
    "west": WEST & ~((c_[:, 2] > 12.5) & (c_[:, 0] < 21.2)),
    "east": EAST & (c_[:, 2] > -8.8),
    "north": NORTH & (c_[:, 0] > 21.6),
}
AX = {"west": A([1, 0, 0]), "east": A([-1, 0, 0]), "north": A([0, 0, 1])}
LW = {}
FRONT = {}


def ahead(n):
    """+1 for a wall's or cap's face on its side to the strip, -1 on its far side (KH1's strips wind either way, so by place: whether
    another of them stands within .75 in front of its middle, or behind it), 0 for tops and slopes"""
    m = np.nonzero((W2 | CAP) & SIDE[n] & (np.abs(NRM @ AX[n]) > 0.3))[0]
    T_ = P[m]
    e1, e2 = T_[:, 1] - T_[:, 0], T_[:, 2] - T_[:, 0]
    o = np.zeros(len(P))
    d = AX[n]
    pv = np.cross(d, e2)
    det = (e1 * pv).sum(1)
    ok = np.abs(det) > 1e-9
    inv = 1 / np.where(ok, det, 1)
    for i in m:
        t = P[i].mean(0) - T_[:, 0]
        u = (t * pv).sum(1) * inv
        q = np.cross(t, e1)
        v = (q @ d) * inv
        h = (e2 * q).sum(1) * inv
        hit = h[ok & (u > -0.02) & (v > -0.02) & (u + v < 1.02)]
        f, b = ((hit > 0.04) & (hit < 0.75)).any(), ((hit < -0.04) & (hit > -0.75)).any()
        o[i] = 1 if b and not f else -1 if f and not b else 0
    return o


for n in SIDE:
    FRONT[n] = ahead(n)
    f = NRM @ AX[n]
    f = np.where(np.abs(f) > 0.3, np.abs(f) * FRONT[n], 0)
    LW[n, 1] = Light(W2 & SIDE[n] & (f > 0.3), (1, 0.7, 1))
    LW[n, -1] = Light(W2 & SIDE[n] & (f < -0.3), (1, 0.7, 1))
    LW[n, "cap", 1] = Light(CAP & SIDE[n] & (f > 0.6))
    LW[n, "cap", -1] = Light(CAP & SIDE[n] & (f < -0.6))
    LW[n, "slope"] = (
        Light(CAP & SIDE[n] & (np.abs(f) < 0.5) & (NRM[:, 1] > 0.2))
        if (CAP & SIDE[n] & (np.abs(f) < 0.5) & (NRM[:, 1] > 0.2)).any()
        else Light(CAP & SIDE[n])
    )
LG = Light((T == 1) & (NRM[:, 1] * np.sign(NRM[:, 1]) > 0.6) & IN, (1, 0, 1), 16, 0.6)
LB = Light((T == 15), (1, 1, 1), 10, 0.3)


class Geo:
    """points and faces, a point shared by the faces that name the same; faces by picture and by the state they are drawn in"""

    def __init__(s):
        s.P = []
        s.F = defaultdict(list)
        s.ix = {}

    def pt(s, p, st, c):
        k = (*(round(float(v), 3) for v in p), *(round(float(v), 3) for v in st), *(round(float(v), 2) for v in c))
        if k not in s.ix:
            s.ix[k] = len(s.P)
            s.P.append(k)
        return s.ix[k]

    def tri(s, key, a, b, c):
        if len({a, b, c}) == 3:
            s.F[key].append((a, b, c))

    def face(s, key, Q, uv, col, n):
        """a convex polygon, its front to the way `n` points (KH1's are seen from the front alone)"""
        Q = A(Q)
        v = np.cross(Q[1] - Q[0], Q[2] - Q[0])
        if np.linalg.norm(v) < 1e-7:
            v = np.cross(Q[2] - Q[0], Q[-1] - Q[0])
        i = [s.pt(*e) for e in zip(Q, uv, col)]
        if v @ A(n) < 0:
            i = i[::-1]
        for k in range(1, len(i) - 1):
            s.tri(key, i[0], i[k], i[k + 1])

    def lines(s, at=0):
        g = lambda v: (lambda t: "0" if t in ("-0", "") else t)(("%.3f" % v).rstrip("0").rstrip("."))
        o = []
        for i in range(0, len(s.P), 4):
            o.append("add_points " + "  ".join(" ".join(map(g, p)) for p in s.P[i : i + 4]))
        for (tex, state), f in s.F.items():
            for i in range(0, len(f), 9):
                o.append(
                    "add_point_faces %d%s " % (tex, " while " + state if state else "")
                    + "  ".join("%d %d %d" % tuple(a + at for a in q) for q in f[i : i + 9])
                )
        return o


# ---- the walls: inner face's line (x z top), Days's drawn walls, their tops Days's (at the swap wall raised 0.2 over its picture)
WALL = {
    "west": (
        [
            (-6.12, -35.2, 3.1),
            (-5.95, -30, 2.86),
            (-5.76, -23, 2.52),
            (-5.64, -17.858, 2.34),
            (-5.671, -15.078, 2.34),
            (-5.6, -11, 2.56),
            (-5.54, -6.16, 2.95),
            (-4.98, -2.5, 3.35),
            (-4.15, 1.2, 3.75),
            (-3.3, 5.0, 4.2),
            (-2.1, 8.0, 4.55),
            (-0.4, 10.55, 4.85),
            (0.25, 11.3, 4.92),
        ],
        1,
    ),
    "east": (
        [
            (8.86, -35.5, 3.55),
            (9.05, -29, 3.45),
            (9.2, -22, 3.35),
            (9.35, -15.8, 3.2),
            (9.62, -10, 3.0),
            (9.83, -4.08, 2.75),
            (9.75, -0.3, 3.0),
            (9.37, 3.87, 3.4),
            (8.5, 7.2, 3.9),
            (7.3, 9.7, 4.1),
            (6.0, 11.75, 3.95),
        ],
        -1,
    ),
    "north": (
        [(-6.6, -36.22, 2.95), (-1, -36.3, 2.8), (3.69, -36.25, 2.8), (6.5, -35.95, 3.2), (8.95, -35.45, 3.55)],
        -1,
    ),
}
THICK = 0.35
WU, WV = 4.25, 5.4
FOOT = -0.95
SWAP = (-17.858, -15.078)  # the swap wall's ends along the west wall (Days's nm_03_gate05's corners)


def smooth(pts, step=1.05):
    """the line through its places, rounded (Catmull-Rom), at even places; the swap wall's two ends are places of it"""
    p = A(pts)
    s = np.r_[0, np.cumsum(np.hypot(*np.diff(p[:, :2], axis=0).T))]
    from scipy.interpolate import PchipInterpolator

    f = [PchipInterpolator(s, p[:, k]) for k in range(3)]
    o = []
    keep = [s[0]] + [s[i] for i in range(1, len(s) - 1) if any(abs(p[i, 1] - z) < 1e-6 for z in SWAP)] + [s[-1]]
    for a, b in zip(keep, keep[1:]):
        n = max(1, round((b - a) / step))
        o += list(a + (b - a) * np.arange(n) / n)
    o = A(o + [keep[-1]])
    return o, np.stack([g(o) for g in f], -1)


def normals2(L, side):
    d = np.gradient(L[:, :2], axis=0)
    d /= np.linalg.norm(d, axis=1)[:, None]
    return np.stack([-d[:, 1], d[:, 0]], -1) * (-side)  # inward


class KTop:
    """KH1's own wall line and top by the way along (its light's places stand on it)"""

    def __init__(s, name):
        m = W2 & SIDE[name] & (FRONT[name] > 0)
        v = P[m].reshape(-1, 3)
        a = 2 if name != "north" else 0
        s.a = a
        b = np.round(v[:, a] * 2) / 2
        s.t = []
        for k in np.unique(b):
            w = v[b == k]
            s.t.append((k, w[w[:, 1].argmax(), 0], w[:, 1].max(), w[w[:, 1].argmax(), 2]))
        s.t = A(s.t)
        m = s.t[:, 2] > 4.3
        s.t = s.t[m]

    def at(s, k):
        return [np.interp(k, s.t[:, 0], s.t[:, j]) for j in (1, 2, 3)]


KT_ = {n: KTop(n) for n in WALL}


def light(name, which, p, under):
    """KH1's colour for places p (room), `under` their depth under the wall's top"""
    p = A(p)
    q = plan5.back(p[..., [0, 2]])
    k = KT_[name]
    x, y, z = k.at(q[..., 1] if k.a == 2 else q[..., 0])
    return LW[(name, *(which if isinstance(which, tuple) else (which,)))].at(np.stack([x, y - A(under), z], -1))


def frame(name):
    s, L = smooth(WALL[name][0])
    n = normals2(L, WALL[name][1])
    r = np.random.default_rng({"west": 3, "east": 4, "north": 5}[name])
    w = r.normal(0, 1, (len(s), 2))
    e = np.ones(len(s))
    e[[0, -1]] = 0
    if name == "west":
        for z in SWAP:
            e[np.abs(L[:, 1] - z) < 1.2] = 0
    L = L.copy()
    L[:, :2] += n * (w[:, :1] * 0.025 * e[:, None])
    L[:, 2] += w[:, 1] * 0.035 * e
    return s, L, n


def wall(g, name, part=None, state=""):
    """part: None all but the swap wall; 'swap' that alone (its faces between SWAP's ends)"""
    s, L, n = frame(name)
    O = L.copy()
    O[:, :2] -= n * THICK
    tex = (2, state)
    f3 = lambda q, y: (q[0], y, q[1])
    for i in range(len(s) - 1):
        zm = (L[i, 1] + L[i + 1, 1]) / 2
        sw = name == "west" and SWAP[0] < zm < SWAP[1]
        if sw != (part == "swap"):
            continue
        nn = (n[i] + n[i + 1]) / 2
        nn = A((nn[0], 0, nn[1]))
        u = s[[i, i + 1]] / WU
        hole = HOLES.get(state) if sw else None
        if hole is None:
            for q, way, v0 in (
                (L, 1, 0.12),
                (O, -1, 0.12 if name == "west" else 0.0),
            ):  # (the west wall's joints the same on both sides: the hole's edge runs along them)
                Y = [lambda t, k=k: t + (FOOT - t) * k for k in (0, 0.2, 0.45, 0.75, 1)]
                for a, b in zip(Y, Y[1:]):
                    Q = [
                        f3(q[i], a(L[i, 2])),
                        f3(q[i + 1], a(L[i + 1, 2])),
                        f3(q[i + 1], b(L[i + 1, 2])),
                        f3(q[i], b(L[i, 2])),
                    ]
                    und = A([L[i, 2], L[i + 1, 2], L[i + 1, 2], L[i, 2]]) - A(Q)[:, 1]
                    g.face(
                        tex,
                        Q,
                        [(u[k], v0 + d / WV) for k, d in zip((0, 1, 1, 0), und)],
                        light(name, way, Q, und),
                        nn * way,
                    )
        top = [f3(L[i], L[i, 2]), f3(L[i + 1], L[i + 1, 2]), f3(O[i + 1], L[i + 1, 2]), f3(O[i], L[i, 2])]
        g.face(
            tex,
            top,
            [(u[0], 0.12), (u[1], 0.12), (u[1], 0.055), (u[0], 0.055)],
            light(name, 1, top, [0, 0, 0, 0]),
            (0, 1, 0),
        )
    if sw_part(part, name):
        if HOLES.get(state) is not None:
            broken(g, name, state)
        else:
            lap(g, name, (2, state))
        return
    caps(g, name, part, state)


sw_part = lambda part, name: part == "swap" and name == "west"


def caps(g, name, part=None, state=""):
    """KH1's cap stones: roofs a rock wide in a row, their gables and slopes laid as KH1 lays them (a quarter of the picture each)"""
    s, L, n = frame(name)
    at = lambda v: A([np.interp(v, s, L[:, k]) for k in range(3)])
    nat = lambda v: A([np.interp(v, s, n[:, k]) for k in range(2)])
    r = np.random.default_rng(9)
    N = round((s[-1] - s[0]) / 1.13)
    e = s[0] + (s[-1] - s[0]) * np.arange(N + 1) / N
    e[1:-1] += r.uniform(-0.07, 0.07, N - 1)
    hs = r.uniform(0.47, 0.58, N)
    ms = r.uniform(0.44, 0.56, N)
    D0, D1 = 0.035, -THICK - 0.035
    f3 = lambda q, m, d, y: (q[0] + m[0] * d, y, q[1] + m[1] * d)
    for k in range(N):
        a, b = at(e[k]), at(e[k + 1])
        c = at(e[k] + (e[k + 1] - e[k]) * ms[k])
        na, nb, nc = nat(e[k]), nat(e[k + 1]), nat(e[k] + (e[k + 1] - e[k]) * ms[k])
        y = max(c[2], (a[2] + b[2]) / 2) + hs[k]
        u = (k % 4) * 0.25
        lo = 0.08
        A0, B0, C0 = f3(a, na, D0, a[2] - lo), f3(b, nb, D0, b[2] - lo), f3(c, nc, D0 - 0.02, y)
        A1, B1, C1 = f3(a, na, D1, a[2] - lo), f3(b, nb, D1, b[2] - lo), f3(c, nc, D1 + 0.02, y)
        m = A((nc[0], 0, nc[1]))
        d = A((b[0] - a[0], 0, b[1] - a[1]))
        key = (22, state)
        g.face(
            key,
            [A0, C0, B0],
            [(u, 0.5), (u + 0.125, 0), (u + 0.25, 0.5)],
            light(name, ("cap", 1), [A0, C0, B0], [-0.03, -0.5, -0.03]),
            m,
        )
        g.face(
            key,
            [A1, C1, B1],
            [(u, 0.5), (u + 0.125, 0), (u + 0.25, 0.5)],
            light(name, ("cap", -1), [A1, C1, B1], [-0.03, -0.5, -0.03]),
            -m,
        )
        for (p0, p1, uu), w in (((A0, A1, u + 0.004), -d), ((B0, B1, u + 0.238), d)):
            Q = [p0, C0, C1, p1]
            g.face(
                key,
                Q,
                [(uu, 0.938), (u + 0.121, 0.938), (u + 0.121, 0.5), (uu, 0.5)],
                light(name, ("slope",), Q, [-0.03, -0.5, -0.5, -0.03]),
                w / np.linalg.norm(w) + A((0, 0.8, 0)),
            )


# The openings, as seen from the strip, in the picture of the wall there (200 a unit, 200 the south end of the swap wall, down from its
# top): Days's outline (nm03_hole.2 its big opening, nm03_hole.3 the small break) put on the joints of KH1's stones about it
BIG = [
    (243, 640),
    (240, 500),
    (236, 455),
    (243, 420),
    (262, 414),
    (283, 408),
    (279, 350),
    (277, 300),
    (284, 276),
    (305, 271),
    (324, 266),
    (327, 232),
    (322, 205),
    (332, 194),
    (352, 190),
    (357, 165),
    (356, 130),
    (359, 106),
    (370, 95),
    (430, 93),
    (495, 94),
    (512, 97),
    (540, 94),
    (568, 98),
    (573, 130),
    (570, 165),
    (577, 188),
    (610, 192),
    (638, 197),
    (645, 222),
    (641, 255),
    (650, 270),
    (664, 282),
    (668, 310),
    (664, 350),
    (670, 390),
    (680, 410),
    (705, 418),
    (712, 450),
    (704, 500),
    (708, 640),
]
SMALL = [
    (297, 640),
    (292, 500),
    (286, 460),
    (300, 430),
    (315, 414),
    (370, 411),
    (402, 404),
    (407, 370),
    (418, 345),
    (440, 330),
    (462, 338),
    (484, 322),
    (500, 330),
    (530, 318),
    (556, 334),
    (580, 352),
    (604, 362),
    (612, 392),
    (622, 408),
    (650, 413),
    (664, 428),
    (668, 455),
    (660, 500),
    (664, 640),
]
HOLES = {"": None, "nm03_hole.1": None, "nm03_hole.2": BIG, "nm03_hole.3": SMALL}


def swap_frame():
    s, L, n = frame("west")
    at = lambda v, d=0.0: A(
        [
            np.interp(v, s, L[:, 0]) - np.interp(v, s, n[:, 0]) * d,
            np.interp(v, s, L[:, 1]) - np.interp(v, s, n[:, 1]) * d,
        ]
    )
    S = [np.interp(z, L[:, 1], s) for z in SWAP]
    top = lambda v: np.interp(v, s, L[:, 2])
    return s, at, S, top


def lap(g, name, tex):
    """a finger's width of the swap wall over the room's own on each side: the same faces, so no hairline between two models"""
    s, at, S, top = swap_frame()
    for v0, v1 in ((S[0] - 0.025, S[0]), (S[1], S[1] + 0.025)):
        for d, way in ((0.0, 1), (THICK, -1)):
            K = (0, 0.2, 0.45, 0.75, 1)
            for a, b in zip(K, K[1:]):
                P2 = [(v, top(v) + (FOOT - top(v)) * k) for v, k in ((v0, a), (v1, a), (v1, b), (v0, b))]
                X = [(lambda q: (q[0], p[1], q[1]))(at(p[0], d)) for p in P2]
                U = [top(p[0]) - p[1] for p in P2]
                g.face(tex, X, [(p[0] / WU, 0.12 + u / WV) for p, u in zip(P2, U)], light(name, way, X, U), (way, 0, 0))


def broken(g, name, state):
    """the swap wall with that opening cut through both its sides, the broken edge between them (the wall's own picture, unfolded over it)"""
    import polycut

    s, at, S, top = swap_frame()
    Y0 = 2.34
    Hh = A([(S[1] - (x - 200) / 200.0, Y0 - y / 200.0) for x, y in HOLES[state]])
    cols = [v for v in s if S[0] - 1e-6 <= v <= S[1] + 1e-6]
    ks = (0, 0.2, 0.45, 0.75, 1)
    yk = lambda v, k: top(v) + (FOOT - top(v)) * k
    outer = (
        [(v, yk(v, 1)) for v in cols]
        + [(cols[-1], yk(cols[-1], k)) for k in ks[3:0:-1]]
        + [(v, yk(v, 0)) for v in cols[::-1]]
        + [(cols[0], yk(cols[0], k)) for k in ks[1:4]]
    )
    P2, T2 = polycut.cut(outer, Hh)
    tex = (2, state)
    pos = lambda p, d: (lambda q: (q[0], p[1], q[1]))(at(p[0], d))
    uv = lambda p, i=(0, 0), k=0.0: ((p[0] + i[0] * k) / WU, 0.12 + (top(p[0]) - p[1] - i[1] * k) / WV)
    for d, way in ((0.0, 1), (THICK, -1)):
        X = [pos(p, d) for p in P2]
        C = light(name, way, X, [top(p[0]) - p[1] for p in P2])
        for t in T2:
            g.face(tex, [X[j] for j in t], [uv(P2[j]) for j in t], [C[j] for j in t], (way, 0, 0))
    turn = -1.0 if 0.5 * np.sum(Hh[:, 0] * np.roll(Hh[:, 1], -1) - np.roll(Hh[:, 0], -1) * Hh[:, 1]) > 0 else 1.0
    m = len(Hh)
    r = np.random.default_rng(12)
    D = [0, THICK * 0.3, THICK * 0.68, THICK]
    e = Hh - np.roll(Hh, 1, 0)
    f = np.roll(Hh, -1, 0) - Hh
    nrm = lambda t: A((t[:, 1], -t[:, 0])).T / np.linalg.norm(t, axis=1)[:, None] * turn
    N = nrm(e) + nrm(f)
    N /= np.linalg.norm(N, axis=1)[:, None]  # (into the opening)
    R = [Hh] + [Hh + N * r.uniform(-0.005, 0.045, (m, 1)) for _ in range(2)] + [Hh]
    for j in range(m):
        q = (j + 1) % m
        for a in range(3):
            Q2 = [R[a][j], R[a][q], R[a + 1][q], R[a + 1][j]]
            dd = [D[a], D[a], D[a + 1], D[a + 1]]
            X = [pos(p, d) for p, d in zip(Q2, dd)]
            i = nrm(f)[j]
            UV = [uv(Hh[k], i, d) for k, d in zip((j, q, q, j), dd)]
            C = light(name, 1, X, [top(p[0]) - p[1] for p in Q2]) * (
                1 - 0.45 * A(dd)[:, None] / THICK * (1 - A(dd)[:, None] / THICK) * 2
            )
            mid = pos(Hh[j] + N[j], 0)
            n3 = A(mid) - A(pos(Hh[j], 0))
            g.face(tex, X, UV, C, n3)
    lap(g, name, tex)
    rubble(g, state, at, S)


def rubble(g, state, at, S):
    """a few of its stones on the ground by the break's sides (Days's picture has them): (along from the south end, before the wall, size)"""
    k = {
        "nm03_hole.3": [
            (0.42, -0.16, (0.27, 0.2, 0.22), 20),
            (0.60, -0.10, (0.16, 0.13, 0.15), 70),
            (2.22, -0.14, (0.24, 0.18, 0.2), -35),
            (2.05, -0.22, (0.13, 0.1, 0.12), 10),
            (0.55, 0.2, (0.2, 0.16, 0.2), 40),
        ],
        "nm03_hole.2": [
            (0.2, 0.52, (0.3, 0.22, 0.24), 25),
            (2.62, 0.58, (0.26, 0.2, 0.22), -30),
            (0.1, -0.2, (0.2, 0.15, 0.18), 60),
            (2.68, -0.2, (0.22, 0.17, 0.19), 15),
        ],
    }[state]
    for a, d, (w, h, t), turn in k:
        c = at(S[1] - a, d)
        y = floor_at(*c) - 0.03
        r = np.random.default_rng(int(a * 100))
        cs, sn = np.cos(np.radians(turn)), np.sin(np.radians(turn))
        V = {}
        for ix in (0, 1):
            for iy in (0, 1):
                for iz in (0, 1):
                    p = A(((ix - 0.5) * w, iy * h, (iz - 0.5) * t)) * (0.86 if iy else 1) + r.uniform(-0.018, 0.018, 3)
                    V[ix, iy, iz] = A(
                        (
                            c[0] + p[0] * cs - p[2] * sn,
                            y + max(0, p[1]) if iy == 0 else y + h + r.uniform(-0.02, 0.02),
                            c[1] + p[0] * sn + p[2] * cs,
                        )
                    )
        mid = sum(V.values()) / 8
        u0, v0 = 0.345 + r.uniform(0, 0.03), 0.215
        for F in (
            ((0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)),
            ((0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1)),
            ((0, 0, 0), (0, 0, 1), (0, 1, 1), (0, 1, 0)),
            ((1, 0, 0), (1, 0, 1), (1, 1, 1), (1, 1, 0)),
            ((0, 1, 0), (1, 1, 0), (1, 1, 1), (0, 1, 1)),
        ):
            Q = [V[f] for f in F]
            e1 = np.linalg.norm(Q[1] - Q[0])
            e2 = np.linalg.norm(Q[3] - Q[0])
            n = sum(Q) / 4 - mid
            C = light("west", 1, Q, [2.2] * 4) * (1.5 if F[0][1] and F[1][1] else 1.05)
            g.face(
                (2, state), Q, [(u0, v0 + e2 / WV), (u0 + e1 / WU, v0 + e2 / WV), (u0 + e1 / WU, v0), (u0, v0)], C, n
            )


def swap():
    g = Geo()
    [wall(g, "west", "swap", s) for s in ("nm03_hole.1", "nm03_hole.2", "nm03_hole.3")]
    return g


# ---- the ground: Days's collision grounds' height, KH1's grass at its inner size, from wall to wall
def days_ground():
    o = []
    for l in open(data("nm5/dcn5.txt")):
        w = l.split("#")
        v = w[0].split()
        if v[0] != "ground" or v[1] not in ("0", "32768") or "gate04" in l:
            continue  # (32768: the south-east corner's, and what lies outside)
        q = A(v[2:]).reshape(-1, 3)
        if q[:, 1].max() > 0.5:
            continue
        for k in range(1, len(q) - 1):
            o.append(q[[0, k, k + 1]])
    return A(o)


DG = days_ground()


def floor_at(x, z):
    p = A((x, z))
    best = None
    for q in DG:
        a, b, c = q[:, [0, 2]]
        M = A([b - a, c - a]).T
        d = np.linalg.det(M)
        if abs(d) < 1e-9:
            continue
        l = np.linalg.solve(M, p - a)
        w = A((1 - l.sum(), *l))
        if w.min() > -1e-6:
            y = w @ q[:, 1]
            best = y if best is None else max(best, y)
    return best if best is not None else 0.0


# KH1's grass outside the strip as the layout lays it (outer5.txt: the room's dump without the strip, its picture 1): where
# a break opens the wall, the yard's grass runs on from it with its picture and light (no seam: the user, 2026-12-21)
def outer_grass():
    P = []
    U = []
    C = []
    if not os.path.exists(data("nm5/outer5.txt")):
        return A(P), A(U), A(C)  # (the layout's own pass, which that dump is of)
    for l in open(data("nm5/outer5.txt")):
        w = l.split()
        c = A(list(map(float, w[5:20]))).reshape(3, 5)
        k = A(list(map(float, w[20:32]))).reshape(3, 4)[:, :3]
        m = c[:, :3].mean(0)
        n = np.cross(c[1, :3] - c[0, :3], c[2, :3] - c[0, :3])
        if -14 < m[0] < -2 and -40 < m[2] < 14 and -0.6 < m[1] < 1.2 and abs(n[1]) > 0.3 * np.linalg.norm(n):
            P.append(c[:, :3])
            U.append(c[:, 3:] / 16384)
            C.append(k)
    return A(P), A(U), A(C)


OP, OU, OC = outer_grass()


def outer_at(x, z):
    """(height, u, v, light) of the topmost outer grass at a place, or of the nearest place it has within .5"""
    best = None
    for d in (0, 0.05, 0.1, 0.2, 0.3, 0.4, 0.5):
        p = A((x - d, z))
        a, b, c = OP[:, 0][:, [0, 2]], OP[:, 1][:, [0, 2]], OP[:, 2][:, [0, 2]]
        e, f, g = b - a, c - a, p - a
        D = e[:, 0] * f[:, 1] - e[:, 1] * f[:, 0]
        with np.errstate(all="ignore"):
            s = (g[:, 0] * f[:, 1] - g[:, 1] * f[:, 0]) / D
            t = (e[:, 0] * g[:, 1] - e[:, 1] * g[:, 0]) / D
        k = np.where((np.abs(D) > 1e-9) & (s > -1e-4) & (t > -1e-4) & (s + t < 1.0001))[0]
        for i in k:
            w = A((1 - s[i] - t[i], s[i], t[i]))
            y = w @ OP[i][:, 1]
            if best is None or y > best[0]:
                uv = w @ OU[i]
                best = (y, uv[0] + d * 0.122, uv[1], w @ OC[i])
        if best:
            return best
    return None


GU, GV = 6.6, 6.62
OUT = (2.4, 1.9, 1.4, 0.9, 0.42)
NO = len(OUT)  # (how far out of the wall's line the grass is made new by the break)


def ground(g):
    _, W, nw = frame("west")
    _, E, ne = frame("east")
    zs = np.r_[np.arange(-36.6, 11.3, 1.45), 11.4]
    key = (1, "")
    YZ, YY = (
        (-37, -1.2, 1.2, 6.8, 7.2, 9.1, 11.4),
        (-0.005, -0.005, -0.41, -0.34, -0.33, -0.295, -0.27),
    )  # the yard's ground along the wall's yard side

    def row(z):
        a = np.interp(z, W[:, 1], W[:, 0])
        b = np.interp(z, E[::1][:, 1], E[:, 0]) + 0.2
        up = 0.02 if -9 < z < 1.5 else 0
        yz = np.interp(z, YZ, YY)
        top = floor_at(a, z) + up
        # before the break one gentle rise from the strip's floor to where the grass outside climbs, 2.4 out, over the dip it has by
        # the wall (a crest there showed as a line from a low camera); elsewhere just under the wall
        s = np.clip((2.6 - max(SWAP[0] - z, z - SWAP[1], 0)) / 1.6, 0, 1)
        s = s * s * (3 - 2 * s)
        o = []
        far = outer_at(a - 2.4, z)
        end = far[0] - 0.012 if far else yz
        for k, d in enumerate(OUT):
            q = outer_at(a - d, z)
            h = yz if q is None else q[0]
            y = end if k == 0 else max(h + 0.004, top + (end - top) * ((d - 0.02) / 2.38) ** 1.5)
            d1 = 0.5 - 0.02 * k
            o.append((a - (d1 + (d - d1) * s), (1 - s) * yz + s * y, z))
        return (
            o
            + [(a - 0.02, top, z), (a + 0.4, floor_at(a + 0.4, z) + up, z)]
            + [(x, floor_at(x, z), z) for x in np.linspace(a + 1.1, b, 9)]
        )  # (down to it under the wall: one ground through the openings)

    zs = np.unique(np.r_[zs, SWAP, np.linspace(*SWAP, 9)].round(3))
    R = [row(z) for z in zs]
    T = []
    L = []
    for r, z in zip(R, zs):
        v0 = z / GV + 0.69
        t = []
        k = plan5.back(A(r)[:, [0, 2]])
        c = A(LG.at(np.c_[k[:, 0], np.zeros(len(r)), k[:, 1]]))[:, :3].copy()
        for i, q in enumerate(r):  # the outer grass's own place and light up to under the wall, then on at KH1's size
            o = outer_at(q[0], z) if i <= NO else None
            p = (
                (t[-1][0] + (q[0] - r[i - 1][0]) / GU, t[-1][1] + 0.003 * (q[0] - r[i - 1][0]))
                if t
                else (q[0] / GU + 1.93, v0)
            )
            if o:
                t.append((o[1] + round(p[0] - o[1]), o[2] + round(p[1] - o[2])))
            else:
                t.append(p)
            if o:
                k = np.clip((r[NO][0] - q[0]) / max(r[NO][0] - r[0][0], 1e-6), 0, 1)
                k = k * k * (3 - 2 * k)
                c[i] = c[NO] * (1 - k) + o[3] * k  # to the strip's own dark at the wall's foot
        # the outer grass followed by the break alone, faded to one plain lie over 5 along the wall (it lies otherwise by the yard's ends)
        w = np.clip((7.5 - max(SWAP[0] - z, z - SWAP[1], 0)) / 5, 0, 1)
        w = w * w * (3 - 2 * w)
        t = [((q[0] / GU + 1.93) * (1 - w) + e[0] * w, v0 * (1 - w) + e[1] * w) for q, e in zip(r, t)]
        T.append(t)
        L.append(c)
    for j in range(len(R) - 1):
        for i in range(len(R[0]) - 1):
            I = ((j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i))
            g.face(key, [R[m][n] for m, n in I], [T[m][n] for m, n in I], A([L[m][n] for m, n in I]), (0, 1, 0))


# ---- the gate's brick flanks, their floor
def flanks(g):
    _, W, _ = frame("west")
    _, E, _ = frame("east")
    key = (15, "")
    z0, z1, z2, z3 = 6.84, 9.05, 10.35, 13.2
    y0, y1 = -0.2, 2.86
    run = np.hypot(z1 - z0, y1 - y0)
    kz = lambda z: np.interp(z, [z0, z1, z2, z3], [16.9, 18.95, 19.84, 22.5])
    lit = lambda Q, off: LB.at([(np.clip(q[0] + 24.65, 23.6, 31.6), q[1] + 3.05, kz(q[2])) for q in Q])
    for name, L, inner in (("w", W, 1.27), ("e", E, 4.78)):
        s = 1 if name == "w" else -1
        x = lambda z: np.interp(z, L[:, 1], L[:, 0]) - s * 0.1
        Z = np.linspace(z0, z1, 4)
        for a, b in zip(Z, Z[1:]):
            y = lambda z: y0 + (y1 - y0) * (z - z0) / (z1 - z0)
            d = lambda z: run * (z - z0) / (z1 - z0)
            X = np.linspace(0, 1, 3)
            for f, h in zip(X, X[1:]):
                p = lambda z, f: x(z) + (inner - x(z)) * f
                Q = [(p(a, f), y(a), a), (p(a, h), y(a), a), (p(b, h), y(b), b), (p(b, f), y(b), b)]
                g.face(key, Q, [((q[0] - inner) / 5, 1 - d(q[2]) / 3.75) for q in Q], lit(Q, 0), (0, 1, 0))
        for a, b in ((z1, z2), (z2, 11.6)):
            xa, xb = (x(min(a, 11.2)), x(min(b, 11.2)))
            Q = [(xa, y1, a), (inner, y1, a), (inner, y1, b), (xb, y1, b)]
            g.face(key, Q, [((q[0] - inner) / 5, -(q[2] - z1) / 3.75) for q in Q], lit(Q, 0), (0, 1, 0))
        # its cheek by the steps
        Q = [(inner, -0.3, z0), (inner, y1, z1), (inner, y1, z2), (inner, -0.3, z2)]
        g.face(key, Q, [((q[2] - z0) / 5, 1 - (q[1] - y0) / 3.75) for q in Q], lit(Q, 0), (s, 0, 0))
    for Q in (
        [(0.1, y1, 11.6), (1.27, y1, 11.6), (1.36, 2.93, z3), (0.3, 2.93, z3)],
        [(4.78, y1, 11.6), (6.12, y1, 11.6), (5.9, 2.93, z3), (4.75, 2.93, z3)],
    ):  # on to KH1's walls behind the gate, whose grass showed beside its path
        g.face(key, Q, [((q[0] - 1.27) / 5, -(q[2] - z1) / 3.75) for q in Q], lit(Q, 0), (0, 1, 0))
    X = (1.27, 4.78)
    Q = [(X[0], y1 + 0.012, 10.1), (X[1], y1 + 0.012, 10.1), (4.75, 2.93, z3), (1.36, 2.93, z3)]
    g.face(key, Q, [((q[0] - 1.27) / 5, -(q[2] - 10.1) / 3.5) for q in Q], lit(Q, 0), (0, 1, 0))


# ---- KH1's iron fences on the west wall, at their size (2.4 long, 1.07 up it shows of the picture's 0.39), its gap over the swap wall Days's (z -19.4 to -16.9)
def fences(g):
    s, L, n = frame("west")
    z = L[:, 1]
    S = lambda v: np.interp(v, z, s)
    at = lambda v, k: np.interp(v, s, L[:, k])
    LF = Light((T == 41) & IN & (c_[:, 2] > -8) & (c_[:, 0] < 22.3) & (c_[:, 1] > 4.6), (1, 1, 1), 8, 0.4)
    for a, b in ((-34.0, -19.4), (-16.9, 8.6)):
        a, b = S(a), S(b)
        N = round((b - a) / 2.4)
        w = (b - a) / N
        for i in range(N):
            for h in range(2):
                p, q = a + w * (i + h / 2), a + w * (i + (h + 1) / 2)
                Q = []
                for v in (p, q):
                    m = A([np.interp(v, s, n[:, j]) for j in range(2)]) * (-THICK / 2)
                    Q.append((at(v, 0) + m[0], at(v, 2) - 0.03, at(v, 1) + m[1]))
                Q = [Q[0], Q[1], (Q[1][0], Q[1][1] + 1.07, Q[1][2]), (Q[0][0], Q[0][1] + 1.07, Q[0][2])]
                uv = [(h / 2, 1), ((h + 1) / 2, 1), ((h + 1) / 2, 0.612), (h / 2, 0.612)]
                k = plan5.back(A(Q)[:, [0, 2]])
                col = LF.at([(e[0], q_[1] + 2.2, e[1]) for e, q_ in zip(k, Q)])
                nn = A((1, 0, 0))
                g.face((41, ""), Q, uv, col, nn)
                g.face((41, ""), Q, uv, col, -nn)


def strip():
    g = Geo()
    [wall(g, n) for n in WALL]
    ground(g)
    flanks(g)
    fences(g)
    return g
