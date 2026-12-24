"""Wonderland's room 4 (aw_08, collision #13) on KH1's aw00_08: both settings files from one table of pieces.

Reads (../make.py makes it) KH1's map, groups 1fff, as it is drawn unfitted (tea.txt), and tea_glue.py's lines
(tea_glue.txt), left out where that is not made yet: it goes by what these settings draw without them. Places in KH1's map units
(`src`, boxes) and in the room's own (`dst`, sizes); map -> room: X = -s z + tx, Z = s x + tz.
"""

import collections
from pathlib import Path
import numpy as np
from lib import MADE

S, T = (1.789, 1.66, 1.975), (-0.656, 0, 0.325)


def toroom(p):
    p = np.asarray(p, float)
    return np.stack([-S[2] * p[..., 2] + T[0], S[1] * p[..., 1] + T[1], S[0] * p[..., 0] + T[2]], -1)


def tomap(q):
    q = np.asarray(q, float)
    return np.stack([(q[..., 2] - T[2]) / S[0], (q[..., 1] - T[1]) / S[1], -(q[..., 0] - T[0]) / S[2]], -1)


g = lambda v: f"{v:.4f}".rstrip("0").rstrip(".") if abs(v) > 5e-5 else "0"
DUMP, NAMES = [], {}
for line in open("tea.txt"):
    w = line.split()
    if len(w) > 19 and int(w[1]) >= 0:
        NAMES[w[0].split("/")[-1].split(".")[0]] = int(w[1])
        DUMP.append((int(w[1]), int(w[2]), np.array(w[5:20], float).reshape(3, 5)[:, :3]))
used = np.zeros(len(DUMP), bool)
draw, solid = [], []


def comps(tris, eps=3e-3):
    ids, par, owner, G = {}, [], [], collections.defaultdict(list)

    def f(i):
        while par[i] != i:
            par[i] = par[par[i]]
            i = par[i]
        return i

    for t in tris:
        k = []
        for p in t:
            q = tuple(np.round(p / eps).astype(int))
            if q not in ids:
                ids[q] = len(par)
                par.append(ids[q])
            k.append(ids[q])
        a = f(k[0])
        par[f(k[1])] = a
        par[f(k[2])] = a
        owner.append(k[0])
    for i, o in enumerate(owner):
        G[f(o)].append(i)
    return list(G.values())


def part(note, box, tex, src, dst, scale, knots=None, coll=None, gone=False, tail="", order=1):
    """The joined pieces of `tex` wholly in `box`, map place `src` to the room's `dst`, sized `scale` (room x y z a map
    unit). `knots`: {room axis: [(place after the move, where it goes)]}. `coll`: the box its collision's joined pieces
    lie wholly in, if any (`order`: the lower first)."""
    tex = {NAMES[t] for t in tex}
    I = [i for i, r in enumerate(DUMP) if r[0] in tex and not used[i]]
    a, b = np.array(box[:3]) - 0.003, np.array(box[3:]) + 0.003
    n, lo, hi = 0, [], []
    for c in comps([DUMP[i][2] for i in I]):
        v = np.concatenate([DUMP[I[i]][2] for i in c])
        if (v.min(0) >= a).all() and (v.max(0) <= b).all():
            lo.append(v.min(0))
            hi.append(v.max(0))
            n += len(c)
            for i in c:
                used[I[i]] = True
    assert n, note
    lo, hi = np.min(lo, 0), np.max(hi, 0)
    print(f"{note}: {n} triangles, {lo.round(2)} {hi.round(2)}")
    body = (
        " ".join(g(v) for v in (*src, *tomap(dst)))
        + " 0 scale "
        + " ".join(g(v) for v in (scale[2] / S[0], scale[1] / S[1], scale[0] / S[2]))
    )
    for ax, pairs in (knots or {}).items():
        i = {"x": 0, "y": 1, "z": 2}[ax]
        j = {0: 2, 1: 1, 2: 0}[i]
        pts = []
        for p in pairs:
            q = np.zeros((2, 3))
            q[0][i], q[1][i] = p
            m = tomap(q)
            pts.append((m[0][j], m[1][j]))
        body += " knots " + "xyz"[j] + " " + " ".join(f"{g(p)} {g(q)}" for p, q in sorted(pts))
    body += tail
    words = " ".join(g(v) for v in (*(lo - 0.004), *(hi + 0.004)))
    draw.append(
        f"# {note}\nmove_part {words} {body} joined"
        + (" gone" if gone else "")
        + " tex "
        + " ".join(map(str, sorted(tex)))
    )
    if coll:
        solid.append(
            (
                order,
                f"# {note}\nmove_part {' '.join(g(v) for v in coll)} {body} joined pieces" + (" gone" if gone else ""),
            )
        )


