"""gen5.py: writes room 5's settings (trial/graphics/...): nm00_02's layout (the mesh its yard is laid out by, its pieces moved, the
strip made new) and the room's drawing file. Units: the room's."""

import sys
import numpy as np
import os
from strip5 import A, P, T, floor_at, strip, swap
from raw5 import AREA, COMP
from lib import MADE
import plan5
from plan5 import UP
import stonefit as sf
from stonefit import stones

f3 = lambda v: (lambda t: "0" if t in ("-0", "") else t)(("%.3f" % v).rstrip("0").rstrip("."))


def wrap(head, groups, width=118):
    o = []
    l = head
    for g in groups:
        if len(l) + 1 + len(g) > width and l != head:
            o.append(l)
            l = head
        l += " " + g
    if l != head:
        o.append(l)
    return o


ALL = np.unique(COMP)


def corner_of(i, cache={}):
    """a corner of the piece no other piece has near"""
    if i in cache:
        return cache[i]
    p = np.unique(P[COMP == i].reshape(-1, 3).round(3), axis=0)
    o = P[COMP != i].reshape(-1, 3)
    o = o[((o >= p.min(0) - 0.3) & (o <= p.max(0) + 0.3)).all(1)]
    best = (9, p[0])
    if len(o):
        best = (-1, None)
        for c in p[:80]:
            d = np.min(np.abs(o - c).sum(1))
            if d > best[0]:
                best = (d, c)
    cache[i] = best[1]
    return best[1]


def boxes(tex, H, O):
    """boxes that together hold every triangle of H (indices) wholly and none of O"""
    lo = P.min(1) - 0.004
    hi = P.max(1) + 0.004
    left = set(H)
    o = []
    O = np.array(sorted(O), int)
    ok = lambda a, b: not ((lo[O] + 0.004 >= a).all(1) & (hi[O] - 0.004 <= b).all(1)).any() if len(O) else True
    while left:
        best = None
        for s in list(left)[:14]:
            a, b = lo[s].copy(), hi[s].copy()
            if not ok(a, b):
                print("no box alone holds triangle", s, P[s].round(2).tolist())
                left.discard(s)
                best = 0
                break
            rest = sorted(left - {s}, key=lambda t: np.abs(P[t].mean(0) - P[s].mean(0)).sum())
            for t in rest:
                a2, b2 = np.minimum(a, lo[t]), np.maximum(b, hi[t])
                if ok(a2, b2):
                    a, b = a2, b2
            got = {t for t in left if (lo[t] + 0.004 >= a).all() and (hi[t] - 0.004 <= b).all()}
            if best is None or len(got) > len(best[0]):
                best = (got, a, b)
        if best == 0:
            continue
        got, a, b = best
        left -= got
        o.append("hide_faces %s tex %d" % (" ".join("%.2f" % v for v in (*a, *b)), tex))
    return o


cen = P.mean(1)


def side_of(z, pts):
    p = A(pts)
    return np.interp(z, p[:, 1], p[:, 0])


WL = [
    (20.55, -10.2),
    (20.55, -4),
    (20.8, 1.5),
    (21.1, 5),
    (21.2, 8.5),
    (22.05, 13.9),
    (23.7, 18.9),
    (24.3, 20.6),
]  # KH1's west wall, its yard side


