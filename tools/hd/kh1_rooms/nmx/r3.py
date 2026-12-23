"""r3.py: writes room 3's settings: Days's yard walled anew on its own lines in KH1's pictures; the houses, tombs and trees Days kept of
KH1's are KH1's own pieces at KH1's size, each cluster slid (some turned) to Days's place; Days's flat stones are KH1's of the same kind"""

import numpy as np
import os
import pickle
from kit import A, Floor, Warp, boxof, days_grounds, f3, flat_way, foot, line_pairs, move, turned, wrap
from things import BX, P, dthings, kthings
from raw5 import COMP
from yard import Land, Yard, ring
from lib import MADE

D_, dd = dthings("3")
K_ = kthings()
F3 = pickle.load(open("fit3b.pkl", "rb"))
dm = lambda i: (D_[i]["lo"] + D_[i]["hi"]) / 2
DG = days_grounds("dcn10.txt")
FL = Floor(DG)
FLOOR = 0.05  # (Days's collision, level but for the domed house's steps)
C_ = (-16.49, -11.78, 2.5, 4.53)
E_ = (21.0, -12.2, 1.75, 4.2)
I_ = (17.42, 7.75, 1.83, 4.32)
M_ = (-15.72, 8.84, 2.96, 5.45)
RUNS = [
    ([C_, (-3.88, -12.45, 3.34, 5.38), E_], [(-23.8, 19.9), (-14.9, 19.3), (1.4, 19.5)]),
    (
        [E_, (20.61, -7.08, 2.53, 5.0), (16.79, -0.24, 2.04, 4.52), I_],
        [(1.4, 19.5), (1.2, 23.2), (-1.4, 27.9), (-0.5, 33.2)],
    ),
    (
        [I_, (10.43, 9.3, 2.94, 5.43), (6.89, 8.61, 2.37, 4.86), (-11.87, 8.62, 2.26, 4.75), M_],
        [(-0.5, 33.2), (-4.5, 33.9), (-8.2, 33.7), (-19.3, 33.8), (-23.4, 33.9)],
    ),
    (
        [M_, (-17.42, 5.2, 2.96, 5.25), (-16.74, -7.41, 3.32, 5.52), C_],
        [(-23.4, 33.9), (-24.5, 31.0), (-24.3, 25.0), (-23.8, 19.9)],
    ),
]
y = Yard(RUNS)
g = y.g
line = y.walls(RUNS)
y.thorns(*line)


def back(V):
    V = A(V)
    w = (V[:, 0] + 17) / 36
    t = (V[:, 1] + 12.2) / 20.9
    return np.c_[-24 + w * 24, 19.7 + 13.9 * t]


y.ground(lambda x, z: FLOOR, back)
y.walls([([(9.71, -12.9, 1.62, 0), (9.7, -8.97, 1.62, 0)], [(-5.1, 19.4), (-5.1, 21.8)])], caps=False, thick=0.68)
OUT = []
DOORS = []
OPEN = {
    "mo_dr_33nm1r": ((17.82, 0.097, -10.16), 141.6)
}  # (the hand hut's hangs open on its left jamb, as Days draws it)
AT = {
    "1l": (-15.230, 3.279, 23.025),
    "1m": (-7.986, 3.367, 20.926),
    "1r": (-1.268, 3.077, 21.223),
    "2l": (-17.096, 3.013, 27.230),
    "2m": (-9.901, 3.136, 27.243),
    "2r": (-5.243, 3.654, 26.487),
    "3l": (-19.792, 3.087, 31.699),
    "3m": (-13.174, 2.950, 30.513),
    "3r": (-6.016, 2.986, 30.319),
    "last": (-21.213, 2.928, 22.950),
}


def put(name, ids, to, s=1.0, turn=0, door=None):
    s = (s,) * 3 if np.isscalar(s) else s
    f = foot(ids)
    OUT.append((name, list(ids), f, tuple(to), turn, tuple(s)))
    if door:
        DOORS.append(
            ("mo_dr_6nm_last" if door == "last" else "mo_dr_33nm" + door, A(to) + turned(A(AT[door]) - f, turn), turn)
        )


def by(off, ids, name, door=None):
    f = foot(ids)
    put(name, ids, f + A(off), door=door)


def fit(n, ids, name, door=None, near=None):
    """as fit3b.py laid the thing's main pieces, the rest of it with them; near: the turn its front shows"""
    from fit3b import fit_, days, JOBS

    _, t, to, f = F3[n] if near is None else fit_(P[np.isin(COMP, JOBS[n][0])], days(*JOBS[n][1:]), near)
    print(name, "turn %.1f" % t)
    q = foot(ids)
    put(name, ids, to + turned(q - f, t), 1.0, t, door)