# --- the backdrop ring and the trees' cards a hand before it: as KH1 has them, one piece no pin bends (bent, the
# ring's large faces came before the trees and hid halves of them)
SCENERY = "-45d00 -55d00 -65d00 -75d00 -85d00 -95d00 -a5d00 -b5d00 -c5d05".split()
part(
    "the backdrop and its trees",
    (-9.6, -1, -9.6, 9.6, 12, 9.6),
    SCENERY,
    (0, 0, 0),
    (T[0], 0, T[2]),
    (S[2], S[1], S[0]),
)
# Its west corners out behind Days's hedges: KH1's ring (map x z) -> the room's X Z; a tree's corners along
# the stretch of ring behind them (the ring left bulging outward everywhere: a card across a dent would go behind it)
RING = [
    ((0, 8.9), None),
    ((2.5, 8.8), None),
    ((4.5, 8.7), (-17.84, 9)),
    ((7.1, 7.9), (-17.6, 15.5)),
    ((7.4, 4.8), (-10.1, 15.65)),
    ((8.3, 2.2), (-5, 15.6)),
    ((8.3, 0), (-0.7, 15.5)),
    ((8.3, -4.5), None),
    ((7.5, -7.1), None),
    ((6.2, -8.4), None),
    ((0, -8.4), None),
    ((-8.5, -8.4), None),
    ((-8.5, -4.5), (8.2, -15.1)),
    ((-8.5, 0), (-0.7, -15.3)),
    ((-8.3, 2.6), (-5.8, -15.38)),
    ((-7.4, 5.1), (-10.7, -15.42)),
    ((-7, 7.5), (-17.6, -15.3)),
    ((-4.5, 8.7), (-17.84, -8.5)),
    ((-2.5, 8.8), None),
    ((0, 8.9), None),
]
ring = np.array([a for a, _ in RING], float)
ring_by = np.array([np.subtract(tomap((b[0], 0, b[1]))[[0, 2]], a) if b else (0, 0) for a, b in RING])
OWN = {NAMES[t] for t in ("-45d00", "-55d00", "-65d00", "-75d00", "-b5d00", "-c5d05")}
exact = {tuple(np.round(c[[0, 2]], 1) + 0.0): c[[0, 2]] for t_, _, v in DUMP if t_ in OWN for c in v}
ring = np.array([exact.get(tuple(a), a) for a in ring])  # (its corners as the file has them, not to a tenth)
BACK = {}
new = ring + ring_by
N_ = len(ring) - 1  # (the first corner again at the end)


def lay(q):  # its place along the ring, as far before it as KH1's: at a corner, as far before both of its sides
    best = None
    for i in range(N_):
        a, b, a2, b2 = ring[i], ring[i + 1], new[i], new[i + 1]
        L_ = np.hypot(*(b - a))
        u, u2 = (b - a) / L_, (b2 - a2) / np.hypot(*(b2 - a2))
        n, n2 = np.array([-u[1], u[0]]), np.array([-u2[1], u2[0]])
        k = float((q - a) @ u / L_)
        off = float((q - a) @ n)
        if not -0.01 <= k <= 1.01 or abs(off) >= 0.75 or best and abs(off) >= best[0]:
            continue
        to = a2 + k * (b2 - a2) + off * n2
        if min(abs(k), abs(1 - k)) * L_ < 0.06 + abs(off):
            c = i if k < 0.5 else i + 1
            p_, q_ = (i - 1) % N_ if k < 0.5 else i, i if k < 0.5 else (i + 1) % N_
            M, r = [], []
            for j in (p_, q_):
                w, w2 = ring[j + 1] - ring[j], new[j + 1] - new[j]
                w, w2 = w / np.hypot(*w), w2 / np.hypot(*w2)
                M.append((-w2[1], w2[0]))
                r.append((q - ring[c % N_]) @ (-w[1], w[0]))
            if abs(np.linalg.det(M)) > 0.02:
                to = new[c % N_] + np.linalg.solve(M, r)
        best = (abs(off), tuple(to))
    return best[1] if best else None


ring_at = {tuple(np.round(a, 1) + 0.0): n - a for a, n in zip(ring, new)}
for tex_, _, v in DUMP:
    if tex_ in {NAMES[t] for t in SCENERY}:
        own = tex_ in OWN
        for c in v:
            q = c[[0, 2]]
            key = tuple(np.round(q, 3))
            r_ = tuple(np.round(q, 1) + 0.0)
            if own:
                if r_ in ring_at and np.hypot(*ring_at[r_]) > 0.005:
                    BACK[key] = tuple(ring_at[r_])
            elif key not in BACK and (to := lay(q)) is not None and np.hypot(*(np.array(to) - q)) > 0.005:
                BACK[key] = tuple(np.array(to) - q)
