"""gen6.py [out dir]: the settings of Halloween Town's rooms 6 and 9 (KH1's nm00_05 at Days's scale; docs/KH2_MAPS.md, "Halloween Town rooms 6 and 9").
KH1's lower level as it is; its upper level 9.65 (KH1's) lower, onto Days's, its wall between drawn that much shorter on its own line."""

import numpy as np
import os
from lib import MADE
from raw import T0, kC, kP, kT, kU, s

A = lambda v: np.array(v, float)
f3 = lambda v: (lambda t: "0" if t in ("-0", "") else t)(("%.3f" % v).rstrip("0").rstrip("."))
f2 = lambda v: (lambda t: "0" if t in ("-0", "") else t)(("%.2f" % v).rstrip("0").rstrip("."))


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


inv = lambda p: (A(p) - T0) / s
FLOOR = -47.0
DOWN = -9.65
FOOT = -40.66
TOP = -17.47  # KH1's heights: the crater's floor; how far the upper level goes; the wall's row kept, its top
FRAME = "map_frame %s %s %s 0 0 0 %s %s %s" % (s, s, s, T0[0], T0[1], T0[2])
V = kP.reshape(-1, 3)
VC = kC.reshape(-1, 4)[:, :3]
# ---- the wall between: KH1's 56 columns, its rows of one picture's height from the row kept up to where the top now is
WALL = np.isin(kT, (24, 25, 26, 27))
W = kP[WALL]
WT = kT[WALL]
WU = kU[WALL]
WC = kC[WALL][..., :3]
ROWS = [-40.66, -36.80, -32.93, -29.06, -25.20, -21.33, -17.47]


def ring(y):
    m = np.abs(W[..., 1] - y) < 0.03
    p = W[m]
    c = WC[m]
    np.arctan2(p[:, 2] - 28, p[:, 0])
    u = np.unique(p.round(2), axis=0)
    u = u[np.argsort(np.arctan2(u[:, 2] - 28, u[:, 0]))]
    g = [np.abs(p - q).max(1) < 0.02 for q in u]
    return A([p[i].mean(0) for i in g]), A([c[i].mean(0) for i in g])


R = [ring(y) for y in ROWS]
N = len(R[0][0])
assert all(len(r[0]) == N for r in R), [len(r[0]) for r in R]
RP = A([r[0] for r in R])
RC = A([r[1] for r in R])
for k in range(1, len(RP)):  # (the rows start at the same column)
    i = min(range(-2, 3), key=lambda i: np.abs(np.roll(RP[k], i, 0) - RP[k - 1])[:, [0, 2]].sum())
    RP[k] = np.roll(RP[k], i, 0)
    RC[k] = np.roll(RC[k], i, 0)
STEP = 3.865
top = TOP + DOWN
H = [FOOT + STEP * i for i in range(4)] + [top]
SRC = FOOT + (A(H) - FOOT) * (TOP - FOOT) / (top - FOOT)


def cell(j, k):
    """the picture KH1 has in column j of its row k, and which way it runs"""
    a, b = RP[k][j], RP[k][(j + 1) % N]
    for t, n, u in zip(W, WT, WU):
        ia = [i for i in range(3) if np.abs(t[i] - a).max() < 0.03]
        ib = [i for i in range(3) if np.abs(t[i] - b).max() < 0.03]
        if ia and ib and t[:, 1].mean() > a[1] + 0.5:
            return int(n), float(u[ia[0]][0]), float(u[ib[0]][0]), float(u[ia[0]][1])
    raise SystemExit("no wall at column %d row %d" % (j, k))


pts = []
faces = {}


def pt(p, st, c, seen={}):
    k = tuple(f3(v) for v in (*p, *st, *c))
    if k not in seen:
        seen[k] = len(pts)
        pts.append(" ".join(k))
    return seen[k]


at = lambda j, y: (
    A([np.interp(y, ROWS, RP[:, j, i]) for i in range(3)]),
    A([np.interp(y, ROWS, RC[:, j, i]) for i in range(3)]),
)