def hides():
    o = [
        "# KH1's own strip: its walls and their stones, ground, brick flanks (made new below: Days's is a quarter wider and half as long again)"
    ]
    _zE, zW = 17.8, 19.0
    P[..., 2].max(1)
    inx = cen[:, 0] > side_of_all - 0.02
    up = (
        (T == 2)
        & (P[..., 2].max(1) < zW)
        & (cen[:, 2] > -10.6)
        & (
            inx
            | (COMP == 199) & (cen[:, 0] > 19.9) & (cen[:, 2] < -7)
            | (COMP == 626) & (cen[:, 0] > side_of_all - 0.45) & (cen[:, 2] > -9.6)
        )
        & (cen[:, 0] < 33)
        | (T == 2)
        & (COMP == 626)
        & (cen[:, 0] > 22)
        & (cen[:, 2] > 16)
        & (P[..., 2].max(1) > zW)
        & (P[..., 2].max(1) < 21.7)
        & (P[..., 2].min(1) < 19)
    )  # (the last: on to where KH1's walls behind the gate begin) (626's the yard side of the west wall too: ours has both) up&=(cen[:,0]<27)|(P[...,2].max(1)<zE)|(cen[:,2]<-8)
    o += boxes(2, np.where(up)[0], np.where((T == 2) & ~up)[0])
    cp = (
        (T == 22)
        & (cen[:, 2] > -10.7)
        & (cen[:, 0] > side_of_all - 0.1)
        & (cen[:, 0] < 33)
        & (cen[:, 2] < 20.7)
        & ~np.isin(COMP, (768, 920))
    )
    cp |= (
        (T == 22)
        & np.isin(COMP, (790, 798))
        & (cen[:, 0] > side_of_all - 0.6)
        & (cen[:, 2] > -10.7)
        & (cen[:, 2] < 20.7)
    )
    cp |= (T == 22) & (COMP == 920) & (cen[:, 2] < 20.9) & (P[..., 2].max(1) < 21.7)
    o += boxes(22, np.where(cp)[0], np.where((T == 22) & ~cp)[0])
    br = T == 15
    o += boxes(15, np.where(br)[0], [])
    gr = (
        (T == 1)
        & (cen[:, 0] > side_of_all + 0.1)
        & (cen[:, 0] < 32.6)
        & (cen[:, 2] > -9.7)
        & (cen[:, 2] < 19.95)
        & (P[..., 1].max(1) < 5)
        & (AREA > 1e-4)
    )
    gr |= (T == 1) & (COMP == 195) & (cen[:, 0] > 24.4) & (cen[:, 2] > 19.5)
    o += boxes(1, np.where(gr)[0], np.where((T == 1) & ~gr)[0])
    return o, gr


side_of_all = np.array([side_of(z, WL) for z in cen[:, 2]])


def things():
    """(name, pieces, from, to, turn, scale): whole pieces of KH1's moved"""
    o = []
    used = set()

    def add(name, ids, frm, to, turn=0, s=(1, 1, 1)):
        used.update(ids)
        o.append((name, list(ids), frm, to, turn, s))

    by = lambda x0, x1, z0, z1, tex: [
        c
        for c in ALL
        if BX[c][0][0] >= x0
        and BX[c][1][0] <= x1
        and BX[c][0][2] >= z0
        and BX[c][1][2] <= z1
        and set(BX[c][2]) <= set(tex)
    ]
    add("the pillar at the yards' corner", by(19.7, 22.2, -10.2, -7.5, (0,)), (20.94, 0, -8.86), (-6.62, UP, -35.42))
    add(
        "Zero's tomb, the pictures' fence about it",
        by(21.7, 24.2, 4.1, 6.7, (3, 41)),
        (22.75, 0, 5.68),
        (-4.0, UP, -6.7),
    )
    for n, x, z, to in (
        ("a", 24.85, 14.45, (-1.55, 4.53)),
        ("b", 29.0, 1.37, (6.57, -23.87)),
        ("c", 30.13, 5.63, (7.66, -12.13)),
    ):
        add("gargoyle " + n, by(x - 0.75, x + 0.75, z - 0.7, z + 0.7, (37, 40)), (x, 0, z), (to[0], UP, to[1]))
    for x, z, to, k in (
        (23.69, 14.27, (-2.76, 4.3), 0.75),
        (23.66, 15.54, (-2.39, 5.29), 0.70),
        (23.82, 16.49, (-2.18, 6.04), 0.64),
        (31.19, 6.66, (8.56, -10.79), 0.70),
        (31.32, 7.75, (8.9, -9.43), 0.68),
    ):  # Days's five, at their heights
        g = by(x - 0.6, x + 0.6, z - 0.6, z + 0.6, (45,))
        add("a purple bush", g, (x, min(BX[c][0][1] for c in g), z), (to[0], -0.17, to[1]), 0, (k, k, k))
    add("the small tomb house behind the west wall", [744], (19.25, 0, 3.69), (-7.95, UP, -10.65))
    return o, used


BX = {
    c: (P[COMP == c].reshape(-1, 3).min(0), P[COMP == c].reshape(-1, 3).max(0), np.unique(T[COMP == c]).tolist())
    for c in ALL
}


def gone():
    """KH1's stones in the strip (Days's are put as KH1's by `copy`), its fences and coffin (made new; the coffin's own model draws it)"""
    o = []
    for c in ALL:
        a, b, t = BX[c]
        m = (a + b) / 2
        near = (
            0.6 if set(t) == {41} and a[1] > 4.2 else 0.02
        )  # (its fence on the west wall's top leans out over the line)
        if m[0] > side_of(m[2], WL) - near and m[0] < 33 and -10.6 < m[2] < 17 and set(t) <= {3, 4, 8, 27, 36, 9, 41}:
            o.append(c)
    return [c for c in o if c not in MOVED]