BACK_LINE = "stretch_corners " + " ".join(
    g(v) for q, by in sorted(BACK.items()) for v in (*q, q[0] + by[0], 0, q[1] + by[1])
)
print("backdrop corners moved", len(BACK))
# --- the house: KH1's at 1.31, which puts its door, window, shutter, balcony and roof on Days's all at once
HOUSE = "-d5d00 -c5d00 -c5d01 -c5d02 -c5d03 -c5d04 -e5d07 -e5d08 -15d00 -25d00 -35d00 -5d00 -b7b92 -e5d01".split()
HS, HX, HZ = 1.31, 3.62, -4.05  # room X = -1.31 z + 3.62, Z = 1.31 x - 4.05
hplace = lambda p: (-HS * p[2] + HX, HS * p[1], HS * p[0] + HZ)
HBOX = (-8.7, -0.01, -8.75, -3.9, 10, 0.8)
part(
    "the house, its step, balcony and roof",
    HBOX,
    HOUSE,
    (0, 0, 0),
    (HX, 0, HZ),
    (HS,) * 3,
    coll=(-8.9, -0.35, -8.75, -3.9, 10.6, 0.8),
    order=2,
)
# --- the flowered bush (group 12), by the house's left corner, clear of it (Days's, at 4.7 -13.03, stands in its wall)
BUSH = (3.6, -0.02, -13.03)
v = np.concatenate([r[2] for r in DUMP if r[1] == 12])
lo, hi = v.min(0), v.max(0)
print("bush", lo, hi)
part(
    "the flowered bush",
    (*lo, *hi),
    ["-e5d09", "-e5d0a", "-d5d05"],
    ((lo[0] + hi[0]) / 2, lo[1], (lo[2] + hi[2]) / 2),
    BUSH,
    (1.41 / (hi[2] - lo[2]), 2.56 / (hi[1] - lo[1]), 1.32 / (hi[0] - lo[0])),
    coll=(-8.1, -0.1, -1.3, -6.3, 3.1, 0.6),
    order=0,
)
# --- the Hatter's portrait (group 4) and the notice (group 8) over the table's end
part(
    "the portrait",
    (-1.45, 0.7, -8.1, 1.45, 2.2, -7.9),
    ["-125d00"],
    (0, 0.74, -8),
    (14.86, 0.90, 0.31),
    (1, 2.16 / 1.45, 3.14 / 2.88),
)
part(
    "the notice",
    (1, 1.9, -8.1, 2.3, 3.2, -7.9),
    ["-d5d07"],
    (1.66, 1.95, -7.99),
    (14.86, 2.80, 2.59),
    (1, 1.27 / 1.2, 1.12 / 1.2),
)
# --- the lanterns on Days's, at their own shape, and their ropes to Days's corners
KX = [(-8.65, 16.2), (-3.43, 2.0), (-3.22, 1.4), (-1.8, -0.04), (-0.97, -1.35), (4.59, -14.4)]  # map z -> room X
KZ = [
    (-8.82, -15.6),
    (-2.91, -2.75),
    (-2.17, -2.1),
    (-1.24, -1.18),
    (0.275, 0.15),
    (1.24, 0.95),
    (7.38, 14.8),
]  # map x -> Z
LY, LO = 1.3, 1.45
at = lambda K, v: float(np.interp(v, [k[0] for k in K], [k[1] for k in K]))
LAMPS = [
    ((-3.31, 5.7, -1.43), (-2.51, 7.02, -0.63), 1.1),
    ((-2.57, 4.35, -1.31), (-1.77, 5.54, -0.51), 1.28),
    ((-1.62, 4.35, -2.18), (-0.85, 5.5, -1.41), 1.2),
    ((-0.05, 4.1, -3.55), (0.6, 5.34, -2.89), 1.1),
    ((0.85, 5.85, -3.82), (1.63, 7.02, -3.04), 1.1),
]
for a, b, k in LAMPS:
    c = [(p + q) / 2 for p, q in zip(a, b)]
    a, b = [p - 0.03 for p in a], [q + 0.03 for q in b]
    part(
        "a lantern",
        (*a, *b),
        ["-e5d01", "-e5d02", "-e5d03"],
        (c[0], b[1], c[2]),
        (at(KX, c[2]), LY * b[1] + LO, at(KZ, c[0])),
        (k,) * 3,
        coll=(*[p - 0.1 for p in a], *[q + 0.1 for q in b]),
    )
part(
    "the lanterns' ropes",
    (-9, 5, -8.8, 7.6, 8.6, 4.7),
    ["-e5d00"],
    (0, 0, 0),
    (T[0], LO, T[2]),
    (S[2], LY, S[0]),
    {"x": [(-S[2] * a + T[0], b) for a, b in KX], "z": [(S[0] * a + T[2], b) for a, b in KZ]},
    coll=(-9, 4.1, -8.8, 7.6, 10.1, 4.7),
    order=3,
)

# --- the plan: KH1's hedges, beds and paths on Days's, each corner pinned (KH1's map x z -> the room's X Z)
PINS = [  # the gate's hedge and its way through
    ((-2, 5.9), (-12.38, -3.9)),
    ((2, 5.9), (-12.38, 4.5)),
    ((-1.25, 5.9), (-12.38, -1.75)),
    ((1.25, 5.9), (-12.38, 2.38)),
    ((-1.25, 8), (-16.5, -1.75)),
    ((1.25, 8), (-16.5, 2.38)),
    ((-3, 5.75), (-12.28, -5.8)),
    ((3, 5.75), (-12.28, 6.5)),
    ((-4, 5.5), (-12.13, -7.8)),
    ((4, 5.5), (-12.13, 8.5)),
    ((-5, 5.25), (-11.97, -9.8)),
    ((5, 5.25), (-11.97, 10.5)),
    ((-6, 5), (-11.82, -11.8)),
    ((6, 5), (-11.82, 12.4)),
    ((-7, 5.08), (-11.66, -13.9)),
    ((7, 5.01), (-11.66, 14.55)),
    # the south side to its corner, and the hedge the table's end stands by
    ((7.5, 3.49), (-8.2, 14.63)),
    ((8, 2), (-4.9, 14.63)),
    ((8, 0), (-1.2, 14.63)),
    ((8, -2), (2.8, 14.63)),
    ((6, -3), (4.71, 10.83)),
    ((6, -2), (2.66, 10.83)),
    ((7, -2), (2.66, 12.7)),
    ((7, -2.5), (3.69, 12.7)),
    ((6, -4), (6.76, 10.83)),
    ((5.75, -5), (8.75, 10.5)),
    ((5.5, -6), (10.7, 10.05)),
    ((4.75, -7), (13.0, 8.9)),
    ((4, -8), (15.14, 7.75)),
    # the east end, square behind the house, and the north side run on behind it
    ((-4, -8), (15.14, -7.4)),
    ((-6, -7.61), (14.3, -12.1)),
    ((-8, -1), (5.4, -14.4)),
    ((-8, 0), (3.2, -14.2)),
    # where KH1's hedge and lawn meet its house: its east wall's back corner, the wall's foot at its front
    ((-8, -6), hplace((-8, 0, -6))[::2]),
    ((-6.8, -6), hplace((-6.8, 0, -6))[::2]),
    ((-8, 2), (-2.8, -14)),
    ((-7.56, 3.79), (-8.4, -14)),
    # the paths: their inner edge, the lawn's, and their outer one
    ((-1.19, 5), (-10.4, -1.85)),
    ((1.19, 5), (-10.4, 2.5)),
    ((-1.25, 3.25), (-7.82, -1.88)),
    ((1.25, 3.25), (-7.82, 2.55)),
    ((-4, 2), (-6.1, -7.09)),
    ((4, 2), (-6.1, 7.76)),
    ((-5, 0), (-1.25, -8.6)),
    ((5.5, 0), (-1.25, 9.28)),
    ((-5, -2), (3.3, -8.0)),
    ((5.5, -2), (3.0, 8.75)),
    ((-5, -4), (7.4, -7.41)),
    ((4.75, -4), (7.4, 8.08)),
    ((-5, -6), (11.2, -7.5)),
    ((4.75, -6), (11.2, 8.15)),
    ((0, 1.5), (-5.2, 0.33)),
    ((-2, 1.4), (-5.1, -4.2)),
    ((2, 1.4), (-5.1, 4.86)),
    ((-3, 0), (-2.17, -5.54)),
    ((3.38, 0), (-2.17, 6.22)),
    ((-3, -2), (3.3, -5.0)),
    ((3.38, -2), (3.3, 5.65)),
    ((-3, -4), (7.4, -4.5)),
    ((2.69, -4), (7.4, 5.17)),
    ((-3, -6), (11.2, -4.4)),
    ((2.69, -6), (11.2, 5.06)),
]
P = np.array([[*a, *tomap((b[0], 0, b[1]))[[0, 2]]] for a, b in PINS])
PLAN = (-9.6, -9.6, 9.6, 9.9)
P = np.concatenate([P, [(x, z, x, z) for x in (PLAN[0], PLAN[2]) for z in (PLAN[1], PLAN[3])]])
plate = lambda r2: np.where(r2 > 1e-18, 0.5 * r2 * np.log(np.maximum(r2, 1e-18)), 0)