def wall():
    for j in range(N):
        for k in range(4):
            n, sa, sb, t0 = cell(j, k % 2)
            q = (j + 1) % N
            h = (H[k + 1] - H[k]) / STEP
            P4 = []
            for jj, ss in ((j, sa), (q, sb)):
                for r, t in ((k, 1.0), (k + 1, 1.0 - h)):
                    p, c = at(jj, SRC[r])
                    p[1] = H[r]
                    if r == 0:
                        d = A([p[0], 0, p[2] - 28])
                        d /= np.linalg.norm(d)
                        p = p - d * 0.012 - A([0, 0.04, 0])
                        t = min(
                            t, 0.996
                        )  # (its picture not past its own edge; over the row kept, whose edge the mesh cuts)
                    P4.append(pt(p, (ss, t), c))
            a, A2, b, B2 = P4
            faces.setdefault(n, []).extend([(a, b, B2), (a, B2, A2)])


# ---- the hole for the guillotine: KH1's floor laid on over it, two pictures by three, lit as the floor about it
FL = np.isin(kT, (19, 21, 22, 23)) & (np.abs(kP[..., 1] - FLOOR).max(1) < 0.9)
fv = kP[FL].reshape(-1, 3)
fc = kC[FL][..., :3].reshape(-1, 3)
HX0, HX1, HZ0, HZ1 = -12, -4, 20, 32


def floor_pic(x, z):
    """the picture on the cell whose corner is (x,z), told by the floor's own two by two"""
    for dx in (0, -16, 16, 8, -8):
        for dz in (0, 16, -16):
            m = (
                FL
                & (np.abs(kP[..., 0].mean(1) - (x + dx + 2)) < 1.99)
                & (np.abs(kP[..., 2].mean(1) - (z + dz + 2)) < 1.99)
            )
            for t, n, u in zip(kP[m], kT[m], kU[m]):
                if np.allclose(t[:, [0, 2]] % 4, 0, atol=0.02):
                    return int(n)


OLD = {}
for p, c in zip(fv.round(2), fc):
    OLD.setdefault((p[0], p[2]), []).append(c)


def lit():
    G = {
        k: np.mean(v, 0)
        for k, v in OLD.items()
        if abs(k[0] / 4 - round(k[0] / 4)) < 0.01 and abs(k[1] / 4 - round(k[1] / 4)) < 0.01
    }
    G.setdefault((-8.0, 24.0), A((0.3, 0.3, 0.4)))
    G.setdefault((-8.0, 28.0), A((0.3, 0.3, 0.4)))
    dark = [k for k in G if any((k[0] - x) ** 2 / a**2 + (k[1] - z) ** 2 / b**2 < 1 for x, z, a, b in RELIT)]
    free = set(dark)
    for _ in range(400):
        for k in dark:
            q = [G[(k[0] + a, k[1] + b)] for a, b in ((4, 0), (-4, 0), (0, 4), (0, -4)) if (k[0] + a, k[1] + b) in G]
            G[k] = np.mean(q, 0)
    return G, free


# the hut's shadow, the lamp's glow by the hole, the dark under the ruins and the guillotine: (x, z, how far)
RELIT = [(-17, 42, 13, 10), (-6, 33, 7, 10), (3, 22, 17, 13)]
CELLS = []


def floor():
    G, free = lit()
    cells = sorted(
        {(x + a, z + b) for x, z in free for a in (-4, 0) for b in (-4, 0)}
        | {(x, z) for x in range(HX0, HX1, 4) for z in range(HZ0, HZ1, 4)}
    )
    for x, z in cells:
        k = [(x, z), (x + 4, z), (x + 4, z + 4), (x, z + 4)]
        if not all(c in G for c in k):
            continue
        CELLS.append((x, z))
        n = floor_pic(x, z)
        i = [pt((a, FLOOR, b), ((a - x) / 4, (b - z) / 4), G[(a, b)]) for a, b in k]
        faces.setdefault(n, []).extend([(i[0], i[2], i[1]), (i[0], i[3], i[2])])