tx = lambda k, *t: [c for c in K_[k]["ids"] if BX[c][2] <= set(t)]
COF = (7.48, -3.0, -31.99)
by(COF, [61, 69, 80, 101, 109, 116, 128], "the three coffins under the bats", "last")
fit("rip", [184, 185, 188], "the tomb with RIP on it") if "rip" in F3 else by(
    (9.45, -3.02, -32.57), [184, 185, 188], "the tomb with RIP on it"
)
by((11.02, -2.9, -32.12), [191, 193, 194, 210, 226, 233], "the leaning tomb with hands", "1l")
put("the brick chimneys", [187], (-3.89, -1.03, -12.47))
put("the brick chimneys", [533], (21.05, 5.51 - (boxof([533])[1] - boxof([533])[0])[1], -12.1))
fit("monster", [369, 375, 378, 380, 382, 421], "the monster tomb", "1m")
by((19.27, -2.98, -31.51), K_[129]["ids"][:-1], "the hut with hands", "1r")
DOME = K_[157]["ids"]
by((17.74, -2.97, -28.89), DOME, "the domed house, its steps and tree", "2r")
fit("skel", [155], "the skeleton tomb", "2l", -15)
fit("pointed", [117], "the pointed tomb", "3l", -12)
fit("tiger", K_[174]["ids"], "the striped tomb", "3m")
fit("casket", [345], "the casket", "2m", 175)
fit("wall56", K_[193]["ids"][:1] + tx(193, 41), "the broken wall")
HUT = [420, 424, 430, 445]
HT = tx(175, 14)
put(
    "the round hut",
    HUT,
    A((13.99, foot(HUT)[1] - 3.0, 5.30)) + turned(foot(HUT) - foot([424]), 5) * A((1, 0, 1)),
    1.0,
    5,
    "3r",
)


def tree(ids, name, n, trunk, at):
    """its trunk's foot on Days's, turned as fit3b.py found its crown"""
    t = F3[n][1]
    f = foot(ids)
    put(name, ids, A((at[0], -0.06, at[1])) + turned(f - A((trunk[0], f[1], trunk[1])), t), 1.0, t)


tree(tx(171, 14), "the bent tree", "pointree", (-20.57, 30.18), (-15.5, 4.8))
tree(HT, "the round hut's tree", "huttree", (-3.23, 30.73), (16.11, 5.70))
# KH1's iron fence (K126's straight run: three lengths of rail with their spikes) along Days's
RAIL = [
    [
        c
        for c in tx(126, 41)
        if BX[c][0][0] > -12.6
        and BX[c][1][0] < -12.05
        and (BX[c][1] - BX[c][0])[0] < 0.5
        and a <= (BX[c][0][2] + BX[c][1][2]) / 2 < b
    ]
    for a, b in ((19.3, 20.93), (20.93, 22.42), (22.42, 23.86))
]


def fence(*pts):
    for a, b in zip(pts, pts[1:]):
        a, b = A(a), A(b)
        d = b - a
        l = np.hypot(d[0], d[2])
        n = max(1, round(l / 1.5))
        t = np.degrees(np.arctan2(d[2], d[0])) - 94
        for i in range(n):
            ids = RAIL[i % 3]
            m = a + d * (i + 0.5) / n
            boxof(ids)
            put("the iron fences", ids, m, (1.0, 1.0, l / n / 1.49), t)


fence((-16.77, -0.02, 3.9), (-15.45, -0.02, 2.73), (-14.82, -0.02, 0.77))
fence((-1.09, -0.02, 8.48), (-0.27, -0.02, 7.36), (1.2, -0.02, 6.65))
fence((-1.79, -0.02, -9.85), (3.84, -0.02, -9.85))
fence((0.115, -0.02, -12.3), (0.115, -0.02, -9.9))
fence((9.65, 1.5, -12.3), (9.7, 1.5, -10.42))
fence((-11.6, -0.02, -9.75), (-8.7, -0.02, -10.99))
fence((5.12, -0.02, 7.46), (7.5, -0.02, 7.45), (9.53, -0.02, 7.62))
for i, c in ((25, 724), (44, 44), (45, 33), (49, 44), (50, 124), (52, 33)):
    h = (D_[i]["hi"] - D_[i]["lo"])[1]
    a, b = boxof([c])
    put("the bushes", [c], (dm(i)[0], -0.05, dm(i)[2]), (h + 0.05) / (b - a)[1])
for i, c in ((71, 512), (72, 502)):
    h = (D_[i]["hi"] - D_[i]["lo"])[1]
    a, b = boxof([c])
    put("the winged plants", [c], (dm(i)[0], -0.02, dm(i)[2]), (h + 0.02) / (b - a)[1])
# Days's flat stones: (picture, half) -> KH1's stone of that kind
KIND = {
    ("035", 0): [690],
    ("035", 1): [611],
    ("036", 1): [154],
    ("036", 0): [730],
    ("034", 1): [745, 747],
    ("034", 0): [681],
    ("042", 1): [732, 736],
    ("042", 0): [741],
    ("033", 1): [733, 734, 737],
    ("033", 0): [756, 760],
}
NM = np.array([str(x).split("#")[-1][-3:] for x in dd["key"]], dtype=object)
U = dd["U"]
STONES = []