def bend(P, q):  # (as days_collision_build's MapWarp::bent)
    n = len(P)
    A = np.zeros((n + 3, n + 3))
    d = P[:, None, :2] - P[None, :, :2]
    A[:n, :n] = plate((d**2).sum(-1))
    A[:n, n] = A[n, :n] = 1
    A[:n, n + 1 :] = P[:, :2]
    A[n + 1 :, :n] = P[:, :2].T
    w = np.linalg.solve(A, np.concatenate([P[:, 2:] - P[:, :2], np.zeros((3, 2))]))
    d = q[:, None] - P[None, :, :2]
    by = plate((d**2).sum(-1)) @ w[:n] + w[n] + q @ w[n + 1 :]
    return q + by


X, Z = np.meshgrid(np.arange(-8, 8.1, 0.2), np.arange(-8, 8.1, 0.2))
q = np.stack([X.ravel(), Z.ravel()], 1)
jx, jz = (bend(P, q + [0.01, 0]) - bend(P, q)) / 0.01, (bend(P, q + [0, 0.01]) - bend(P, q)) / 0.01
det = jx[:, 0] * jz[:, 1] - jx[:, 1] * jz[:, 0]
print("bend area factor", det.min().round(2), det.max().round(2), q[det < 0.3].round(1).tolist()[:12])
STRETCH = f"stretch_pins {' '.join(map(g, PLAN))} 0.6 " + " ".join(g(v) for p in P for v in p)

# --- the stone path, sunk as Days's is: KH1's is level with the lawn. Its edge strips' middle row (the last of the grass)
# put on Days's edge, the row inside it on the foot of Days's slope, what is inside sunk with it
SUNK = -0.326171875  # (Days's collision; its drawing's is -0.37)
EDGES = {  # Days's lines (X Z), the edge's and the foot's: the outer, its mirror, the lawn's; run on past both ends
    "edge": [
        [(-14, -1.79), (-11.82, -1.82), (-7.82, -1.88), (-6.1, -7.09), (-1.25, -8.6), (7.4, -7.41), (16.93, -7.7)],
        [(-14, 2.46), (-11.82, 2.49), (-7.82, 2.55), (-6.1, 7.76), (-1.25, 9.28), (7.4, 8.08), (16.93, 8.37)],
        [
            (16.93, -4.29),
            (7.4, -4.5),
            (-2.17, -5.54),
            (-4.5, -4.09),
            (-4.5, 4.76),
            (-2.17, 6.22),
            (7.4, 5.17),
            (16.93, 4.96),
        ],
    ],
    "foot": [
        [(-14, -1.40), (-11.82, -1.47), (-7.62, -1.61), (-5.88, -6.87), (-1.23, -8.33), (7.38, -7.14), (16.66, -7.42)],
        [(-14, 2.07), (-11.82, 2.14), (-7.62, 2.28), (-5.88, 7.54), (-1.23, 9.0), (7.38, 7.81), (16.66, 8.09)],
        [
            (16.66, -4.57),
            (7.42, -4.77),
            (-2.23, -5.83),
            (-4.78, -4.25),
            (-4.78, 4.92),
            (-2.23, 6.5),
            (7.42, 5.44),
            (16.66, 5.24),
        ],
    ],
}