def hides():
    """boxes over the cells drawn anew, runs along x joined"""
    o = []
    c = set(CELLS)
    hole = (HX0, HZ0, HX1, HZ1)
    o.append(hole)
    c -= {(x, z) for x in range(HX0, HX1, 4) for z in range(HZ0, HZ1, 4)}
    while c:
        x, z = min(c, key=lambda v: (v[1], v[0]))
        e = x
        while (e + 4, z) in c:
            e += 4
        f = z
        while all((q, f + 4) in c for q in range(int(x), int(e) + 4, 4)):
            f += 4
        o.append((x, z, e + 4, f + 4))
        c -= {(q, w) for q in range(int(x), int(e) + 4, 4) for w in range(int(z), int(f) + 4, 4)}
    return [
        "hide_faces %s %s %s %s %s %s tex 19 21 22 23"
        % tuple(map(f2, (a - 0.03, -47.9, b - 0.03, p + 0.03, -46.2, q + 0.03)))
        for a, b, p, q in o
    ]


# ---- things
from props import pieces

KP = pieces("k_g0.txt")
comp = KP["comp"]
PP = KP["P"]


def corner(i):
    p = np.unique(PP[comp == i].reshape(-1, 3).round(3), axis=0)
    o = PP[comp != i].reshape(-1, 3)
    lo, hi = p.min(0) - 0.3, p.max(0) + 0.3
    o = o[((o >= lo) & (o <= hi)).all(1)]
    if not len(o):
        return p[0]
    d = [np.abs(o - c).sum(1).min() for c in p[:80]]
    c = p[int(np.argmax(d))]
    if max(d) < 0.02:
        print(
            "piece",
            i,
            "told by a corner of",
            [
                int(j)
                for j in np.unique(comp)
                if j != i and (np.abs(PP[comp == j].reshape(-1, 3) - c).max(1) < 0.012).any()
            ],
        )
    return p[int(np.argmax(d))]


name = lambda i: " ".join(map(f3, corner(i)))
OFF = {
    "the hut and its roof": (4, 7),
    "the seventh rock": (3,),
    "the guillotine and its shaft": tuple(range(10, 17)),
    "the third lamp": (56, 57),
    "the trees by the bridge": (83, 84, 85, 86),
    "the spike in the middle of the arch, where one can stand": (49,),
}
box = lambda i: (PP[comp == i].reshape(-1, 3).min(0), PP[comp == i].reshape(-1, 3).max(0))


def move(ids, frm, to, sc=(1, 1, 1)):
    return wrap(
        "move_pieces %s %s 0" % (" ".join(map(f3, frm)), " ".join(map(f3, to)))
        + ("" if sc == (1, 1, 1) else " scale %s %s %s" % tuple(map(f3, sc)))
        + " at",
        [name(i) for i in ids],
    )


ROCK17 = (0, 0, 1.93 / s)


def lay():
    G = [
        A([(-44, FLOOR, -14), (44, FLOOR, 70), (44, FLOOR, -14)]),
        A([(-44, FLOOR, -14), (-44, FLOOR, 70), (44, FLOOR, 70)]),
    ]
    w = [(-44, -14), (44, -14), (44, 30), (44, 46), (44, 70), (-44, 70)]
    return ["lay_ground 0.75 5 flat tex 11 19 21 22 23 walk " + " ".join("%s %s" % (f2(a), f2(b)) for a, b in w)] + [
        "lay_ground_face " + "  ".join(" ".join(map(f3, q)) for q in t) for t in G
    ]


def mesh():
    """the upper level down, evenly: KH1's bridge, its posts and its ground as they are to each other"""
    P = [(-900, -900), (900, -900), (900, 900), (-900, 900)]
    o = wrap("stretch_mesh", ["%s %s %s 0 %s" % (f3(x), f3(z), f3(x), f3(z)) for x, z in P]) + [
        "stretch_mesh_faces 0 1 2 0 2 3"
    ]
    return o + ["stretch_mesh_levels %d 4 -100 0 -30 0 -20 %s 100 %s" % (i, f3(DOWN), f3(DOWN)) for i in range(4)]


