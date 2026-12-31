"""nm_fit.py: the layout of KH1's nm00_01 on Days's Halloween Town rooms 0 and 4 (one world, room 0's units).

Walls are chained onto Days's lines, the floors' rims onto Days's corners, buildings and props stand on patches moved
whole; what lies between follows the mesh. `mesh()` gives K (KH1's x z), T (where it goes), F (faces)."""

import numpy as np
from lib import load
from scipy.spatial import Delaunay
from collections import defaultdict
import heapq

CS, SN = np.cos(np.radians(344.19491)), np.sin(np.radians(344.19491))


def d4to0(P):
    P = np.asarray(P, float)
    x, z = P[..., 0] + 75.87146, P[..., -1] + 11.59758
    X, Z = CS * x - SN * z, SN * x + CS * z
    return np.stack([X, Z], -1) if P.shape[-1] == 2 else np.stack([X, P[..., 1] + 1.30078, Z], -1)


R4 = lambda x, z: tuple(d4to0(np.array([x, z])))
raw = load("raw.txt")
comp = np.load("comp.npy")
KP, KT = raw["P"], raw["tex"]


def wall_graph(c):
    m = (comp == c) & np.isin(KT, (2, 3, 4, 30, 32, 21, 8))
    P = KP[m]
    n = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0])
    n /= np.linalg.norm(n, axis=1)[:, None] + 1e-9
    g = defaultdict(dict)
    for t in P[abs(n[:, 1]) < 0.6]:
        q = [(round(a[0], 2), round(a[2], 2)) for a in t]
        for a, b in ((0, 1), (1, 2), (2, 0)):
            if q[a] != q[b]:
                d = float(np.hypot(q[a][0] - q[b][0], q[a][1] - q[b][1]))
                g[q[a]][q[b]] = d
                g[q[b]][q[a]] = d
    return g


G = {c: wall_graph(c) for c in (681, 885, 846)}
W = {c: dict(enumerate(sorted(G[c]))) for c in G}


def read_ids():
    o = {}
    for l in open("walls.txt"):
        w = l.split(":")[0].split()
        o[int(w[0])] = (float(w[1]), float(w[2]))
    return o


W[681] = read_ids()


def path(g, a, b):
    if a not in g or b not in g:
        return [a, b]
    D = {a: 0}
    F = {}
    q = [(0, a)]
    while q:
        d, u = heapq.heappop(q)
        if u == b:
            break
        if d > D[u]:
            continue
        for v, w in g[u].items():
            if d + w < D.get(v, 1e9):
                D[v] = d + w
                F[v] = u
                heapq.heappush(q, (d + w, v))
    if b not in D or D[b] > 1.6 * np.hypot(a[0] - b[0], a[1] - b[1]) + 1:
        return [a, b]
    o = [b]
    while o[-1] != a:
        o.append(F[o[-1]])
    return o[::-1]