def onto(q, lines, flat=False):  # the nearest place of those lines' (one of their corners when near it)
    best = (9e9, q)
    for line in lines:
        for i, c in enumerate(line):
            d = np.hypot(*np.subtract(c, q))
            if d < 0.5 and not flat:
                best = min(best, (d * 0.5, c))
            if i:
                a, b = np.array(line[i - 1], float), np.array(c, float)
                k = (q[0] - a[0]) / (b[0] - a[0]) if flat else (np.array(q) - a) @ (b - a) / ((b - a) @ (b - a))
                if flat and abs(b[0] - a[0]) < 0.01 or not 0 <= k <= 1:
                    continue
                w = a + k * (b - a)
                best = min(best, (np.hypot(*(w - q)), tuple(w)))
    return best


kinds = collections.defaultdict(set)
for (tex, group, v), u in zip(DUMP, used):
    if not u and abs(v[:, 1]).max() < 0.02:
        for c in v:
            kinds[tuple(np.round(c[[0, 2]], 3))].add(list(NAMES)[list(NAMES.values()).index(tex)])
CORNERS = []
for c, k in sorted(kinds.items()):
    at_ = bend(P, np.array([c], float))[0]
    x, _, z = toroom((at_[0], 0, at_[1]))
    end = x > 14.9
    if "-f5d00" not in k:
        continue
    edge = "-5d04" in k
    d, to = onto((x, z), EDGES["edge" if edge else "foot"], end) if "-b7b93" in k else (0, (x, z))
    up = 0 if edge else SUNK
    if edge and x < -12 and -1.6 < z < 2.2:  # (the path's end, under the steps)
        up, to = SUNK, (x, z)
    if (
        end and min(abs(z + 7), abs(z - 7.3)) < 1 or x < -11 and abs(z - 0.32) < 0.5
    ):  # (against the hedge's end, at its own corner)
        to = (x, z)
    if np.hypot(to[0] - x, to[1] - z) > 1.2:
        print("far:", (round(x, 2), round(z, 2)), k, to)
    m = tomap((to[0], 0, to[1]))
    CORNERS.append((at_[0], at_[1], m[0], up / S[1], m[2]))
    print(
        f"path {x:.2f} {z:.2f} {'edge' if edge else 'foot' if '-b7b93' in k else 'in'} -> {to[0]:.2f} {up:.2f} {to[1]:.2f}"
    )
for x, z in (
    (-11.83, -1.12),
    (-11.83, 1.76),
    (-11.24, -1.76),
    (-11.24, 2.4),
    (12.79, 8.07),
    (13.86, 7.57),
):  # beds' feet beside it
    m = tomap((x, 0, z))
    CORNERS.append((m[0], m[2], m[0], SUNK / S[1], m[2]))
line_ = lambda C: "stretch_corners y -0.03 0.03 " + " ".join(g(v) for c in C for v in c)

# --- the south-east hedge, KH1's 5 high for the others' 4: as high as they are, Days's being so
BENT = " pins " + " ".join(g(v) for p in P for v in p)
part(
    "the south-east hedge, as high as the others",
    (3.9, -0.01, -8.1, 10.2, 5.5, -1.85),
    ["-5d02", "-5d01", "-e5d0d", "-e5d0b"],
    (0, 0, 0),
    (T[0], 0, T[2]),
    (S[2], S[1], S[0]),
    {"y": [(0, 0), (8.3, 6.7), (9.1, 7.35)]},
    tail=BENT,
)

# the east hedge's end, joined to it, lowered with it (4 -8; its other corners as KH1's)
e_ = bend(P, np.array([(4, -8)], float))[0]
SEWN = [
    f"stretch_corners y {g(y - 0.01)} {g(y + 0.01)} {g(e_[0])} {g(e_[1])} {g(e_[0])} {g(y * (6.7 / 8.3 - 1))} {g(e_[1])}"
    for y in (2, 4, 5)
]

# the same in the collision (its faces reach past any box): the hedge's top corners, 5 high
TOPS = [
    (4, -8),
    (4.969, -8),
    (6, -8),
    (4.75, -7),
    (7.054, -7),
    (5.5, -6),
    (7.5, -6),
    (5.75, -5),
    (7.75, -5),
    (6, -4),
    (8, -4),
    (6, -3),
    (8, -3),
    (6, -2),
    (7, -2),
    (8, -2),
    (3.975, -8),
    (5.654, -5.424),
    (5.93, -2.133),
    (6.064, -8.332),
    (7.414, -7.07),
    (7.923, -1.799),
    (8.235, -2.2),
    (8.255, -4.483),
]
b_ = bend(P, np.array(TOPS, float))
LOW = f"stretch_corners y {g(4.99)} {g(5.01)} " + " ".join(
    f"{g(x)} {g(z)} {g(x)} {g(5 * (6.7 / 8.3 - 1))} {g(z)}" for x, z in b_
)
# the north-east corner: KH1's invisible sheet across it faces away from the room (a body was drawn behind it and out of the
# map): the hedge itself
CORNER = "move_part -8.3 -0.1 -8.1 -3.5 2.1 -5.2 0 0 0 0 0 0 0 joined pieces gone"
LOW_THIN = "\n".join(
    [
        f"drop {' '.join(map(g, b))} camera"
        for b in (
            (-9.7, -9.7, 9.7, 5.3, 0.02, 1.95),
            (-9.7, 5, -1.3, 9.9, 0.02, 1.95),
            (1.3, 5, 9.7, 9.9, 0.02, 1.95),  # the beds, the table, the step
            (-5.1, -6.9, -3.6, -0.6, 3.55, 4.7),
            (-3.65, -8.8, 7.6, 4.7, 4.1, 10.1),
        )
    ]
)  # the balcony's rail, the lanterns and ropes
NE = [(15.14, -7.35), (14.31, -12.1), (11.6, -14.5)]
HEDGE = f"fence {g(-0.1)} {g(10)} " + " ".join(f"{g(m[0])} {g(m[2])}" for m in (tomap((x, 0, z)) for x, z in NE))