def rest(used):
    """every other loose thing the mesh would draw out (a tree, a stone, a pumpkin): moved whole with its foot"""
    skip = set(used) | {
        c
        for c in ALL
        if set(BX[c][2]) & {1, 2, 22, 7, 41, 39, 43, 11, 13, 16, 25, 28, 12} or BX[c][1][0] - BX[c][0][0] > 9
    }
    ids = [c for c in ALL if c not in skip]
    par = {c: c for c in ids}

    def f(a):
        while par[a] != a:
            a = par[a]
        return a

    lo = np.array([BX[c][0] for c in ids])
    hi = np.array([BX[c][1] for c in ids])
    for i, c in enumerate(ids):
        g = 0.12 if BX[c][2] != [14] else 0.3
        for j in np.where(((lo[i] - g <= hi) & (lo <= hi[i] + g)).all(1))[0]:
            if (BX[ids[j]][2] == [14]) == (BX[c][2] == [14]):
                par[f(ids[j])] = f(c)
    G = {}
    [G.setdefault(f(c), []).append(c) for c in ids]
    o = []
    for g in G.values():
        q = P[np.isin(COMP, g)].reshape(-1, 3)
        foot = q[q[:, 1] < q[:, 1].min() + 0.25]
        m = (foot.min(0) + foot.max(0)) / 2
        w = plan5.fwd(q[:, [0, 2]])
        s = w - q[:, [0, 2]]
        if np.ptp(s, axis=0).max() < 2e-3:
            continue
        to = plan5.fwd(m[[0, 2]])
        if BX[g[0]][2] == [14] and 7 < to[0] < 8.5 and 9 < to[1] < 11.5:
            print("tree at", to, "moved out")
            to = to + A((0.8, 0.47))  # its branch came through the east wall
        o.append((g, (m[0], 0, m[2]), (to[0], UP, to[1])))
    return o


def sunk(r):
    """the height a stone's foot takes: Days's, or the lowest ground under it where that is lower (none floats)"""
    e = (A(r["box"][1]) - A(r["box"][0])) * r["s"] / 2
    c, sn = np.cos(np.radians(r["turn"])), np.sin(np.radians(r["turn"]))
    return min(
        [r["at"][1]]
        + [
            floor_at(r["at"][0] + c * x + sn * z, r["at"][2] - sn * x + c * z)
            for x in (-e[0], 0, e[0])
            for z in (-e[2], 0, e[2])
        ]
    )


