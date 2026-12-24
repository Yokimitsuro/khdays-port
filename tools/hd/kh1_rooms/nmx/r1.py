"""r1.py: writes room 1's settings: KH1's nm00_02 laid on Days's walls and ground (lay1.py's plan), its props put where Days's stand, at their size"""

pass
import numpy as np
import os
from kit import A, Floor, GRP, boxof, carried, days_grounds, f3, face_way, foot, half, hide, kway, move, only
from things import BX, P, T, dthings, group, kthings
from raw5 import COMP
from lib import MADE, data
from mesh import Mesh, kground, lay_ground, layers
import lay1, swap1
from scipy.optimize import linear_sum_assignment as lsa

W = lay1.WARP
S, Y = 1.05, -3.2
K_ = kthings()
D_, _dd = dthings("1")
mid = lambda r: (r["lo"] + r["hi"]) / 2
DG = days_grounds("dcn4.txt")
FL = Floor(DG)
EVEN, SIG = (float(__import__("os").environ.get(*q)) for q in (("EVEN", "6"), ("SIG", ".9")))
YARD = [
    (-17.2, 8.0),
    (-17.0, 2.5),
    (-15.1, -10.4),
    (-15.4, -12.7),
    (-16.9, -21.3),
    (-6, -21.6),
    (3.7, -21.6),
    (20.3, -22.1),
    (20.35, -13),
    (20.6, -10.6),
    (21.75, 2.8),
    (18.9, 9.2),
    (6, 8.3),
    (-7.6, 7.9),
]
KG = kground(W, S, Y, [0, 1, 2, 3, 5])
MESH = Mesh(
    W,
    [k for k, _ in lay1.L],
    (-15.0, -9.5, 33.0, 20.0),
    3.0,
    [(1.0, 4.2, 8.6, 1.7)],
    S,
    Y,
    KG,
    FL,
    YARD,
    hill=(
        *(lambda z: (np.diag([z["M"][1, 1]] * 3), z["t"]))(np.load(data("nmx/hill1.npz"))),
        (1.96, 3.75),
        3.9,
        6.4,
        (-7.4, 3.65),
    ),
)
HILL = [
    tuple(q) for q in MESH.rim
]  # the hill: KH1's own, whole, at one scale (hillfit.py: Days's outline); its foot alone laid on the ground
floor = lambda x, z, r=0.0: min(
    FL.at(a, b, none=None) if FL.at(a, b) is not None else 9
    for a, b in ((x, z), (x - r, z), (x + r, z), (x, z - r), (x, z + r))
)


def low(x, z, r=0.0, near=None):
    """the room's floor under a thing's foot, the lowest under it (the layer nearest a height)"""
    o = []
    for a, b in ((x, z), (x - r, z), (x + r, z), (x, z - r), (x, z + r)):
        l = layers(FL, a, b)
        l and o.append(min(l, key=lambda y: abs(y - near)) if near is not None else l[0])
    return min(o) if o else near


PUMP = (17, 42)
TILE = []