# --- KH1's furniture where Days has its own (each unturned, its box put on another by `knots`)
objects, places = [], []


def stand(name, at, box, lo, hi):  # (its own map place `at`, its box there, the room's X Y Z that box goes to)
    a, b = tomap(lo), tomap(hi)
    to = np.minimum(a, b), np.maximum(a, b)
    objects.append(name)
    places.append(
        f"kh1_place {name} "
        + " ".join(map(g, at))
        + " 0"
        + "".join(
            f" knots {ax} {g(box[0][i])} {g(to[0][i])} {g(box[1][i])} {g(to[1][i])}" for i, ax in enumerate("xyz")
        )
    )


TOP = 0.94  # (the table's top, as Days's collision has it)
stand("item0", (0, 0, -4.63), ((-1.39, 0, -7.98), (1.39, 0.745, -1.28)), (5.43, 0, -1.35), (14.94, TOP, 2.0))
# Days's chairs: their boxes' middle X Z and top; KH1's at their own shape in plan, as large as Days's on the mean
CHAIRS = [
    ("mo_chair1_aw10", (0, 0, -0.3), ((-0.72, -0.02, -0.69), (0.72, 1.66, 0.09)), (4.22, -0.49), (5.27, 1.14), 2.51),
    (
        "mo_chair2_aw10",
        (-2.4, 0, -6.55),
        ((-2.73, 0, -7.01), (-2.07, 1.44, -6.09)),
        (12.58, -2.22),
        (13.97, -1.29),
        2.02,
    ),
    ("mo_chair3_aw10", (-2.4, 0, -4.5), ((-2.75, 0, -4.87), (-2, 1.8, -4.13)), (9.69, -2.20), (10.70, -1.25), 2.44),
    (
        "mo_chair4_aw10",
        (-2.4, 0, -2.6),
        ((-2.81, -0.02, -2.99), (-1.99, 1.25, -2.22)),
        (6.41, -2.20),
        (7.49, -1.25),
        1.80,
    ),
    ("mo_chair5_aw10", (2.4, 0, -6.55), ((1.98, 0, -6.92), (2.8, 1.5, -6.18)), (12.83, 1.92), (13.82, 2.88), 2.17),
    ("mo_chair6_aw10", (2.4, 0, -4.5), ((2, -0.02, -4.98), (2.8, 1.59, -4.02)), (9.64, 1.91), (10.71, 2.88), 2.20),
    ("mo_chair7_aw10", (2.4, 0, -2.6), ((2, 0, -2.97), (2.78, 1.52, -2.23)), (6.45, 1.92), (7.52, 2.88), 2.38),
]
for name, at_, box, a, b, top in CHAIRS:
    k = ((b[0] - a[0]) / (box[1][2] - box[0][2]) + (b[1] - a[1]) / (box[1][0] - box[0][0])) / 2
    mx, mz, hx, hz = (
        (a[0] + b[0]) / 2,
        (a[1] + b[1]) / 2,
        k * (box[1][2] - box[0][2]) / 2,
        k * (box[1][0] - box[0][0]) / 2,
    )
    stand(name, at_, box, (mx - hx, box[0][1] * 1.3, mz - hz), (mx + hx, top, mz + hz))
    print(name, round(k, 2), round(top / box[1][1], 2))
DOOR = ((-6.9, 0.4, -3.38), (-6.66, 2.66, -1.35))
stand("o_door_aw10to08", (-6.9, 0.4, -1.35), DOOR, hplace(DOOR[0]), hplace(DOOR[1]))

# --- the collision: KH1's own, with its drawing (the house, the bush, the lanterns and ropes, the hedges, beds and
# table); beside it Days's chairs, where KH1's are drawn (KH1's have none), and Days's invisible walls about the room
# Days's walls of its chairs and its beds' fronts: x0 z0 x1 z1 y0 y1
WALLS = [
    (12.54, -2.27, 12.54, -1.09, -0.75, 1.88),
    (12.54, -2.27, 15.65, -2.27, -0.75, 2.51),
    (14.28, -2.12, 15.33, -3.29, -0.75, 1.66),
    (12.23, -1.06, 12.62, -1.44, -0.75, 0.83),
    (12.75, 1.76, 12.75, 2.93, -0.75, 1.88),
    (12.75, 2.93, 15.54, 2.93, -0.75, 2.51),
    (12.47, 1.72, 12.84, 2.1, -0.75, 0.83),
    (14.28, 2.75, 15.33, 3.91, -0.75, 1.66),
    (-10.72, -13.24, 5.33, -13.24, -0.4, 1.25),
    (-10.69, 13.87, 1.55, 13.9, -0.4, 1.25),
    (-11.66, -1.16, -10.72, -13.24, -0.4, 1.25),
    (-11.65, 1.95, -10.69, 13.87, -0.4, 1.25),
    (9.09, 9.5, 15.57, 6.69, -0.4, 1.25),
    (2.41, 9.94, 9.09, 9.5, -0.4, 1.25),
    (1.55, 13.9, 2.41, 9.94, -0.4, 1.25),
    (4.14, -0.56, 4.14, 1.18, -0.75, 3),
    (6.42, -2.27, 6.42, -1.09, -0.75, 2.29),
    (7.55, -2.27, 7.55, -1.09, -0.75, 2.29),
    (6.42, -2.27, 7.55, -2.27, -0.75, 2.29),
    (5.22, -0.5, 5.5, -0.78, -0.75, 0.83),
    (4.14, -0.56, 5.63, -0.56, -0.75, 3),
    (6.17, -1.24, 6.5, -1.58, -0.75, 0.83),
    (7.48, -1.4, 7.8, -1.09, -0.75, 0.83),
    (9.61, -2.27, 9.61, -0.87, -0.75, 2.29),
    (9.61, -2.27, 10.76, -2.27, -0.75, 2.29),
    (10.76, -2.27, 10.76, -0.87, -0.75, 2.29),
    (9.36, -0.95, 9.67, -1.21, -0.75, 0.83),
    (10.67, -1.21, 11, -0.93, -0.75, 0.83),
    (6.42, 1.76, 6.42, 2.93, -0.75, 2.29),
    (7.55, 1.76, 7.55, 2.93, -0.75, 2.29),
    (5.22, 1.13, 5.5, 1.41, -0.75, 0.83),
    (4.14, 1.18, 5.63, 1.18, -0.75, 3),
    (6.17, 1.92, 6.5, 2.2, -0.75, 0.83),
    (7.48, 2.03, 7.8, 1.76, -0.75, 0.83),
    (6.42, 2.93, 7.55, 2.93, -0.75, 2.29),
    (9.61, 1.51, 9.61, 2.93, -0.75, 2.29),
    (9.61, 2.93, 10.76, 2.93, -0.75, 2.29),
    (10.76, 1.51, 10.76, 2.93, -0.75, 2.29),
    (9.36, 1.59, 9.67, 1.89, -0.75, 0.83),
    (10.67, 1.89, 11, 1.58, -0.75, 0.83),
]
runs = collections.defaultdict(list)
fences = []
for x0, z0, x1, z1, y0, y1 in WALLS:
    runs[-0.4 if y1 == 1.25 else max(y0, -0.75), y1].append([(x0, z0), (x1, z1)])
