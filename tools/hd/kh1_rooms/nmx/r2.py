"""r2.py: writes room 2's settings: Days's long yard walled anew on its own lines in KH1's pictures, every one of its things KH1's own piece
(Days's are KH1's 1.03 its size, slid apart in clusters: offs.py), KH1's land round it"""

import numpy as np
import os
import pickle
from kit import A, GRP, Warp, boxof, f3, flat_way, foot, half, line_pairs, move
from things import BX, T, dthings, kthings
from yard import Land, Light, Yard, ring
from lib import MADE

D_, dd = dthings("2")
K_ = kthings()
SC = 1.03
NM = np.array([str(x).split("#")[-1] for x in dd["key"]], dtype=object)
dm = lambda i: (D_[i]["lo"] + D_[i]["hi"]) / 2
SW, NW, NE, SE = (
    (-10.0, 15.2, 1.93, 4.92),
    (-9.95, -14.23, 1.81, 4.38),
    (9.78, -14.25, 3.26, 6.45),
    (9.39, 14.49, 3.77, 6.45),
)
RUNS = [
    ([(0.3, -15.16, 2.84, 5.22), (5.0, -15.26, 2.84, 5.22), NE], [(9.9, 19.2), (13.7, 19.6), (18.9, 20.3)]),
    (
        [NE, (10.12, -4.8, 2.84, 5.55), (9.9, 9.86, 3.72, 7.08), SE],
        [(18.9, 20.3), (19.2, 24.6), (19.5, 27.3), (18.0, 32.5)],
    ),
    (
        [SE, (6.62, 13.89, 3.12, 6.05), (-0.73, 14.65, 2.73, 5.59), SW],
        [(18.0, 32.5), (14.6, 32.2), (6.4, 32.3), (-0.4, 33.2)],
    ),
    ([SW, (-10.7, -4.22, 2.14, 5.09), NW], [(-0.4, 33.2), (-1.0, 26.9), (1.6, 19.5)]),
    (
        [NW, (-9.11, -15.0, 1.9, 4.3), (-2.74, -15.28, 2.76, 5.22), (-1.75, -15.22, 2.76, 5.22)],
        [(1.6, 19.5), (2.4, 19.5), (6.6, 19.3), (7.3, 19.2)],
    ),
]
y = Yard(RUNS)
g = y.g
line = y.walls([r for r in RUNS])
y.thorns(*line)
# where a place of the yard is in KH1's (its grass's light): the walls' lines, smooth between
PAIRS = [(r[:2], k) for R, K in RUNS for r, k in zip(*[(A(R)[:, :2][[0, -1]]), A(K)[[0, -1]]])] + [
    ((-6.76, -12.7), (4.0, 22.1)),
    ((-8.79, 13.77), (0.45, 31.6)),
    ((7.76, 13.04), (16.7, 31.2)),
    ((9.75, 0.08), (18.6, 25.4)),
    ((4.2, -2.2), (13.4, 23.4)),
    ((1.0, 13.3), (10.1, 31.0)),
]
BK = (
    Warp([(tuple(a), tuple(b)) for a, b in PAIRS], [(0.0, 60.0), (60.0, 0.0), (-60.0, 0.0), (0.0, -60.0)])
    if 0
    else None
)


def back(V):
    """KH1's place beside: across the yard and down it, evenly, as its walls stand"""
    V = A(V)
    w = (V[:, 0] + 10) / 19.8
    t = (V[:, 1] + 15.2) / 29.9
    return np.c_[1.6 - 2 * t + w * 17.2, 19.6 + 13 * t]


V, F_, Y_ = y.ground(lambda x, z: 0.0, back)
# ---- KH1's things at Days's places
OUT = []


def put(name, ids, to, s=SC, turn=0, tall=None):
    OUT.append((name, list(ids), foot(ids), tuple(to), turn, (s, s if tall is None else tall, s)))


def at(i, ids, name, s=SC, turn=0, dy=0.0, xz=None):
    """on Days's thing: its middle, its top"""
    a, b = boxof(ids)
    m = dm(i) if xz is None else (xz[0], 0, xz[1])
    put(name, ids, (m[0], D_[i]["hi"][1] - (b - a)[1] * s + dy, m[2]), s, turn)


def by(off, ids, name, G=2.93, s=SC):
    f = foot(ids)
    put(name, ids, (f[0] * s + off[0], (f[1] - G) * s, f[2] * s + off[1]), s)