# (piece, anchors [(wall corner id or x z, Days x z) ...], how far out and in its corners lie, bulge kept, thickness)
SEC = [
    (
        "N",
        681,
        [
            (0, (-33.8, -26.0)),
            (47, (-21.8, -24.3)),
            (55, (-15.4, -23.2)),
            (74, (-8.2, -22.1)),
            (93, (-5.8, -23.6)),
            (101, (-4.1, -24.7)),
            (144, (-1.4, -26.3)),
            ((-6.2, -1.05), (-0.2, -27.05)),
            (225, (9.4, -27.2)),
        ],
        -1,
        0.75,
        0.12,
        0.3,
        1.3,
    ),
    ("N2", 681, [((6.0, -0.45), (16.4, -26.8)), (558, (25.05, -24.2))], -1, 0.6, 0.2, 0.3, 1.3),
    (
        "W",
        681,
        [
            (47, (-21.8, -24.3)),
            (24, (-25.6, -18.5)),
            (22, (-27.8, -15.1)),
            (9, (-28.0, -9.0)),
            (6, (-28.2, -2.7)),
            (13, (-28.4, 2.4)),
            (35, (-24.1, 10.0)),
            (52, (-20.4, 16.6)),
            (61, (-16.7, 23.1)),
        ],
        1,
        0.9,
        0.12,
        0.3,
        1.2,
    ),
    (
        "S",
        681,
        [
            (61, (-16.7, 23.1)),
            (94, (-4.1, 20.75)),
            ((-8.79, 30.83), (-3.1, 20.55)),
            ((-1.04, 29.85), (4.75, 19.08)),
            ((-0.37, 29.78), (5.75, 18.89)),
            (238, (12.6, 17.6)),
        ],
        1,
        0.75,
        0.2,
        0.3,
        1.3,
    ),
    (
        "SP",
        681,
        [
            (238, (12.6, 17.6)),
            (331, (14.9, 17.4)),
            (553, (29.73, 17.5)),
            (647, (64.3, 3.75)),
            (677, (66.7, 2.8)),
            (691, (68.7, 2.05)),
            (699, (70.5, 1.38)),
        ],
        1,
        1.9,
        0.25,
        0.4,
        1.2,
    ),
    (
        "NP",
        681,
        [(498, (19.54, 11.22)), (501, (20.2, 11.9)), (542, (29.95, 11.1)), (646, (63.4, -7.95)), (657, (65.2, -9.0))],
        -1,
        1.6,
        0.25,
        0.4,
        1.2,
    ),
    ("L", 681, [(520, (23.8, -44.4)), (560, (25.05, -24.1)), (570, (25.2, -21.2))], -1, 0.6, 0.12, 0.3, 1.35),
    ("I", 885, [(74, (-0.3, -27.4)), (61, (-5.2, -42.0))], -1, 0.75, 0.15, 0.3, 1.3),
    (
        "O",
        885,
        [(3, (-27.8, -32.9)), (20, (-21.0, -33.1)), (61, (-5.2, -42.0)), (87, (24.9, -44.35))],
        -1,
        0.75,
        0.12,
        0.35,
        1.3,
    ),
    (
        "E",
        846,
        [
            (20, (32.5, -44.5)),
            (59, (35.66, -10.6)),
            (54, (35.55, -7.3)),
            (16, (31.2, 1.9)),
            (12, (28.85, 6.7)),
            (8, (24.6, 8.1)),
            (4, (21.2, 9.4)),
            (1, (18.9, 10.4)),
        ],
        -1,
        1.0,
        0.15,
        0.3,
        1.3,
    ),
    # the floors' rims: on Days's corners, no bulge
    (
        "R1",
        681,
        [
            (68, (-9.72, -1.94)),
            (76, (-8.20, 4.66)),
            (146, (-1.44, 9.42)),
            (192, (7.31, 9.42)),
            (329, (13.48, 3.25)),
            (343, (13.48, 1.9)),
            (328, (13.48, -5.48)),
            (230, (9.06, -11.22)),
            (186, (6.06, -11.86)),
            (160, (2.94, -12.53)),
            (100, (-3.38, -7.77)),
        ],
        1,
        0.55,
        0.55,
        0,
        1.0,
    ),
    (
        "R2",
        681,
        [
            (81, (-7.30, -12.0)),
            (159, (1.98, -19.97)),
            (324, (13.09, -19.50)),
            (479, (20.12, -8.80)),
            (457, (14.7, 0.8)),
        ],
        1,
        0.5,
        0.5,
        0,
        1.0,
    ),
    ("R3", 681, [(57, (-13.55, -6.19)), (67, (-9.95, -1.85))], 1, 0.4, 0.4, 0, 1.0),
    ("R4", 681, [(81, (-7.30, -12.0)), (100, (-3.38, -7.77))], 1, 0.3, 0.3, 0, 1.0),
]
# steps, and other single corners: KH1 x z -> Days
AT = lambda n, *ks: [(k, (k[0] + D[n][0], k[1] + D[n][1])) for k in ks]
WELL = [(13.15, 19.2), (12.1, 18.4), (11.9, 16.99), (12.14, 16.55), (12.49, 16.2), (13.34, 15.66)]