def props():
    """[(name, KH1 pieces, from, to, turn, scale, copy)], and the pieces hidden"""
    o = []
    used = set()
    dm = lambda i: (mid(D_[i])[0], mid(D_[i])[2])
    size = lambda i: D_[i]["hi"] - D_[i]["lo"]
    dway = lambda i: face_way(_dd["P"][D_[i]["f"]])

    def put(name, ids, to, s, turn=0, copy=False, sink=0.04, y=None, near=None):
        fr = foot(ids)
        e = boxof(ids)
        r = 0.3 * min(e[1][0] - e[0][0], e[1][2] - e[0][2]) * (s if np.isscalar(s) else s[0])
        yy = low(*to, r, near) - sink if y is None else y
        o.append((name, list(ids), fr, (to[0], yy, to[1]), turn, (s, s, s) if np.isscalar(s) else s, copy))
        copy or used.update(ids)

    # pumpkins: each of Days's has the one of KH1's that stands nearest
    dp = [i for i in range(len(D_)) if D_[i]["tex"] == ["obj12"]]
    kp = []
    for i, r in enumerate(K_):
        g = only(r["ids"], PUMP)
        if set(r["grp"]) <= {2} and g:
            kp.append(g)
    w = [W(foot(g)[[0, 2]]) for g in kp]
    pl = [(*dm(i), size(i)[0]) for i in dp] + [(-8.2, 3.0, 0.80), (-8.35, 6.82, 0.90)]
    M = A([[np.hypot(a[0] - b[0], a[1] - b[1]) for b in w] for a in pl])
    I, J = lsa(M)
    for i, j in zip(I, J):
        a, b = boxof(kp[j])
        s = pl[i][2] / ((b - a)[0] + (b - a)[2]) * 2
        print("pumpkin %.1f %.1f from %.2f off, size x%.2f" % (*pl[i][:2], M[i, j], s))
        wall = i >= len(dp)
        if wall:
            put(
                "a pumpkin on the low wall",
                kp[j],
                tuple(W(foot(kp[j])[[0, 2]])),
                S,
                y=foot(kp[j])[1] * S + Y + WALLUP(foot(kp[j])),
            )
        else:
            y = low(*pl[i][:2], 0.12, D_[dp[i]]["lo"][1]) - 0.06 * (b - a)[1] * s
            put("a pumpkin", kp[j], pl[i][:2], s, y=y)
    # stones: Days's, KH1's of its kind, whether a second of it is made
    for d, k, c in (
        (8, 100, 1),
        (16, 51, 0),
        (17, 48, 0),
        (21, 50, 0),
        (22, 59, 0),
        (28, 65, 0),
        (46, 77, 0),
        (50, 78, 0),
        (55, 102, 0),
        (59, 107, 0),
        (60, 100, 0),
        (61, 109, 0),
        (64, 106, 0),
        (65, 108, 0),
        (66, 101, 0),
    ):
        ids = K_[k]["ids"]
        e = boxof(ids)
        s = size(d)[1] / (e[1] - e[0])[1]
        turn = half(dway(d) - kway(ids)) if D_[d]["n"] > 2 else 0
        print("stone %d K%d x%.2f turn %.0f" % (d, k, s, turn))
        put("a stone", ids, dm(d), s, turn, bool(c), near=D_[d]["lo"][1])
    # the two on the hill
    a, b = K_[71]["ids"], K_[72]["ids"]
    q = boxof(a + b)
    s = (size(36)[1]) / (q[1] - q[0])[1]
    f = A(foot(a + b))
    h = Floor(MESH.fwd(P[(T == 1) & np.isin(GRP, [0, 1, 2, 3, 5])]))
    for c in (a, b):  # each on the hill as it is drawn
        e = A(foot(c))
        to = A(dm(36)) + (e - f)[[0, 2]] * s
        p = P[np.isin(COMP, c)].reshape(-1, 3)
        p = p[p[:, 1] < p[:, 1].min() + 0.1]
        g = [min(layers(h, *(to + (v - e)[[0, 2]] * s)), key=lambda y: abs(y - 4.6)) for v in p]
        put("the hill's two stones", c, tuple(to), s, 0, y=max(g) - 0.05)
    # the low wall on the hill
    e = boxof([587])
    z = size(37) / (e[1] - e[0])
    put("the low wall on the hill", [587], dm(37), (z[0], z[1], z[2]), y=D_[37]["lo"][1])
    # the bent low wall and its fence: turned and sized onto Days's six corners (the plan alone leaves it .9 long)
    o.append(
        (
            "the bent low wall below the hill and its fence",
            [438, 468, 470, 476, 486, 500, 505, 510],
            foot([438]),
            (-4.604, 1.98, -10.687),
            6.52,
            (0.82, 1.05, 0.968),
            False,
        )
    )
    used.update((438, 468, 470, 476, 486, 500, 505, 510))
    # the purple poles
    for d, k in ((18, 53), (23, 61), (24, 62)):
        e = boxof(K_[k]["ids"])
        put("a purple pole", K_[k]["ids"], dm(d), size(d)[1] / (e[1] - e[0])[1])
    # the white tomb and the hut stay KH1's own places, both models of the room's (its gates 10 and 9): not drawn with the room
    gate = list(K_[69]["ids"]) + list(K_[111]["ids"])
    # the pillar at the yards' corner, the arch
    e = boxof(K_[44]["ids"])
    put("the pillar at the yards' corner", K_[44]["ids"], dm(9), size(9)[1] / (e[1] - e[0])[1], y=D_[9]["lo"][1])
    e = boxof([367])
    s = (size(6)[0] / (e[1] - e[0])[0], size(6)[1] / (e[1] - e[0])[1], size(6)[2] / (e[1] - e[0])[2])
    put("the arch", [367], dm(6), s, y=D_[6]["lo"][1])
    # the trees behind the north wall, at Days's places and heights
    t14 = [only(K_[k]["ids"], (14,)) for k in (35, 36, 37, 38, 39, 40)]
    for g, d in zip(t14, (0, 1, 4, 5, 2, 3)):
        e = boxof(g)
        put("a tree behind the wall", g, dm(d), size(d)[1] / (e[1] - e[0])[1], y=D_[d]["lo"][1])
    # the strip seen over its wall and through the break: Days's four stones, two gargoyles, coffin, poles and trees there
    for d, k in (
        (25, 5),
        (26, 6),
        (29, 12),
        (30, 15),
        (34, 18),
        (39, 21),
        (10, 1),
        (27, 8),
        (40, 22),
        (47, 26),
        (42, 23),
        (43, 24),
        (51, 28),
        (56, 27),
        (68, 31),
    ):
        g = list(K_[k]["ids"])
        e = boxof(g)
        h = size(d)[1] / (e[1] - e[0])[1]
        h = S if d in (34, 39, 10, 42, 43, 51, 56) else h
        put(
            "the strip's things",
            g,
            dm(d),
            h,
            y=foot(g)[1] * S + Y + 0.03 if d not in (27, 40, 47, 68) else D_[d]["lo"][1] + 0.0,
        )
    gone0 = [c for k in (0, 2, 3, 4, 7, 9, 10, 11, 13, 14, 16, 17, 19, 20, 25, 29, 30) for c in K_[k]["ids"]]
    # what KH1's yard has and Days's has not
    gone = [
        c
        for r in K_
        if set(r["grp"]) <= {2}
        for c in r["ids"]
        if c not in used and c not in gate and BX[c][2] != {2} and not BX[c][2] & {41}
    ] + gone0
    return o, used, gate, gone