def front(w, at, mid):
    """the one of a stone's two ways that looks into its yard"""
    d = A(mid) - A(at)
    return w if np.cos(np.radians(w)) * d[0] + np.sin(np.radians(w)) * d[1] > 0 else w - 180


for i, r in enumerate(D_):
    f = np.array(r["f"])
    for t in ("033", "034", "035", "036", "042"):
        h = f[NM[f] == t]
        for k in range(0, len(h), 2):
            q = dd["P"][h[k : k + 2]].reshape(-1, 3)
            lo, hi = q.min(0), q.max(0)
            ids = KIND[t, int(U[h[k : k + 2]].reshape(-1, 2).min(0)[0] > 0.4)]
            n = np.cross(q[1] - q[0], q[2] - q[0])
            w = np.degrees(np.arctan2(n[2], n[0])) % 180
            a, b = boxof(ids)
            m = (lo + hi) / 2
            y0 = min(lo[1], FLOOR) - 0.05
            z = FLOOR
            STONES.append((i, t))
            put(
                "the stones",
                ids,
                (m[0], y0, m[2]),
                (hi[1] - y0) / (b - a)[1],
                front(w, m[[0, 2]], (0.0, -2.0))
                - front(flat_way(ids[:1]), foot(ids)[[0, 2]], (9.0, 26.0) if foot(ids)[0] > 0 else (-12.5, 26.5)),
            )


def land():
    k = [tuple(q) for _, K in RUNS for q in K[:-1]]
    d = [tuple(q[:2]) for R, _ in RUNS for q in R[:-1]]
    pairs = []
    for R, K in RUNS:
        pairs += line_pairs(K, [q[:2] for q in R], 1.6)
    c = A(k).mean(0)
    far = [
        (c[0] + r * np.cos(t), c[1] + r * np.sin(t))
        for r in (48, 80, 120, 170)
        for t in np.linspace(0, 2 * np.pi, 17)[:-1]
    ]
    Warp.fixed = 1.0
    W = Warp(pairs, far)
    return Land(W, k, d, ring(k, -0.8), ring(k, 0.35) + ring(k, 3.0, 3.0), lambda x, z: 0.0, (-46, -4, 22, 56))


LAND = land()
q_ = lambda *v: " ".join(map(f3, v))


def layout():
    o = (
        [
            "# KINGDOM HEARTS FINAL MIX's nm00_02 (the graveyard) as Days's Halloween Town room 3 (docs/KH2_MAPS.md, \"Halloween Town",
            "# rooms 2 and 3\"), in that room's units: generated by tools/hd/kh1_rooms/nmx/r3.py.",
            "# KH1's land beyond the walls (its groups 9, over the river, and 10), laid round Days's yard and under it",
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
    o += ["# the grass curled up by the coffins"] + [
        "copy kh1map/nm00_02.bin %s %s %s 0 scale 1 1 1 tex 1" % (q_(*b), q_(*f), q_(*t))
        for b, f, t in (
            ((-19.25, 3.10, 20.5, -18.5, 4.5, 21.82), (-18.88, 3.1, 21.1), (-11.4, -0.05, -10.9)),
            ((-22.42, 3.05, 24.25, -21.38, 4.5, 25.5), (-22.0, 3.08, 24.95), (-15.1, -0.05, -5.65)),
        )
    ]
    o += ["# the houses' doors (nm06.ard), each on its house", *wrap("objects nm06 0", [n for n, _, _ in DOORS])] + [
        "kh1_place %s %s %s" % (n, q_(*p), f3(-t)) for n, p, t in [(n, *OPEN.get(n, (p, t))) for n, p, t in DOORS]
    ]
    return (
        o
        + ["# the walls with their cap stones and thorn fences, the grass: Days's lines and heights in KH1's pictures"]
        + g.lines()
    )


def write(d=MADE):
    b = os.path.join(d, "graphics/mi/wd/wd_nm#11/mdl")
    os.makedirs(b, exist_ok=True)
    o = [
        "# Halloween Town's room 3 (mi/wd/wd_nm #11, nm_06; collision #10) drawn as KINGDOM HEARTS FINAL MIX's nm00_02 (kh1_third).",
        "map kh1map/nm00_02.bin",
        "kh1_area 2",
        "# only KH1's land outside: the yard is made of its pieces; no other room of Days's shows here",
        "groups 600",
        "map_frame 1 1 1 0 0 0 0 0 0",
        "# in a cutscene drawn 0.05 lower: people are placed on the floor Days draws, that much under the one it walks them on",
        "shot_rise y -300 -300 -300 300 300 300 -0.05 -0.05",
    ]
    open(b + "/nm_06.kh2map.txt", "w").write("\n".join(o + layout()) + "\n")
    print("points", len(g.P), "faces", sum(map(len, g.F.values())), "stones", len(STONES))


if __name__ == "__main__":
    write()