def pins():
    return (
        PIN
        + [((15.95, 26.96), west(-3.2)), ((15.82, 28.27), west(-0.6)), ((16.19, 30.32), west(3.0))]
        + AT("east", (17.0, 14.4), (16.33, 8.02))
        + AT("arch", (6.17, 22.49), (7.17, 21.06))
        + [((8.77, 22.15), (20.2, 8.9))]
        + [(k, (30.6 + 0.8 * (k[0] - 13.55), -1.6 + 0.8 * (k[1] - 17.65))) for k in WELL]
    )


PIN = [
    ((18.2, 25.6), (67.5, -8.0)),
    ((-21.2, 4.3), (-26.3, -15.9)),
    ((18.75, 23.5), (63.7, -11.6)),
    ((-2.55, 11.35), (5.42, -9.0)),
    ((-0.55, 11.80), (8.33, -8.31)),
]


def box(x0, z0, x1, z1):
    return [
        (x0, z0),
        ((x0 + x1) / 2, z0),
        (x1, z0),
        (x1, (z0 + z1) / 2),
        (x1, z1),
        ((x0 + x1) / 2, z1),
        (x0, z1),
        (x0, (z0 + z1) / 2),
    ]


def ring(x, z, r, n=8):
    return [(x + r * np.cos(a), z + r * np.sin(a)) for a in np.arange(n) * 2 * np.pi / n]


# patches of ground moved whole: (name, KH1 outline, its place, Days's place, size, turn)
D = dict(
    tower=(0.2, -9.2),
    housea=(-6.0, -17.85),
    houseb=(-3.95, -16.9),
    spiral=(-1.8, -26.8),
    fountain=(6.79, -17.92),
    hut=(15.5, -17.25),
    arch=(11.55, -11.8),
    east=(16.75, -21.9),
    tall=(9.6, -30.4),
    guill=(7.3, -21.25),
)
PATCH = [
    ("tower", box(-17.3, 23.5, -9.5, 28.4), D["tower"], 1),
    ("housea", box(-19.8, 3.6, -14.7, 8.7), D["housea"], 1),
    ("houseb", box(-23.3, 10.3, -16.7, 17.0), D["houseb"], 1),
    ("fountain", ring(-3.76, 14.99, 2.2), D["fountain"], 1),
    ("hut", ring(8.6, 18.45, 1.9), D["hut"], 1),
    ("east", box(9.7, 6.8, 15.0, 14.4), D["east"], 1),
    ("tall", box(-1.9, -12.0, 2.3, -7.6), D["tall"], 1),
    ("guill", box(-0.4, 5.0, 2.7, 7.0), D["guill"], 1),
]
# the entrance court: KH1's floor outline (x z), Days's (room 4)
KC = np.array([21.1, 28.27])
TC = np.array(R4(0, 0))
COURT = [
    ((20.5, 24.0), (-5.2, -8.9)),
    ((22.3, 24.8), (-0.6, -10.4)),
    ((23.7, 25.7), (3.3, -10.7)),
    ((24.3, 27.0), (8.6, -6.9)),
    ((24.83, 28.27), (10.6, -5.0)),
    ((24.83, 29.47), (11.0, 0.2)),
    ((24.79, 30.2), (11.2, 3.4)),
    ((24.64, 30.77), (9.0, 7.0)),
    ((23.71, 31.94), (6.0, 11.6)),
]
# its south side, past KH1's wall's broken end, which stands where Days's wall stops: bank, KH1 x z -> Days
SOUTH = [
    ((22.48, 32.95), (70.6, 0.95)),
    ((23.1, 32.44), (78.0, 0.95)),
    ((23.91, 33.5), (78.6, 2.2)),
    ((23.85, 35.98), (78.6, 5.0)),
    ((23.2, 35.4), (73.0, 4.8)),
    ((23.1, 38.71), (75.5, 8.5)),
    ((24.6, 38.2), (81.0, 8.2)),
]


# the disc's west edge, where the path's paving ends (x' -12.5 in the paving's own axes, court.py)
def west(y):
    a = np.radians(-24.2)
    R = np.array([[np.cos(a), np.sin(a)], [-np.sin(a), np.cos(a)]])
    return tuple(R.T @ np.array([-12.5, y]) + TC)