def WALLUP(f):
    return 0.0


def rest(used):
    """every other loose thing (behind the walls): whole, KH1's size times the yard's, its foot where the plan puts it"""
    skip = set(used) | {
        c
        for c in BX
        if BX[c][2] & {1, 2, 22, 7, 41, 39, 43, 11, 13, 16, 25, 28, 12, 47, 19}
        or BX[c][4] & {8, 10, 4, 3}
        or max((BX[c][1] - BX[c][0])[[0, 2]]) > 9
    }
    ids = [c for c in BX if c not in skip]
    o = []
    for g in group(ids, A([BX[c][0] for c in ids]), A([BX[c][1] for c in ids]), 0.1):
        f = foot(g)
        t = MESH.fwd(f)
        o.append(("", g, f, tuple(t), 0, (S, S, S), False))
    return o


FILL = True  # (KH1's arch filled: `before`, the pass whose light the filling takes, has the gap)


def layout():
    pr, used, gate, gone = props()
    o = [
        "# KINGDOM HEARTS FINAL MIX's nm00_02 (the graveyard) laid out as Days's Halloween Town room 1 (docs/KH2_MAPS.md,",
        '# "Halloween Town rooms 1 and 7"), in that room\'s units: generated by tools/hd/kh1_rooms/nmx/r1.py.',
        "# The plan: KH1's walls on Days's lines, its ground at Days's height, 1.05 its size; then the ground put on Days's own exactly.",
    ]
    o += ["include mi/wd/nm00_02_ground1.txt", *TILE]
    import wallfill

    o += wallfill.lines() if FILL else hide(wallfill.ARCH)
    o += ["# KH1's things Days's yard has not"] + hide([c for c in gone if c not in wallfill.ARCH])
    last = ""
    for n, ids, fr, to, turn, s, c in pr:
        if n != last:
            o.append("# " + n)
            last = n
        o += move(
            ids,
            fr,
            to,
            turn,
            s,
            copy=c,
            seat=0 if c or "pumpkin" in n or "tree" in n else 1.2 if "low wall" in n else 0.5,
        )
    o += ["# the loose things behind the walls, whole"]
    for n, ids, fr, to, turn, s, c in rest(used | set(gate) | set(gone)):
        o += move(ids, fr, to, turn, s)
    n = ["mo_dr_3nm1", "item1", "item1:2", "item1:3", "mo_dr_5nm7"] + ["item1:%d" % k for k in range(4, 10)]
    o += [
        "# nm03.ard's gates and steps beyond the walls, where KH1 has them",
        "objects nm03 0 " + " ".join(n),
    ] + carried(MESH.fwd, S, n)
    return o, gate