for (y0, y1), segs in runs.items():
    segs = [list(s) for s in segs]
    chains = []
    while segs:  # (walls end to end, one line)
        c = segs.pop(0)
        grown = True
        while grown:
            grown = False
            for s in segs:
                for a, b in (s, s[::-1]):
                    if np.hypot(a[0] - c[-1][0], a[1] - c[-1][1]) < 0.021:
                        c.append(b)
                        grown = True
                    elif np.hypot(a[0] - c[0][0], a[1] - c[0][1]) < 0.021:
                        c.insert(0, b)
                        grown = True
                    if grown:
                        break
                if grown:
                    segs.remove(s)
                    break
        chains.append(c)
    for c in chains:
        line = f"fence {g(y0 / S[1])} {g(y1 / S[1])} " + " ".join(
            f"{g(m[0])} {g(m[2])}" for m in (tomap((x, 0, z)) for x, z in c)
        )
        # the beds' fronts stop bodies alone: KH1's drawn beds stop attacks, and a shadow glob hung on a front's back
        fences += [line + " bodies"] + ([line + " attacks"] if y1 != 1.25 else [])
SHELL = [
    (14.83, -14.24),
    (14.83, 11.92),
    (11.94, 14.83),
    (-14.34, 14.83),
    (-15.95, 12.46),
    (-15.95, -11.86),
    (-14.34, -14.24),
    (14.83, -14.24),
]
shell = (
    f"fence {g(5.0 / S[1])} {g(19.39 / S[1])} "
    + " ".join(f"{g(m[0])} {g(m[2])}" for m in (tomap((x, 0, z)) for x, z in SHELL))
    + " bodies"
)
# the camera's own, over the hedges: just inside the drawn backdrop (KH1's wall there is behind it in the west)
# the balcony's front closed up to its rail, as Days's is: what its climb grabs the rail by from below (KH1's is open bars)
front = (
    f"fence {g(4.2 / S[1])} {g(5.66 / S[1])} "
    + " ".join(f"{g(m[0])} {g(m[2])}" for m in (tomap((x, 0, -9.66)) for x in (4.2, 13.04)))
    + " bodies"
)
rim = f"fence {g(3.9)} {g(19.39 / S[1])} " + " ".join(f"{g(x)} {g(z)}" for x, z in new * 0.965)
ROOF = [
    (4.41, -15.17),
    (4.92, -14.36),
    (5.57, -13.33),
    (6.24, -12.4),
    (7.36, -11.67),
    (8.79, -11.47),
    (10.33, -11.7),
    (11.54, -12.46),
    (12.18, -13.91),
    (14.64, -13.91),
]
roof = (
    f"fence {g(12.9 / S[1])} {g(19.39 / S[1])} "
    + " ".join(f"{g(m[0])} {g(m[2])}" for m in (tomap((x, 0, z)) for x, z in ROOF))
    + " bodies"
)
SOLID = (
    """# the bush before the house's door, which KH1's script shows at another time
script_off 245
# Days's chairs (no KH1 piece has a collision of its own but the table): their sloping tops, then their sides
keep grounds 4 -2.4 15.8 -0.5 y 0.5 3.1
keep grounds 4 1.1 15.8 3 y 0.5 3.1
keep grounds 4 -0.8 5.7 1.4 y 0.5 3.1
# Days's beds, which one stands on against the hedges to climb them (KH1 has an invisible ramp over each: left out), and
# their fronts among the walls below
keep grounds -18.5 -16.5 18.5 16.5 y 1.2 2.2
"""
    + "\n".join(
        f"drop {' '.join(map(g, b))} unseen"
        for b in ((-9.7, -9.7, 9.7, 5.3, -0.1, 2.3), (-9.7, 5, -1.4, 9.9, -0.1, 2.3), (1.4, 5, 9.7, 9.9, -0.1, 2.3))
    )
    + """
# the ledges Days's climb grabs, KH1's file marking none: the west and south-east hedge tops, the gate's, the balcony's rail
catch -19 -17 -10.4 17 y 5.9 8.6
catch 2.3 6.5 18 17 y 5.9 8.6
catch 4.4 -10.7 12.6 -8.9 y 5.1 6.3
"""
    + "\n".join(fences)
    + "\n# Days's invisible walls about the room, over the hedges (KH1's stop a body under them)\n"
    + shell
    + "\n# the backdrop, for the camera\n"
    + rim
    + "\n# the balcony's front up to its rail, as Days's: its climb grabs the rail by it\n"
    + front
    + "\n# KH1's invisible walls over the house, at its scale short of the room's ceiling, run on up to it\n"
    + roof
    + "\n"
    + "objects aw10 0 item0\n"
    + places[objects.index("item0")]
    + "\n"
)
GLOBS = [((-7.153, 3.2, 14.0), (-7.153, 3.2, 14.0)), ((-11.2, 1.8, -5.0), (-11.31, 1.35, -4.955))]
PLACES = (
    "# mission 253's shadow globs: on the south hedge at Days's height, and on the hedge over the\n# west bed (started clear of the bed, whose top would lift it)\n"
    + "".join(f"place {' '.join(map(g, a))} {' '.join(map(g, tomap(b)))}\n" for a, b in GLOBS)
)
# KH1's slope over the steps (1.0 at X -14.88, 0 at -11.75) run on at its own pitch; the camera's under it
RAMP = [
    (*tomap((x, 0, z))[[0, 2]], *tomap((x + dx, 0, z))[[0]], SUNK / S[1], tomap((x + dx, 0, z))[2])
    for x, z, dx in (
        (-11.78, -1.83, 1.02),
        (-11.71, -0.29, 1.02),
        (-11.71, 0.93, 1.02),
        (-11.78, 2.46, 1.02),
        (-12.23, -1.72, 0.7),
        (-12.12, 2.19, 0.7),
    )
]
# a fourth step under KH1's three, Days's path being a step lower: the lowest again, one on and one down
low = [
    i
    for i, r_ in enumerate(DUMP)
    if not used[i]
    and r_[0] in (NAMES["-d5d03"], NAMES["-b7b92"])
    and r_[2][:, 1].max() < 0.205
    and r_[2][:, 2].min() > 5.5
    and r_[2][:, 2].max() < 7
    and abs(r_[2][:, 0]).max() < 1.4
]
v = np.concatenate([DUMP[i][2] for i in low])
lo, hi = v.min(0), v.max(0)
print("the lowest step", len(low), lo.round(3), hi.round(3))
src = (0, hi[1], lo[2])
dst = tomap((-12.3 + 0.95, 0.33 + SUNK, 0.315))
STEP = (
    "# a fourth step, the path a step lower\ncopy kh1map/aw00_08.bin "
    + " ".join(g(q) for q in (*(lo - 0.004), *(hi + 0.004), *src, *dst))
    + f" 0 scale {g(3.55 / 2.5 / S[0])} 1 0.993 tex {NAMES['-b7b92']} {NAMES['-d5d03']}"
)
glue = Path("tea_glue.txt")
GLUE = "# the ivy and trim as far before their hedges' faces as KH1's\n" + glue.read_text() if glue.exists() else ""
out = Path(MADE, "graphics/mi/wd")
(out / "wd_aw#14/mdl").mkdir(parents=True, exist_ok=True)
(out / "wd_aw#13").mkdir(parents=True, exist_ok=True)
FRAME = "map_frame " + " ".join(map(str, S)) + " 270 0 0 " + " ".join(map(str, T))
HEAD = Path(__file__).with_name("tea_head.txt").read_text().split("=====\n")
(out / "wd_aw#14/mdl/aw_08.kh2map.txt").write_text(
    HEAD[0]
    + "map kh1map/aw00_08.bin\nkh1_area 9\ngroups 111f\n"
    + "objects aw10 0 "
    + " ".join(objects)
    + "\n"
    + "\n".join(places)
    + "\n"
    + "\n".join(draw)
    + "\n# the hedges, beds and paths on Days's\n"
    + STRETCH
    + "\n# the east hedge's end lowered with the south-east one\n"
    + "\n".join(SEWN)
    + "\n# the backdrop's west corners behind Days's hedges, its trees with them\n"
    + BACK_LINE
    + "\n# the stone path sunk to Days's\n"
    + line_(CORNERS)
    + "\n"
    + GLUE
    + STEP
    + "\n",
    newline="\n",
)
(out / "wd_aw#13/collision.kh2map.txt").write_text(
    HEAD[1]
    + "map kh1map/aw00_08.bin\nkh1_area 9\n"
    + FRAME
    + "\n"
    + SOLID
    + "\n".join(t for _, t in sorted(solid, key=lambda o: o[0]))
    + "\n# the north-east corner: KH1's invisible sheet there, which faces away from the room, for the hedge itself\n"
    + "\n".join((CORNER, LOW_THIN, HEDGE))
    + "\n# the hedges as drawn\n"
    + STRETCH
    + "\n# the south-east hedge as high as drawn\n"
    + LOW
    + "\n# the stone path as drawn, the steps' slope run on down to it\n"
    + line_(CORNERS + RAMP)
    + "\n"
    + PLACES,
    newline="\n",
)
print(
    "left to the pins:",
    collections.Counter(list(NAMES)[list(NAMES.values()).index(r[0])] for r, u in zip(DUMP, used) if not u),
)