def mesh_points():
    """control points: KH1 x z -> Days x z, and the edges to keep"""
    pts = {}
    edges = []
    order = {}
    used = defaultdict(list)
    names = {}
    for name, c, anc, side, out, inn, bulge, thick in SEC:
        A = [(W[c][a] if not isinstance(a, tuple) else a, t) for a, t in anc]
        for (ka, ta), (kb, tb) in zip(A, A[1:]):
            p = np.array(path(G[c], ka, kb), float)
            ta, tb = np.array(ta, float), np.array(tb, float)
            s = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]
            s[-1]
            ch = (p[-1] - p[0]) / np.hypot(*(p[-1] - p[0]))
            nk = np.array([-ch[1], ch[0]]) * 1.0
            tt = (tb - ta) / np.hypot(*(tb - ta))
            nt = np.array([-tt[1], tt[0]])
            used[name].append((c, p, s, ta, tb, nk, nt, side, out, inn, bulge, thick))
        names[name] = A
    for name, secs in used.items():
        for c, p, s, ta, tb, nk, nt, side, out, inn, bulge, thick in secs:
            chain = []
            for v in G[c]:
                q = np.array(v)
                best = None
                for i in range(len(p) - 1):
                    e = p[i + 1] - p[i]
                    l = np.hypot(*e)
                    u = ((q - p[i]) @ e) / l / l
                    uc = np.clip(u, 0, 1)
                    r = q - (p[i] + uc * e)
                    d = np.hypot(*r)
                    nn = np.array([-e[1], e[0]]) / l
                    o = r @ nn * side
                    if best is None or d < best[0] - 1e-6:
                        best = (d, s[i] + uc * l, o, i, u, d)
                d, at, o, i, u, _ = best
                if not (-inn <= (np.copysign(d, o) if d > 1e-6 else 0) <= out):
                    continue
                if (i == 0 and u < -0.6) or (i == len(p) - 2 and u > 1.6):
                    continue
                f = at / s[-1]
                mid = p[i] + (p[i + 1] - p[i]) * np.clip(u, 0, 1)
                dev = (
                    mid
                    - p[0]
                    - ((mid - p[0]) @ ((p[-1] - p[0]) / np.hypot(*(p[-1] - p[0]))))
                    * (p[-1] - p[0])
                    / np.hypot(*(p[-1] - p[0]))
                ) @ nk
                t = ta + (tb - ta) * f + nt * (bulge * dev + thick * (d if o > 0 else -d) * side)
                if v not in pts or order[v] > d:
                    pts[v] = tuple(t)
                    order[v] = d
                if d < 0.02:
                    chain.append((at, v))
            chain.sort()
            edges += [(a[1], b[1]) for a, b in zip(chain, chain[1:]) if a[1] != b[1]]
    # (near corners one: the anchors first, then the nearest to their line)
    fixed = {tuple(np.round(k, 2)): t for A in names.values() for k, t in A}
    kept = {}
    for v, t in sorted(
        list(fixed.items()) + [(v, t) for v, t in pts.items() if v not in fixed],
        key=lambda q: -1 if q[0] in fixed and q[1] is fixed[q[0]] else order.get(q[0], 0),
    ):
        if v in kept:
            continue
        if v not in fixed and any(abs(q[0] - v[0]) < 0.17 and np.hypot(q[0] - v[0], q[1] - v[1]) < 0.17 for q in kept):
            continue
        kept[v] = tuple(t)
    near = lambda v: v if v in kept else min(kept, key=lambda q: np.hypot(q[0] - v[0], q[1] - v[1]))
    edges = [(near(a), near(b)) for a, b in edges]
    edges = list({e for e in edges if e[0] != e[1]})
    pts = kept

    def add(k, t, near=0.05):
        k = tuple(np.round(k, 3))
        for q in pts:
            if abs(q[0] - k[0]) < near and abs(q[1] - k[1]) < near:
                return q
        pts[k] = tuple(t)
        return k

    for k, t in pins():
        add(k, t)
    for n, o, d, s in PATCH:
        c = np.mean(o, axis=0)
        ks = [add(q, c + (np.array(q) - c) * s + np.array(d)) for q in o]
        edges += list(zip(ks, ks[1:] + ks[:1]))
        add(c, c + np.array(d))
    prev = None
    add(KC, TC)
    for k, t in COURT:
        k = np.array(k)
        t = np.array(R4(*t))
        q = add(k, t)
        if prev:
            edges.append((prev, q))
        prev = q
        u = (k - KC) / np.hypot(*(k - KC))
        w = (t - TC) / np.hypot(*(t - TC))
        if k[0] > 22 or k[1] > 33.15:
            add(k + u * 2.6, t + w * 4.2)
            add(k + u * 5, t + w * 8)
    for k, t in SOUTH:
        add(k, t)
    edges += [(prev, (23.1, 32.44)), ((23.1, 32.44), (22.48, 32.95))]
    # the far land: turned with the path's bend about the court's side, less and less to the other
    for i, a in enumerate(np.arange(24) * np.pi / 12):
        u = np.array([np.cos(a), np.sin(a)])
        g = ((1 + np.cos(a - np.radians(53))) / 2) ** 2
        for r in (48, 106) if i % 2 == 0 else (48,):
            k = u * r
            q = (k - KC) * 1.9
            add(k, g * (TC + [CS * q[0] - SN * q[1], SN * q[0] + CS * q[1]]) + (1 - g) * (1.55 * k + [8.725, -25.475]))
    return pts, edges