MODEL = "wd_nm#18/mdl/nm_05"


def seam():
    """behind the far hills' foot, whose blended picture the port lays .004 higher: no sky between it and the rim"""
    e = {}
    for q, c in zip(kP[kT == 11], kC[kT == 11]):
        for i in range(3):
            a, b = q[i], q[(i + 1) % 3]
            if abs(a[1] + 15.031) < 0.01 and abs(b[1] + 15.031) < 0.01:
                e[tuple(sorted((tuple(a.round(2)), tuple(b.round(2)))))] = (a, b, c[i][:3], c[(i + 1) % 3][:3])
    for a, b, ca, cb in e.values():
        if a[0] * (b[2] - 28) - (a[2] - 28) * b[0] < 0:
            a, b, ca, cb = b, a, cb, ca
        n = np.linalg.norm(b - a) / 4
        o = lambda p: p + A((p[0], 0, p[2] - 28)) / np.hypot(p[0], p[2] - 28) * 0.03
        I = [
            pt(o(p) + A((0, DOWN + h, 0)), (u, 0.5 + h), c)
            for p, u, c in ((a, 0, ca), (b, n, cb))
            for h in (-0.05, 0.035)
        ]
        faces.setdefault(22, []).extend([(I[0], I[2], I[3]), (I[0], I[3], I[1])])
    print(len(e), "edges at the hills' foot")


def main():
    wall()
    floor()
    seam()
    L = []
    L += (
        [
            "# Halloween Town rooms 6 and 9 (mi/wd/wd_nm #18, nm_05: one drawn room for both) as KINGDOM HEARTS FINAL MIX's",
            "# nm00_05 (Manor Ruins, area 8) at Days's scale, its upper level on Days's (docs/KH2_MAPS.md, \"Halloween Town rooms 6",
            '# and 9"); generated by tools/hd/kh1_rooms/nm6/gen6.py.',
            "map kh1map/nm00_05.bin",
            "kh1_area 8",
            FRAME,
            "# (groups 1 and 2 are the ruins: Days has none)",
            "groups 1",
            "mesh_over 0",
            "# (its sky's cap lies on its picture's edge: the horizon's purple showed in it where a cutscene looks up)",
            "sky_ends 1",
            "# the upper level 9.65 down: the crater is 22 of Days's deep, not 34",
        ]
        + mesh()
        + lay()
    )
    L += [
        "# the wall between, drawn that much shorter on its own line, its pictures their own size",
        "hide_faces -40 %s -12 40 -17.3 70 tex 24 25 26 27" % f3(FOOT - 0.05),
    ]
    for k, v in OFF.items():
        L += ["# not in Days: " + k] + wrap("hide_pieces at", [name(i) for i in v])
    L += ["# the fifth rock where Days has it"] + move((17,), (0, 0, 0), ROCK17)
    L += [
        "# the floor over the guillotine's hole, and lit anew where the hut, the ruins and the lamps now gone darkened",
        "# or warmed it",
    ] + hides()
    L += ["kh1_effect_off 100 101 102 104 106 107"]
    L += wrap("add_points", pts)
    for n in sorted(faces):
        L += wrap("add_point_faces %d" % n, ["%d %d %d" % t for t in faces[n]])
    d = os.path.join(MADE, "graphics/mi/wd")
    os.makedirs(os.path.join(d, "wd_nm#18/mdl"), exist_ok=True)
    open(os.path.join(d, MODEL + ".kh2map.txt"), "w", newline="\n").write("\n".join(L) + "\n")
    print(
        len(pts),
        "points",
        sum(map(len, faces.values())),
        "triangles",
        {k: len(v) for k, v in faces.items()},
        len(CELLS),
        "floor cells",
    )


if __name__ == "__main__":
    main()