def layout():
    global MOVED
    K, TT, F = plan5.mesh()
    th, used = things()
    MOVED = used
    o = []
    o += [
        "# KINGDOM HEARTS FINAL MIX's nm00_02 (the graveyard) laid out as Days's Halloween Town room 5 (docs/KH2_MAPS.md,",
        '# "Halloween Town room 5"), in that room\'s units: generated by tools/hd/kh1_rooms/nm5/gen5.py.',
    ]
    o += [
        "# The plan: KH1's at its size, moved; the yard west of the strip and the ground about drawn out along z as Days did (the hill,",
        "# the gate and the road past it at one size).",
    ]
    o += wrap(
        "stretch_mesh", ["%s %s %s %s %s" % (f3(k[0]), f3(k[1]), f3(t[0]), f3(UP), f3(t[1])) for k, t in zip(K, TT)]
    )
    o += wrap("stretch_mesh_faces", ["%d %d %d" % tuple(f) for f in F])
    o += ["stretch_mesh_tile 2:s", "stretch_mesh_tile 1"]
    o += ["# the yard's south wall's end drawn back into the strip's wall, which it stood through by 0.17"]
    seen_ = []
    for i, c in ((6555, 0), (6554, 0), (3831, 0), (3831, 2), (3923, 2), (8551, 0)):
        v = P[i][c]
        if not any(np.hypot(v[0] - w[0], v[2] - w[2]) < 0.02 for w in seen_):
            seen_.append(v)
    o.append(
        "stretch_corners "
        + " ".join("%s %s %s 0 %s" % (f3(v[0]), f3(v[2]), f3(v[0] - 0.09), f3(v[2] + 0.32)) for v in seen_)
    )
    h, _ = hides()
    o += h
    ids = gone()
    used |= set(ids)
    o += ["# KH1's stones, fences and coffin in the strip"] + wrap(
        "hide_pieces at", ["%s %s %s" % tuple(map(f3, corner_of(c))) for c in ids]
    )
    for name, ids, frm, to, turn, s in th:
        o += ["# " + name] + wrap(
            "move_pieces %s %s %s %s %s %s %s" % (*map(f3, frm), *map(f3, to), f3(-turn))
            + (" scale %s %s %s" % tuple(map(f3, s)) if s != (1, 1, 1) else "")
            + " at",
            ["%s %s %s" % tuple(map(f3, corner_of(i))) for i in ids],
        )
    global REST
    REST = R = rest(used)
    o += ["# the loose things (trees, stones, pumpkins) the mesh would draw out, moved whole with their feet"]
    for ids, frm, to in R:
        o += wrap(
            "move_pieces %s %s %s %s %s %s 0 at" % (*map(f3, frm), *map(f3, to)),
            ["%s %s %s" % tuple(map(f3, corner_of(i))) for i in ids],
        )
    o += [
        "# Days's tombstones along the strip, each as KH1's stone of its kind (its own picture and shape), at Days's place and height"
    ]
    for r in sorted(stones(), key=lambda r: r["at"][2]):
        a, b = r["box"][0] - 0.01, r["box"][1] + 0.01
        o.append(
            "copy kh1map/nm00_02.bin %s %s %s %s scale %s %s %s tex %s"
            % (
                " ".join(map(f3, (*a, *b))),
                " ".join(map(f3, r["foot"])),
                " ".join(map(f3, (r["at"][0], sunk(r) - 0.06, r["at"][2]))),
                f3(-r["turn"]),
                *[f3(r["s"])] * 3,
                " ".join(map(str, r["tex"])),
            )
        )
    return o


def place(name, to, turn=0, s=(1, 1, 1), tile=False):
    return (
        "kh1_place %s %s %s %s %s" % (name, *map(f3, to), f3(turn))
        + (" scale %s %s %s" % tuple(map(f3, s)) if s != (1, 1, 1) else "")
        + (" tile" if tile else "")
    )


def objects():
    d = lambda x, y, z: (*plan5.fwd(A((x, z))),)

    def held(at, near):
        """a door goes with the stone it hangs in: the whole move of the loose piece `near` it, else the plan's at the door"""
        for ids, frm, to in REST:
            if near in ids:
                return at[0] + to[0] - frm[0], at[1] + to[2] - frm[2]
        return d(at[0], 0, at[1])

    p6 = held((8.457, 17.909), 595)
    p7 = d(-38.793, 0, 1.401)
    print("the hut door at", p6, "was", d(8.457, 0, 17.909))
    return [
        "objects nm03 0 mo_dr_3nm1 item1 item1:2 item1:3 mo_dr_4nm3 mo_dr_4nm6 mo_dr_5nm7",
        "# (the gate's leaves, its three stone steps on Days's treads, the tomb house's door; its lamp table, item0, left out: Days has none and scenes stand there,",
        "# the doors in the yard's south wall and across the river)",
        place("mo_dr_3nm1", (3.024, 2.884, 11.178), 0),
        *STEPS,
        place("mo_dr_4nm3", (18.492 - 27.2, 3.449 + UP, 3.687 - 14.34), 0),
        place("mo_dr_4nm6", (p6[0], 3.14 + UP, p6[1]), OTURN["mo_dr_4nm6"]),
        place("mo_dr_5nm7", (p7[0], 3.633 + UP, p7[1]), OTURN["mo_dr_5nm7"]),
    ]


STEPS = [
    place("item1:3", (3.02, 0.43, 7.39), 0, (1.052, 1, 1.16)),
    place("item1:2", (3.02, 1.44, 8.49), 0, (1.052, 1.13, 1.16)),
    place("item1", (3.02, 2.357, 9.62), 0, (1.052, 1.06, 1.2)),
]
OTURN = {"mo_dr_4nm6": 0, "mo_dr_5nm7": 0}
HEAD = "map kh1map/nm00_02.bin\nkh1_area 2\n"