def mesh():
    pts, edges = mesh_points()
    for it in range(40):
        K = np.array(list(pts))
        tri = Delaunay(K)
        E = set()
        for f in tri.simplices:
            for a, b in ((0, 1), (1, 2), (2, 0)):
                E.add((min(f[a], f[b]), max(f[a], f[b])))
        I = {k: i for i, k in enumerate(pts)}
        new = []
        miss = 0
        for a, b in edges:
            if a not in I or b not in I:
                continue
            i, j = I[a], I[b]
            if (min(i, j), max(i, j)) in E or np.hypot(a[0] - b[0], a[1] - b[1]) < 0.45:
                new.append((a, b))
                continue
            miss += 1
            m = tuple(np.round((np.array(a) + b) / 2, 3))
            if m not in pts:
                pts[m] = tuple((np.array(pts[a]) + pts[b]) / 2)
            new += [(a, m), (m, b)]
        edges = new
        if not miss:
            break
    K = np.array(list(pts))
    T = np.array(list(pts.values()))
    F = Delaunay(K).simplices
    ar = lambda P: (
        (P[:, 1, 0] - P[:, 0, 0]) * (P[:, 2, 1] - P[:, 0, 1]) - (P[:, 2, 0] - P[:, 0, 0]) * (P[:, 1, 1] - P[:, 0, 1])
    )
    a = ar(K[F])
    F = F[abs(a) > 1e-5]
    a = ar(K[F])
    F[a < 0] = F[a < 0][:, ::-1]
    return K, T, F


class Put:
    def __init__(s, K, T, F):
        s.K, s.T, s.F = K, T, F
        A = K[F]
        s.a = A[:, 0]
        e1, e2 = A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]
        s.e1, s.e2 = e1, e2
        s.det = e1[:, 0] * e2[:, 1] - e1[:, 1] * e2[:, 0]

    def shares(s, p):
        q = np.asarray(p) - s.a
        u = (q[:, 0] * s.e2[:, 1] - q[:, 1] * s.e2[:, 0]) / s.det
        v = (s.e1[:, 0] * q[:, 1] - s.e1[:, 1] * q[:, 0]) / s.det
        m = np.minimum(np.minimum(u, v), 1 - u - v)
        i = int(np.argmax(m))
        return i, np.array([1 - u[i] - v[i], u[i], v[i]])

    def __call__(s, p, V=None):
        i, b = s.shares(p)
        return b @ (s.T if V is None else V)[s.F[i]]