N_ = (-9.43, -35.21)
SO = (-9.43, -18.58)
tex = lambda k, *t: [c for c in K_[k]["ids"] if BX[c][2] <= set(t)]
by(N_, [592, 614, 631, 596, 598], "the arch in the north wall, its low wall and grating")
put("the corner pillar", [533], (-9.55, 4.44 - (boxof([533])[1] - boxof([533])[0])[1] * SC, -14.72))
CAT = [c for c in K_[140]["ids"] if c not in (560, 582)]
fc = pickle.load(open("fit2.pkl", "rb"))
by((-10.96, -35.68), CAT, "the cat house", 3.08)
for i, ids, n in (
    (3, [716], "the bushes"),
    (4, [724], "the bushes"),
    (5, [728], "the bushes"),
    (8, [746], "the bushes"),
    (2, [712], "a stone"),
    (0, [611], "a stone"),
    (6, [560], "a stone"),
    (7, [682], "the winged coffin"),
    (14, [715, 718], "an obelisk"),
    (16, [726, 729], "an obelisk"),
    (22, [677, 678], "an obelisk"),
    (24, [689, 691], "an obelisk"),
    (27, [576], "the bent slab"),
    (26, [705], "the skeleton tomb"),
    (20, [588, 589, 602], "the crossed slabs"),
):
    at(i, ids, n)
for i, ids, n in ((9, [658] + tex(142, 41), "the broken walls"), (11, [720] + tex(150, 41), "the broken walls")):
    a, b = boxof(ids)
    t, m = boxof(ids[:1]), dm(i)
    q = dd["P"][D_[i]["f"]][NM[D_[i]["f"]] == "kabe00"].reshape(-1, 3)
    lo, hi = q.min(0), q.max(0)
    f = foot(ids[:1])
    fa = foot(ids)
    s = SC
    base = A(((lo[0] + hi[0]) / 2, hi[1] - (t[1] - t[0])[1] * s, (lo[2] + hi[2]) / 2))
    put(n, ids, tuple(base + (fa - f) * s), s)
_a, _b = boxof([761, 758])
put(
    "a stone", [761, 758], (dm(12)[0], -0.03, dm(12)[2]), SC, 0, tall=(D_[12]["hi"][1] + 0.03) / (_b - _a)[1]
)  # as tall as Days's
HUT = K_[176]["ids"]
at(19, HUT, "the pumpkin hut")
TREE = [c for c in tex(178, 14)]
by(SO, TREE, "the hanging tree", 2.98)
# Days's flat stones: KH1's of the same kind, looking the way KH1's stone stands that is at that place
flat = lambda i, ids, like, n="a stone", way=None: at(
    i,
    ids,
    n,
    s=(D_[i]["hi"][1] + 0.06) / (boxof(ids)[1] - boxof(ids)[0])[1],
    turn=half((flat_way([like]) if way is None else way) - flat_way(ids[:1])),
)
flat(13, [756], 754, way=30)
flat(15, [717], 730)
flat(17, [681], 741)
flat(18, [693], 747)
flat(23, [681], 687)
flat(25, [733, 734, 737], 717)
flat(10, [681], 761)


def bar():
    """the slab across the arch: KH1's own end (c631) carried on up its slope over the low wall, as Days's is one bar"""
    t = lambda p: A(((p[0] * SC + N_[0]), (p[1] - 2.93) * SC, p[2] * SC + N_[1]))
    e = [t((9.40, 5.0, 19.155)), t((9.40, 5.0, 19.55)), t((9.36, 4.43, 19.55)), t((9.36, 4.43, 19.15))]
    L = Light((T == 0) & (GRP == 10), (1, 1, 1), 8, 0.3)
    dx = -1.8
    up = 0.50 * 1.8 * 0.76
    a = [q + A((0.05, -0.02, 0)) for q in e]
    b = [q + A((dx, up, 0)) for q in e]
    ks = [(x, y_, z) for x, y_, z in ((8.6, 5.3, 19.2), (8.6, 5.3, 19.5), (8.4, 4.6, 19.5), (8.4, 4.6, 19.2))]
    for i, n in ((0, (0, 1, 0)), (1, (0, 0, 1)), (2, (0, -1, 0)), (3, (0, 0, -1))):
        j = (i + 1) % 4
        g.face(
            (0, ""),
            [a[i], b[i], b[j], a[j]],
            [(0, 0.51), (0.25 * 1.1, 0.51), (0.25 * 1.1, 0.75), (0, 0.75)],
            L.at([ks[i], ks[i], ks[j], ks[j]]),
            n,
        )
    g.face((0, ""), b, [(0, 0.51), (0.25, 0.51), (0.25, 0.75), (0, 0.75)], L.at(ks), (-1, 0, 0))