def write(d=MADE, new=True):
    b = os.path.join(d, "graphics/mi/wd")
    [os.makedirs(os.path.join(b, x), exist_ok=True) for x in ("wd_nm#15/mdl", "wd_nm#14")]
    open(b + "/nm00_02_layout.txt", "w").write("\n".join(layout()) + "\n")
    if new:
        open(b + "/nm00_02_strip.txt", "w").write(
            "# Room 5's strip made new in KH1's pictures (tools/hd/kh1_rooms/nm5/strip5.py): walls, their stones, ground, flanks, fences\n"
            + "\n".join(strip().lines())
            + "\n"
        )
    o = [
        "# Halloween Town's room 5 (mi/wd/wd_nm #15, nm_03; collision #14) drawn as KINGDOM HEARTS FINAL MIX's nm00_02 (kh1_third),",
        '# laid out as Days\'s (docs/KH2_MAPS.md, "Halloween Town room 5").',
        HEAD
        + "# KH1's groups as rooms 1 and 7 show them: less its southern yards (8: Days's rooms 2 and 3) and with the hill's curl rolled up (3) as",
        "# Days's hill is, where KH1's script unrolls it (nm03.ard switches 3 off and 4 on, syscalls 63/62; its mo_guruguru)",
        "groups 4ef",
        "map_frame 1 1 1 0 0 0 0 0 0",
        "# in a cutscene drawn 0.035 lower: people are placed on the floor Days draws, that much under the one it walks them on",
        "shot_rise y -300 -300 -300 300 300 300 -0.035 -0.035",
        "include mi/wd/nm00_02_layout.txt",
        "include mi/wd/nm00_02_strip.txt",
    ] + objects()
    open(b + "/wd_nm#15/mdl/nm_03.kh2map.txt", "w").write("\n".join(o) + "\n")


def write_swap(d=MADE):
    b = os.path.join(d, "graphics/mo/mo#72/mdl")
    os.makedirs(b, exist_ok=True)
    o = [
        "# Halloween Town room 5's swap wall (mo/mo #72, nm_03_gate05: missions 601 to 606, 653, 654 put it in the strip's west wall by",
        "# gate 5, at the room's origin) as KH1's wall: its texture pattern animation shows nm03_hole.1 (whole), .2 (the opening) or .3 (the",
        "# small break); each made here of the room's own wall (nm00_02_strip.txt: the same line, stones and light), the breaks cut through",
        '# it along its stones\' joints (docs/KH2_MAPS.md, "Halloween Town room 5"). Drawn so only while the room is drawn as that map.',
        HEAD.split("\n")[0],
        "prop_faces",
    ] + swap().lines()
    open(b + "/nm_03_gate05.kh2map.txt", "w").write("\n".join(o) + "\n")


def write_coffin(d=MADE):
    """gate 4's coffin (mi/wd/wd_nm #16): KH1's, its lid with Days's (its rest: the lid closed, askew as Days's)"""
    b = os.path.join(d, "graphics/mi/wd/wd_nm#16/mdl")
    os.makedirs(b, exist_ok=True)
    sc = A((1.2, 0.7, 1.157))
    to = A((1.245, 0.02, -34.29))
    A((1.2102 + 0.0493, 0.75, -34.4888 + 0.0588))
    c, sn = 0.99609375, 0.0871582
    R = A([[c, 0, sn], [0, 1, 0], [-sn, 0, c]])
    lid = to + A((-0.0035, 0.874 + 0.05, -1.08)) * sc  # (the hinge's place, the lid closed and straight)
    ctr = A((to[0], lid[1], to[2]))
    at = R @ (lid - ctr) + ctr
    ang = np.degrees(np.arctan2(sn, c))
    o = [
        "# Halloween Town room 5's coffin (mi/wd/wd_nm #16: exit 4's model, its lid pushed back while the exit is open, nm_coffin_03, else shut,",
        "# nm_coffin_01) as KH1's (nm00_02's base, nm03.ard's lid item2, there laid open behind it: tilted over, it shuts on the base's",
        "# hinge edge), a fifth larger as Days's is long; the lid goes with Days's own (docs/KH2_MAPS.md, \"Halloween Town room 5\")",
        HEAD.split("\n")[0],
        "prop 24.0 2.9 -9.1 28.6 3.9 -6.7 26.2755 2.97 -7.896 %.3f %.3f %.3f 0 scale %g %g %g tex 9" % (*to, *sc),
        "objects nm03 0",
        "prop_object item2",
        "kh1_place item2 %.4f %.4f %.4f %.3f scale %g %g %g tilt 180 0 on polygon1" % (*at, TS * ang, *sc),
    ]
    open(b + "/nm_coffin.kh2map.txt", "w").write("\n".join(o) + "\n")