def YARDG():
    """Days's grounds that lie in the yard (or reach into it)"""
    from polyhit import hits

    return [t for t in DG if t[:, 1].min() < 5.5 and hits(t[:, [0, 2]], YARD)]  # (not its curl: KH1's stays as it is)


def write(d=MADE):
    b = os.path.join(d, "graphics/mi/wd")
    os.makedirs(b + "/wd_nm#5/mdl", exist_ok=True)
    l, gate = layout()
    open(b + "/nm00_02_room1.txt", "w").write("\n".join(l) + "\n")
    open(b + "/nm00_02_ground1.txt", "w").write(
        "\n".join(
            [
                "# KH1's nm00_02 laid on Days's room 1 (tools/hd/kh1_rooms/nmx/r1.py): the drawing's,\n# and the collision's for its hill (`bank_drawn`)"
            ]
            + MESH.lines()
            + lay_ground(YARDG(), YARD, bare=[HILL])
        )
        + "\n"
    )
    o = (
        [
            "# Halloween Town's room 1 (mi/wd/wd_nm #5, nm_02; collision #4) drawn as KINGDOM HEARTS FINAL MIX's nm00_02 (kh1_third),",
            '# laid out as Days\'s (docs/KH2_MAPS.md, "Halloween Town rooms 1 and 7").',
            "map kh1map/nm00_02.bin",
            "kh1_area 2",
            "# KH1's groups less its southern yards (8: Days's rooms 2 and 3, as KH1's own area 2 leaves them out of sight) and with the hill's",
            "# curl rolled up (3) as Days's hill is, not let down (4)",
            "groups 4ef",
            "map_frame 1 1 1 0 0 0 0 0 0",
            "include mi/wd/nm00_02_room1.txt",
            "# the white tomb and the hut: the room's gates 10 and 9 draw them (wd_nm#6, #24)",
        ]
        + hide(gate)
        + [
            "# the wall by gate 8, which its own model (mo/mo #73) draws, whole or broken",
            "hole x %s bare" % " ".join(map(f3, swap1.HBOX)),
        ]
    )
    open(b + "/wd_nm#5/mdl/nm_02.kh2map.txt", "w").write("\n".join(o) + "\n")


def write_whole():
    """the room without the hole its broken wall leaves (`make.py` dumps it: t1n.txt)"""
    write(data("whole"))
    f = data("whole/graphics/mi/wd/wd_nm#5/mdl/nm_02.kh2map.txt")
    t = open(f).read()
    open(f, "w").write("\n".join(l for l in t.split("\n") if not l.startswith("hole ")))


if __name__ == "__main__":
    import sys

    if sys.argv[1:] == ["before"]:
        FILL = False
        write(data("before"))
    elif sys.argv[1:] == ["whole"]:
        write_whole()
    elif sys.argv[1:] == ["swap"]:
        swap1.write(MADE, data("nmx/t1n.txt"), lambda x, z: low(x, z, 0, -0.1))  # (the broken wall, read off that dump)
    else:
        write()