bar()


def land():
    k = [tuple(q) for _, K in RUNS for q in K[:-1]]
    d = [tuple(q[:2]) for R, _ in RUNS for q in R[:-1]]
    pairs = []
    for R, K in RUNS:
        pairs += line_pairs(K, [q[:2] for q in R], 1.6)
    pairs += [((7.0, 19.2), (-1.9, -15.2)), ((9.9, 19.2), (0.3, -15.2))]
    c = A(k).mean(0)
    far = [
        (c[0] + r * np.cos(t), c[1] + r * np.sin(t))
        for r in (48, 80, 120, 170)
        for t in np.linspace(0, 2 * np.pi, 17)[:-1]
    ]
    Warp.fixed = 1.0
    W = Warp(pairs, far)
    W.t = A(W.t)
    W2 = lambda p: W(p)
    return Land(W2, k, d, ring(k, -0.8), ring(k, 0.35) + ring(k, 3.0, 3.0), lambda x, z: 0.0, (-24, -4, 42, 56))


LAND = land()


def layout():
    o = (
        [
            "# KINGDOM HEARTS FINAL MIX's nm00_02 (the graveyard) as Days's Halloween Town room 2 (docs/KH2_MAPS.md, \"Halloween Town",
            "# rooms 2 and 3\"), in that room's units: generated by tools/hd/kh1_rooms/nmx/r2.py.",
            "# KH1's land beyond the walls (its groups 9, over the river, and 10), drawn out round Days's longer yard and laid under it",
        ]
        + LAND.lines()
        + [
            "stretch_mesh_tile 1",
            "# KH1's own walls, fences and pillars there: Days's lines are others, made below",
            "hide_faces -26 0 18.3 21 30 21 tex 0 2 10 22 41 43",
        ]
    )
    last = ""
    for n, ids, fr, to, t, s in OUT:
        if n != last:
            o.append("# " + n)
            last = n
        o += move(ids, fr, to, t, s, copy=True)
    o += [
        "# the grass curled up behind the cat house",
        "copy kh1map/nm00_02.bin 1.40 3.12 22.60 2.45 4.45 23.42 1.94 3.11 23.02 -9.25 -.02 -11.45 0 scale %s %s %s tex 1"
        % ((f3(SC),) * 3),
    ]
    q = lambda *v: " ".join(map(f3, v))
    fh, th = foot(HUT), A([x[3] for x in OUT if x[1] == list(HUT)][0])
    door = th + (A((1.469, 3.192, 30.874)) - fh) * SC
    sk = A((10.151 * SC + SO[0], (5.926 - 2.98) * SC, 30.784 * SC + SO[1]))
    o += ["# the hut's door, the hanged skeleton (nm06.ard)", "objects nm06 0 mo_dr_6nm6b mo_nm6_hang_sk1"] + [
        "kh1_place %s %s 0 scale %s %s %s" % (n, q(*p), *(f3(SC),) * 3)
        for n, p in (("mo_dr_6nm6b", door), ("mo_nm6_hang_sk1", sk))
    ]
    return (
        o
        + ["# the walls with their cap stones and thorn fences, the grass: Days's lines and heights in KH1's pictures"]
        + g.lines()
    )


def write(d=MADE):
    b = os.path.join(d, "graphics/mi/wd/wd_nm#8/mdl")
    os.makedirs(b, exist_ok=True)
    o = [
        "# Halloween Town's room 2 (mi/wd/wd_nm #8, nm_02_2; collision #7) drawn as KINGDOM HEARTS FINAL MIX's nm00_02 (kh1_third).",
        "map kh1map/nm00_02.bin",
        "kh1_area 2",
        "# only KH1's land outside: the yard is made of its pieces; no other room of Days's shows here",
        "groups 600",
        "map_frame 1 1 1 0 0 0 0 0 0",
    ]
    open(b + "/nm_02_2.kh2map.txt", "w").write("\n".join(o + layout()) + "\n")
    print("points", len(g.P), "faces", sum(map(len, g.F.values())))


if __name__ == "__main__":
    write()