def outline(p):
    """the convex outline from above of those places, corners nearer than a finger dropped"""
    from scipy.spatial import ConvexHull

    q = p[:, [0, 2]]
    h = q[ConvexHull(q).vertices]
    o = [h[0]]
    for a in h[1:]:
        if np.linalg.norm(a - o[-1]) > 0.05:
            o.append(a)
    return A(o)


def collision():
    """the room's collision: Days's floors and gates, the drawn walls, a hull for each thing (reaching the wall behind it, so no pocket is left)"""
    from strip5 import frame
    from scipy.spatial import ConvexHull

    W, E, N = [frame(n)[1] for n in ("west", "east", "north")]
    solid = []
    f2 = lambda v: "%.2f" % v
    lines = []
    fence = lambda y0, y1, p, how: lines.append(
        "fence %s %s %s %s" % (f2(y0), f2(y1), " ".join("%.2f %.2f" % (a, b) for a, b in p), how)
    )
    lines += [
        "# Days's own floors kept (their heights exactly), but for its steps'; its gates (03 past the steps, 04 the coffin, 05 the swap wall) as they are",
        "keep grounds -90 -90 90 90 y -9 0.5",
        "drop_faces others",
        "# the drawn walls (nm00_02_strip.txt): all three stopped up to the wall's top, the camera on up (Days's ring behind its walls is 20 high)",
    ]
    for L in (W, E, N):
        for a in range(0, len(L) - 1, 4):
            q = L[a : a + 5]
            if len(q) < 2:
                continue
            t = q[:, 2].max() + 0.45
            fence(FOOT, t, q[:, :2], "seen")
            fence(t, 50, q[:, :2], "camera")
            fence(t, 50, q[:, :2], "bodies")
    lines.append("# the pillars: the yards' corner, the gate's two")
    for y0, y1, p in (
        (FOOT, 6.2, [(-7.0, -34.31), (-5.9, -34.31), (-5.56, -34.7), (-5.56, -36.4)]),
        (2.5, 9.2, [(-0.6, 10.52), (1.3, 10.52), (1.3, 11.42)]),
        (2.5, 9.2, [(4.76, 11.42), (4.76, 10.42), (6.9, 10.42)]),
    ):
        fence(y0, y1, p, "seen")
        fence(y1, 50, p, "bodies")
        fence(y1, 50, p, "camera")
    lines.append("# across the gateway, a finger behind Days's gate wall (gate03, z 11.09)")
    fence(2.5, 9.2, [(1.2, 11.4), (4.86, 11.4)], "seen")
    fence(9.2, 50, [(1.2, 11.4), (4.86, 11.4)], "bodies")
    fence(9.2, 50, [(1.2, 11.4), (4.86, 11.4)], "camera")
    lines.append("# the three steps, the brick flanks beside them")
    for y0, y1, z0, z1 in ((FOOT, 0.93, 6.84, 8.1), (FOOT, 2.005, 7.94, 9.2), (FOOT, 2.887, 9.05, 11.45)):
        lines.append("crate %g %g 1.23 %g 4.81 %g 4.81 %g 1.23 %g" % (y0, y1, z0, z0, z1, z1))
    xw = lambda z: np.interp(z, W[:, 1], W[:, 0])
    xe = lambda z: np.interp(z, E[:, 1], E[:, 0])
    for a, b in ((lambda z: xw(z) - 0.1, lambda z: 1.24), (lambda z: 4.8, lambda z: xe(z) + 0.1)):
        Z = (6.84, 9.05)
        lines.append(
            "wedge -0.95 "
            + " ".join(
                "%.3f %.3f %.3f" % v
                for v in ((a(Z[0]), -0.2, Z[0]), (b(Z[0]), -0.2, Z[0]), (b(Z[1]), 2.86, Z[1]), (a(Z[1]), 2.86, Z[1]))
            )
        )
        lines.append("crate -0.95 2.86 %.2f 9.05 %.2f 9.05 %.2f 11.1 %.2f 11.1" % (a(9.05), b(9.05), b(11.1), a(11.1)))
    solid.append(
        A([(-1.62, -36.4), (-1.55, -34.5), (-0.1, -35.5), (4.05, -35.6), (4.08, -36.4)])
    )  # behind the coffin: nobody between it and the wall (as Days's line there)
    solid.append(A([(-7.0, -34.31), (-5.9, -34.31), (-5.56, -34.7), (-5.56, -36.4), (-7, -36.4)]))
    # beside the steps: Days shuts the air over both slopes (its walls -1.59 6.21, 1.24 6.81, 1.24 11.09 and 4.82 11.09, 4.82 6.81, 8.64 6.81, all up to 20.08)
    solid.append(A([(-3.4, 5.83), (-1.59, 6.21), (1.2, 6.81), (1.2, 11.5), (-3.4, 11.5)]))
    solid.append(A([(4.86, 11.5), (4.86, 6.81), (9.6, 6.81), (9.6, 11.5)]))
    lines.append("# the coffin, a finger inside Days's gate04 faces about it")
    lines.append("crate -0.95 0.88 -1.5 -34.3 -0.4 -33.05 3.98 -33.35 3.98 -35.5 -0.1 -35.35")
    lines.append("# the tombstones, each its own hull drawn out to the wall behind it")
    np.r_[W[:, :2], [[np.nan] * 2], E[:, :2], [[np.nan] * 2], N[:, :2]]

    def back(h):
        best = (9, None)
        for L in (W, E, N):
            for a, b in zip(L[:-1, :2], L[1:, :2]):
                e = b - a
                for p in h:
                    k = np.clip((p - a) @ e / (e @ e), 0, 1)
                    q = a + k * e
                    d = np.linalg.norm(p - q)
                    if d < best[0]:
                        best = (d, (L[:, :2],))
        return best

    def hull(h, y0, y1, reach=0.95):
        d, L = back(h)
        if d < reach:
            L = L[0]
            o = []
            for p in h:
                b = (9, None)
                for a, c in zip(L[:-1], L[1:]):
                    e = c - a
                    k = np.clip((p - a) @ e / (e @ e), 0, 1)
                    q = a + k * e
                    b = min(b, (np.linalg.norm(p - q), tuple(q)))
                o.append(b[1])
            h = np.r_[h, A(o)]
            h = h[ConvexHull(h).vertices]
        k = [h[0]]
        for a in h[1:]:
            if np.linalg.norm(a - k[-1]) > 0.06:
                k.append(a)
        k = k[:-1] if np.linalg.norm(k[-1] - k[0]) < 0.06 else k
        lines.append("crate %.2f %.2f %s" % (y0, y1, " ".join("%.2f %.2f" % tuple(q) for q in k)))
        solid.append(A(k))

    turnd = lambda p, t: (lambda c, s: np.c_[p[:, 0] * c - p[:, 2] * s, p[:, 1], p[:, 0] * s + p[:, 2] * c])(
        np.cos(np.radians(t)), np.sin(np.radians(t))
    )
    for r in sorted(stones(), key=lambda r: r["at"][2]):
        p = (sf.KP[sf.KC[r["k"]]].reshape(-1, 3) - A(r["foot"])) * r["s"]
        p = turnd(p, r["turn"]) + A((r["at"][0], sunk(r) - 0.06, r["at"][2]))
        hull(outline(p), FOOT, p[:, 1].max())
    for name, ids, frm, to, turn, sc in things()[0]:
        p = (P[np.isin(COMP, ids)].reshape(-1, 3) - A(frm)) + A(to)
        if name.startswith("gargoyle"):
            lines.append("# " + name)
            hull(outline(p[p[:, 1] < 1.1]), FOOT, 1.25, 0.7)
            q = p[p[:, 1] > 1.1]
            hull(outline(q), 1.0, q[:, 1].max(), 0)
        if name.startswith("Zero"):
            lines.append("# " + name)
            hull(outline(p[p[:, 1] < 0.6]), FOOT, 0.8, 1.2)
            q = p[p[:, 1] > 1.0]
            hull(outline(q), 0.5, q[:, 1].max(), 0)
        if name == "a purple bush":
            c = (p.min(0) + p.max(0)) / 2
            r = min(0.42, 0.8 * min(p.max(0)[0] - p.min(0)[0], p.max(0)[2] - p.min(0)[2]) / 2)
            solid.append(A([(c[0] + r * np.cos(t), c[2] + r * np.sin(t)) for t in np.linspace(0, 2 * np.pi, 9)[:-1]]))
    lines.append(
        "# where bodies go: round all of those, and no gap narrower than a body left (Days shuts the air over its stones so too)"
    )
    for p in body_lines(W, E, N, solid):
        for a in range(0, len(p) - 1, 12):
            fence(FOOT, 50, p[a : a + 13], "bodies")
    return lines


def body_lines(W, E, N, solid, px=40, r=0.62):
    """the edges of the floor a disc of radius r gets over, the strip less its solids (px places a unit), as lines"""
    from scipy import ndimage as nd
    from PIL import Image as I, ImageDraw as D

    X0, Z0 = -9.0, -39.0
    im = I.new("L", (int(21 * px), int(52 * px)))
    d = D.Draw(im)
    q = lambda p: [tuple(v) for v in (A(p)[:, :2] - A((X0, Z0))) * px]
    d.polygon(q(np.r_[W[:, :2], [(W[-1, 0], 12.9), (E[-1, 0], 12.9)], E[::-1, :2], N[::-1, :2]]), fill=1)
    for k in solid:
        d.polygon(q(k), fill=0)
    free = np.asarray(im) > 0
    core = nd.distance_transform_edt(free) > r * px
    L, _ = nd.label(core)
    core = L == L[int((-20 - Z0) * px), int((2 - X0) * px)]
    keep = nd.distance_transform_edt(~core) <= r * px
    keep &= free
    print("floor under the body line: %.1f of %.1f" % (keep.sum() / px**2, free.sum() / px**2))
    o = []
    # its outline, corner to corner of the places, then straightened to within a twentieth
    G = np.pad(keep, 1)
    E_ = {}
    for (dy, dx), (p0, p1) in {
        (0, 1): ((0, 1), (1, 1)),
        (1, 0): ((1, 1), (1, 0)),
        (0, -1): ((1, 0), (0, 0)),
        (-1, 0): ((0, 0), (0, 1)),
    }.items():
        for y, x in np.argwhere(G[1:-1, 1:-1] & ~np.roll(G, (-dy, -dx), (0, 1))[1:-1, 1:-1]):
            E_.setdefault((x + p0[1], y + p0[0]), []).append((x + p1[1], y + p1[0]))

    def dp(p, e):
        if len(p) < 3:
            return p
        a, b = p[0], p[-1]
        v = b - a
        l = np.hypot(*v)
        t = np.hypot(*(p - a).T) if l < 1e-9 else np.abs(v[0] * (p[:, 1] - a[1]) - v[1] * (p[:, 0] - a[0])) / l
        k = int(t.argmax())
        return np.r_[dp(p[: k + 1], e)[:-1], dp(p[k:], e)] if t[k] > e else A([a, b])

    while E_:
        s0 = next(iter(E_))
        c = [s0]
        k = s0
        while k in E_:
            n = E_[k].pop()
            if not E_[k]:
                del E_[k]
            c.append(n)
            k = n
        if len(c) < 20:
            continue
        c = A(c) / px + A((X0, Z0))
        far = int(np.hypot(*(c - c[0]).T).argmax())
        c = np.r_[dp(c[: far + 1], 0.05)[:-1], dp(c[far:], 0.05)]
        run = [c[0]] if c[0, 1] < 11.2 else []
        for a, b in zip(c, c[1:]):
            ia, ib = a[1] < 11.2, b[1] < 11.2
            if ia != ib:
                run.append(a + (b - a) * (11.2 - a[1]) / (b[1] - a[1]))
            if ib:
                run.append(b)
            elif ia:
                o.append(run)
                run = []
        if len(run) > 1:
            o.append(run)
    return o


FOOT = -0.95


def write_collision(d=MADE):
    b = os.path.join(d, "graphics/mi/wd/wd_nm#14/collision.kh2map.txt")
    os.makedirs(os.path.dirname(b), exist_ok=True)
    o = [
        "# Halloween Town room 5's collision (room 8's too: mi/wd/wd_nm #14), for KINGDOM HEARTS FINAL MIX's nm00_02 drawn as",
        "# nm00_02_layout.txt and nm00_02_strip.txt lay it out: the strip alone is walked, as in Days (docs/KH2_MAPS.md,",
        '# "Halloween Town room 5"); generated by the maintainer\'s nm5/gen5.py.',
        "map kh1map/nm00_02.bin",
        "kh1_area 2",
        "map_frame 1 1 1 0 0 0 0 0 0",
    ] + collision()
    open(b, "w").write("\n".join(o) + "\n")


TS = 1
if __name__ == "__main__":
    if sys.argv[1:] == ["layout"]:
        write(new=False)
    else:
        write()
        write_swap()
        write_coffin()
        write_collision()
