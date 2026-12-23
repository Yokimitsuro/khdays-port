"""r7.py: writes room 7's settings: KH1's nm00_02 laid on Days's river yard (lay7.py's plan), its props put where Days's stand, at their size"""

pass
import numpy as np
import os
from kit import A, Floor, GRP, NRM, boxof, carried, days_grounds, f3, foot, hide, move, only
from things import BX, P, T, dthings, group, kthings
from raw5 import COMP, K1
from lib import MADE, load
from mesh import Mesh, lay_ground, layers
import lay7
from lay7 import LEDGES, ledge_plan

W = lay7.WARP
S, Y = 1.0, -3.35
K_ = kthings()
D_, _dd = dthings("7")
mid = lambda r: (r["lo"] + r["hi"]) / 2
STEP = lambda t: (
    -12.45 < t[:, 0].min()
    and t[:, 0].max() < -6.5
    and 13.3 < t[:, 2].min()
    and t[:, 2].max() < 16.9
    and np.ptp(t[:, 1]) < 0.05
    and t[0, 1] > -6.5
)  # (the stone steps' treads: KH1's grass runs on under its own)
within = lambda t, b: (
    b[0] - 0.06 < t[:, 0].min()
    and t[:, 0].max() < b[2] + 0.06
    and b[1] - 0.06 < t[:, 2].min()
    and t[:, 2].max() < b[3] + 0.06
)
RAILS = [
    (-19.6, -1.8, -15.3, -0.4),
    (-19.6, 1.4, -15.3, 3.3),
    (-15.3, -1.2, -11.2, -0.4),
    (-15.3, 1.4, -11.2, 2.2),
    (-11.2, -1.4, -7.7, -0.4),
    (-11.2, 1.5, -7.7, 2.4),
    (-7.75, -2.65, -6.15, -0.78),
    (-7.75, 1.75, -6.15, 3.65),
]
FLAT = [
    (-19.6, -1.0, -15.3, 2.25),
    (-15.3, -0.5, -13.1, 1.5),
    (-13.1, -0.5, -11.2, 1.5),
    (-11.2, -1.05, -9.1, 2.05),
    (8.4, 6.7, 9.7, 8.0),
]  # the deck, the sunk pumpkin's lid


# (the top tread stays, laid a little under its stone, sloping down to its front: left out, KH1's grass fell away through the hole, a dip about the step)
def tread(back, front, xb=-6.59, xf=-7.6, za=13.4, zb=16.78):
    return [
        A(t)
        for t in (((xf, front, zb), (xb, back, zb), (xb, back, za)), ((xf, front, zb), (xb, back, za), (xf, front, za)))
    ]


SL = [
    (-6.60, -0.709),
    (-6.74, -0.95),
    (-7.1, -1.35),
    (-7.7, -2.2),
    (-8.9, -3.4),
    (-10.05, -4.6),
    (-11.2, -5.8),
    (-12.45, -7.1),
]  # (under the stones: over at the back edge, inside the top one, then under each one's front)
TOP = [t for (xa, ya), (xc, yc) in zip(SL, SL[1:]) for t in tread(ya, yc, xa, xc)]
UNDER = TOP
DG = A(
    [t for t in days_grounds("dcn19.txt") if not STEP(t) and not any(within(t, b) for b in RAILS)] + [A(t) for t in TOP]
)
ONLEDGE = lambda t: np.ptp(t[:, 1]) < 0.05 and any(within(t, b) and abs(t[0, 1] - y) < 0.1 for b, y, *_ in LEDGES)
EARTH = [
    t
    for t in DG
    if not ONLEDGE(t)
    and not any(within(t, b) and (np.ptp(t[:, 1]) < 0.05 or b[1] > -1.1 and b[3] < 2.3 or b[0] > 8) for b in FLAT)
]
FL = Floor(A([t for t in DG if not ONLEDGE(t)]))
YARD = [(-19.4, -11.2), (12.9, -9.8), (12.8, 18.3), (-19.0, 19.3)]
EARTH_ = [t for t in EARTH if not any(np.array_equal(t, u) for u in TOP)] + UNDER


def kg():
    m = np.isin(T, (1, 24)) & (np.abs(NRM[:, 1]) > 0.35) & np.isin(GRP, [0, 1, 2, 3, 5, 6, 7, 9])
    q = P[m].copy()
    n = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])
    f = n[:, 1] < 0
    q[f] = q[f][:, ::-1]
    return Floor(q[np.abs(n[:, 1]) > 1e-5])


def back(t):  # (KH1's place whose plan is there)
    k = A([-30.0, 5.0])
    f = lambda q: A(W([tuple(q)]))[0]
    for _ in range(30):
        e = f(k) - A(t)
        J = np.stack([(f(k + d) - f(k)) / 1e-3 for d in (A([1e-3, 0]), A([0, 1e-3]))], 1)
        k = k - np.linalg.lstsq(J, e, rcond=None)[0]
    assert np.hypot(*(f(k) - A(t))) < 1e-3, t
    return tuple(k)


STEPS = [
    [back((x, a)), back((x, a + 1.06))] for x in (-6.5, -7.62, -5.5) for a in (13.5, 15.62)
]  # (places along the top step's back edge, under its front, and where KH1's ground begins to fall behind it)
KG = kg()
MESH = Mesh(
    W,
    [[q for q, _ in lay7.ledge_pairs(l)][i : i + 2] for l in LEDGES for i in (0, 2) if i < len(lay7.ledge_pairs(l))]
    + [k for k, _ in lay7.L]
    + [[(x, z) for x in (-16.6, -14.6)] for z in (6.6, 7.6)]
    + STEPS,
    (-38.5, -10.0, -15.5, 19.0),
    2.4,
    [(-37.0, 1.4, 2.2, 0.9), (-33.0, 1.4, 2.2, 0.9), (-29.0, 1.4, 2.2, 0.9), (-26.8, 1.1, 3.0, 0.9)],
    S,
    Y,
    KG,
    FL,
    YARD,
    must=sum(len(lay7.ledge_pairs(l)) for l in LEDGES),
)
EF = Floor(A(EARTH))
PUMP = (17, 42)
TILE = ["stretch_mesh_tile 2:s", "stretch_mesh_tile 1", "stretch_mesh_tile 41:s"][:2]
DB = (lambda D, n: D["P"][(n != "nm04_011")])(
    *(lambda D: (D, np.array([k.split("#")[-1] for k in D["key"]])))(load("d7.txt"))
)  # (Days's room as drawn, less its water)


def bank(x, z, top):
    """how high Days's bank stands at a place, as drawn (its collision has walls there), the first under a height"""
    o = []
    for t in DB[
        (DB[..., 0].min(1) <= x) & (DB[..., 0].max(1) >= x) & (DB[..., 2].min(1) <= z) & (DB[..., 2].max(1) >= z)
    ]:
        d = (t[1, 0] - t[0, 0]) * (t[2, 2] - t[0, 2]) - (t[2, 0] - t[0, 0]) * (t[1, 2] - t[0, 2])
        if abs(d) < 1e-6:
            continue
        u = ((x - t[0, 0]) * (t[2, 2] - t[0, 2]) - (t[2, 0] - t[0, 0]) * (z - t[0, 2])) / d
        v = ((t[1, 0] - t[0, 0]) * (z - t[0, 2]) - (x - t[0, 0]) * (t[1, 2] - t[0, 2])) / d
        if min(u, v, 1 - u - v) > -1e-6:
            y = t[0, 1] + (t[1, 1] - t[0, 1]) * u + (t[2, 1] - t[0, 1]) * v
            y < top - 0.15 and o.append(float(y))
    return max(o) if o else None


WATER = (-2.91, -6.16)  # (KH1's, Days's: level all along; the bed under it 0.44 in Days, 0.39 in KH1)


def level_water(M):
    for i, l in enumerate(M.L):
        M.L[i] = [(-20.0, -3.3), (-3.3, -3.3), (WATER[0], WATER[1] - WATER[0])] + [
            e for e in l if e[0] > WATER[0] + 0.25
        ]


def seat_ledges(M):
    """the places at the ledges' corners in the bank: their own ground's height onto Days's bank there"""
    LF.clear()
    for l in LEDGES:
        (kr, kb, k0, k1, kx, ky, y, f), (dr, db, d0, d1) = ledge_plan(*l)
        q = lay7.ledge_pairs(l)
        foot = [
            max([h for h in layers(EF, d[0], d[1] + e) if h < l[1] - 0.15], default=None) or bank(d[0], d[1] + e, l[1])
            for (_, d), e in zip(q[2:], (0.12, -0.12))
        ]
        foot = [max(l[1] - 1.1, -6.75 if v is None else v) for v in foot]
        LF.append(foot or [l[1] - (y - ky)])
        for (k, d), yr, yt in zip(q, (y, y, ky, ky), (l[1] - 0.06, l[1] - 0.06, *foot)):
            i = np.linalg.norm(M.K - A(k), axis=1).argmin()
            assert np.linalg.norm(M.K[i] - A(k)) < 1e-3, (l, k, "no place of the mesh")
            M.L[i] = [(-20.0, -3.3), (-3.3, -3.3), (WATER[0], WATER[1] - WATER[0])][
                : 3 if yr > WATER[0] + 0.05 else 2 if yr > -3.29 else 1
            ] + [(yr, yt - yr), (yr + 1.6, Y), (40.0, Y)]


LF = []
level_water(MESH)
seat_ledges(MESH)


def lean_east(M, again=False):
    """the east wall on Days's: its face where Days's stands at each height (KH1's leans in, Days's out, a ladder before it), its bricks' and its iron's tops at Days's"""
    import eastwall as E

    take = lambda B: M.fwd(M.cut(B[(B[..., 2].min(1) < 21) & (B[..., 2].max(1) > -11)]))
    OB, OI = take(E.KB), take(E.KI)
    Z = np.arange(-9.3, 18.21, 0.5)
    nn = lambda v: np.nan if v is None else v

    def rows(B, I):
        return A(
            [
                [nn(E.face(s, y)) for y in (0.7, 1.6, 2.4, 3.0)] + [nn(E.top(s)), nn(E.top(E.cross(I, z)))]
                for z in Z
                for s in (E.cross(B, z),)
            ]
        )

    d, o = rows(E.DBR, E.DI), rows(OB, OI)

    def smooth(v, side):
        v = np.where(np.isnan(v), np.interp(Z, Z[~np.isnan(v)], v[~np.isnan(v)]), v)
        k = lambda i: [
            j for j in range(len(Z)) if abs(Z[j] - Z[i]) < 1.6 and (not side or (Z[j] < 6.9) == (Z[i] < 6.9))
        ]
        return A([np.median(v[k(i)]) for i in range(len(Z))])

    D = [smooth(d[:, i], True) if i > 3 else smooth(d[:, i], False) for i in range(6)]
    O = [smooth(o[:, i], i > 3) for i in range(6)]
    n = 0
    fit = A([np.polyfit([0.7, 1.6, 2.4, 3.0], [D[i][j] - O[i][j] for i in range(4)], 1) for j in range(len(Z))])
    for i, (k, t) in enumerate(zip(M.K, M.T)):
        x0 = np.interp(t[1], Z, D[0])
        q = t[0] - x0
        w = (
            np.clip((q + 1.7) / 1.0, 0, 1)
            * np.clip((6.0 - q) / 4.2, 0, 1)
            * np.clip((t[1] + 11.0) / 1.5, 0, 1)
            * np.clip((20.0 - t[1]) / 1.5, 0, 1)
        )
        if w <= 0:
            continue
        f = lambda y: float(np.polyval([np.interp(t[1], Z, fit[:, 0]), np.interp(t[1], Z, fit[:, 1])], y)) * w
        g = lambda v: float(np.interp(t[1], Z, v))
        rb, ri = g(O[4]) - Y, g(O[5]) - Y
        ub, ui = (g(D[4]) - g(O[4])) * w, (g(D[5]) - g(O[5])) * w
        n += 1
        was = [e[1] for e in M.N[i]] if M.N[i] else (0, 0, 0)
        M.N[i] = [
            (h, x + v, 0.0)
            for (h, x, _), v in zip([(0.3 - Y, f(0.3), 0.0), (3.6 - Y, f(3.6), 0.0), (12.0, f(3.6), 0.0)], was)
        ]
        if again:
            continue
        l = [e for e in M.L[i] if e[0] < rb - 1.2]
        M.L[i] = l + [(rb, Y + ub), (max(ri, rb + 0.4), Y + ui), (max(ri, rb + 0.4) + 3, Y + ui * 0.5), (40.0, Y)]
    print(
        "the east wall:",
        n,
        "places leaned; aside at the top %.2f to %.2f, bricks up %.2f to %.2f, iron %.2f to %.2f"
        % (
            *(lambda v: (v.min(), v.max()))(fit[:, 0] * 3.6 + fit[:, 1]),
            (D[4] - O[4]).min(),
            (D[4] - O[4]).max(),
            (D[5] - O[5]).min(),
            (D[5] - O[5]).max(),
        ),
    )


lean_east(MESH)
lean_east(MESH, True)
lean_east(MESH, True)


def ledge(n):
    """KH1's ledge, slab and block, laid on Days's: its top level with Days's, its river edge and its ends on Days's, the block's foot in Days's bank"""
    b, top, way, k, _ = l = LEDGES[n]
    (kr, kb, k0, k1, kx, ky, y, f), (dr, db, d0, d1) = ledge_plan(*l)
    sx = (db - dr) / (kb - kr)
    fx = dr + (kx - kr) * sx
    sy = max(1.0, (top - min(LF[n]) + 0.03) / (y - ky))
    s = (sx + 0.02, sy, (d1 - d0 + 0.03) / (k1 - k0))
    q = np.r_[P[f].reshape(-1, 3), A([k[:3], k[3:]])]
    print("ledge", b, "scale", np.round(s, 3), "foot", round(fx, 2), np.round(LF[n], 2))
    return "move_part %s %s %s 0 scale %s %s %s tex 1 11" % (
        " ".join(map(f3, (*(q.min(0) - 0.02), *(q.max(0) + 0.02)))),
        " ".join(map(f3, (kr, y, (k0 + k1) / 2))),
        " ".join(map(f3, (dr, top, (d0 + d1) / 2))),
        *map(f3, s),
    )


def low(x, z, r=0.0):
    o = []
    for a, b in ((x, z), (x - r, z), (x + r, z), (x, z - r), (x, z + r)):
        l = layers(EF, a, b)
        l and o.append(l[-1])
    return min(o) if o else Y + 3.05


def props():
    o = []
    used = set()
    size = lambda i: D_[i]["hi"] - D_[i]["lo"]
    dm = lambda i: (mid(D_[i])[0], mid(D_[i])[2])

    def put(name, ids, to, s, turn=0, sink=0.04, y=None):
        e = boxof(ids)
        s = (s,) * 3 if np.isscalar(s) else s
        r = 0.3 * min(e[1][0] - e[0][0], e[1][2] - e[0][2]) * s[0]
        o.append((name, list(ids), foot(ids), (to[0], low(*to, r) - sink if y is None else y, to[1]), turn, s, False))
        used.update(ids)

    for d, ids in (
        (1, [40, 41]),
        (3, only(K_[116]["ids"], PUMP)),
        (5, [119, 121]),
        (6, [144, 145]),
        (7, None),
        (8, None),
        (9, [65, 66]),
    ):
        if ids is None:
            q = [[86, 87], [120, 122]]
            [W(foot(g)[[0, 2]]) for g in q]
            ids = min(q, key=lambda g: np.linalg.norm(W(foot(g)[[0, 2]]) - A(dm(d))))
        a, b = boxof(ids)
        s = size(d)[0] / ((b - a)[0] + (b - a)[2]) * 2
        print("pumpkin", dm(d), ids, "from", W(foot(ids)[[0, 2]]).round(2), "x%.2f" % s)
        y = low(*dm(d), 0.12) - 0.06 * (b - a)[1] * s
        put("a pumpkin", ids, dm(d), s, y=y)
    g = list(K_[117]["ids"])
    put("the bridge's gate", g, dm(4), size(4)[1] / (boxof(g)[1] - boxof(g)[0])[1], y=D_[4]["lo"][1])
    # the tree behind the north wall: Days's place and top, its foot on the ground out there
    g = only(K_[36]["ids"], (14,))
    y = float(MESH.fwd(foot(g))[1])
    put("the tree behind the wall", g, dm(0), (D_[0]["hi"][1] - y) / (boxof(g)[1] - boxof(g)[0])[1], y=y)
    return o, used


def rest(used):
    """every other loose thing: whole, KH1's size, its foot where the plan puts it"""
    skip = set(used) | {
        c
        for c in BX
        if BX[c][2] & {1, 2, 22, 7, 41, 39, 43, 11, 13, 16, 25, 28, 12, 47, 24}
        or BX[c][4] & {8, 10, 4, 3}
        or max((BX[c][1] - BX[c][0])[[0, 2]]) > 9
    }
    ids = [c for c in BX if c not in skip]
    o = []
    for g in group(ids, A([BX[c][0] for c in ids]), A([BX[c][1] for c in ids]), 0.1):
        f = foot(g)
        o.append(("", g, f, tuple(MESH.fwd(f)), 0, (S, S, S), False))
    return o


def kh1():
    q = lambda *v: " ".join(map(f3, v))
    o = [
        "# the steps down to the river (five of nm03.ard's six blocks, at Days's five steps' size) and the bridge's gate",
        "objects nm03 0 item1:4 item1:5 item1:6 item1:7 item1:8 mo_dr_5nm7 mo_dr_4nm3 mo_dr_4nm6 mo_dr_3nm1",
    ]
    for i, (x, t) in enumerate(((-7.17, -0.77), (-8.33, -1.95), (-9.485, -3.14), (-10.625, -4.33), (-11.76, -5.52))):
        o.append("kh1_place item1:%d %s 0 scale 1 1.25 1.22" % (4 + i, q(x + 0.02, t - 0.625, 15.09)))
    f = foot(K_[117]["ids"])
    m = mid(D_[4])
    s = (D_[4]["hi"] - D_[4]["lo"])[1] / (boxof(K_[117]["ids"])[1] - boxof(K_[117]["ids"])[0])[1]
    g = A((m[0], D_[4]["lo"][1], m[2])) + (A((-38.793, 3.633, 1.401)) - f) * s
    return o + ["kh1_place mo_dr_5nm7 %s 0" % q(*g)]


NORTHBARS = [10, 11, 14, 16, 17, 19, 21, 24, 25, 27]


def under_bed(M, y=-6.63):
    """our own sheet under the river's bed in the bed's picture and light: the bed and the banks' feet, cut and laid apart, meet to millimetres, and the sky showed between"""
    bed = (
        (T == 1)
        & (P[..., 1].max(1) < -3.1)
        & (P[..., 1].min(1) > -3.5)
        & (P[..., 2].min(1) > -13)
        & (P[..., 2].max(1) < 22)
    )
    q = M.fwd(P[bed].reshape(-1, 3))
    m = np.isfinite(q).all(1)
    q = q[m]
    A(K1["U"][bed]).reshape(-1, 2)[m]
    col = A(K1["C"][bed]).reshape(-1, A(K1["C"][bed]).shape[-1])[m][:, :3]
    G = []
    for t, u in zip(
        M.fwd(P[bed]), A(K1["U"][bed])
    ):  # (its picture's size and way, the middle of its faces': it starts anew here and there)
        e = np.stack([t[1] - t[0], t[2] - t[0]])[:, [0, 2]]
        if np.isfinite(e).all() and abs(np.linalg.det(e)) > 0.3:
            G.append(np.linalg.solve(e, np.stack([u[1] - u[0], u[2] - u[0]])))
    f = np.vstack([np.median(G, 0), [0, 0]])
    X = (-15.6, -13.5, -11.5)
    Z = np.linspace(-11.4, 19.6, 9)
    o = []
    F = []
    from scipy.spatial import cKDTree

    t = cKDTree(q[:, [0, 2]])
    for z in Z:
        for x in X:
            d, i = t.query((x, z), 6)
            c = (col[i] / (d + 0.3)[:, None]).sum(0) / (1 / (d + 0.3)).sum()
            u = A([x, z, 1]) @ f
            o.append(" ".join(map(f3, (x, y, z, *u, *c))))
    for j in range(len(Z) - 1):
        for i in range(2):
            a = j * 3 + i
            F += ["%d %d %d" % (a, a + 3, a + 1), "%d %d %d" % (a + 1, a + 3, a + 4)]
    return (
        ["# under the river's bed: our own sheet, seen where the bed and the banks' feet part by a hair"]
        + ["add_points " + "  ".join(o[i : i + 3]) for i in range(0, len(o), 3)]
        + ["add_point_faces 1 " + "  ".join(F)]
    )


def bridge(M):
    """KH1's bridge on Days's: the rails' corners, section by section, at Days's rails' sides, tops and undersides, their flared ends raised to Days's, the deck's
    corners on Days's deck (`stretch_corners`: before the mesh, so each is where the mesh lays it there)"""
    import rail

    G = [t for k, t in rail.D if k == "ground"]
    F_ = Floor(A([t[[0, i, i + 1]] for t in G for i in range(1, len(t) - 1)]))
    o = []

    def put(k, to):  # (KH1's place whose laid place is `to`)
        q = A(k)
        for _ in range(40):
            e = M.fwd(q) - A(to)
            J = np.stack([(M.fwd(q + d) - M.fwd(q)) / 1e-3 for d in np.eye(3) * 1e-3], 1)
            q = q - np.linalg.lstsq(J, e, rcond=None)[0]
            if np.abs(e).max() < 2e-4:
                break
        assert np.abs(M.fwd(q) - A(to)).max() < 2e-3, (k, to)
        return (float(k[1]), "%s %s %s %s %s" % (f3(k[0]), f3(k[2]), f3(q[0]), f3(q[1] - k[1]), f3(q[2])), k)

    for c, s in ((8, 1), (9, -1)):
        k = np.unique(P[COMP == c].reshape(-1, 3).round(4), axis=0)
        w = M.fwd(k)
        done = set()
        for j in np.argsort(k[:, 0]):
            if k[j, 0] > -26.9 or j in done:
                continue
            i = [m for m in range(len(k)) if abs(k[m, 0] - k[j, 0]) < 0.12]
            done |= set(i)
            assert len(i) == 4, (c, k[i])
            x = float(w[i, 0].mean())
            x = next((b for b in (-15.268, -11.213, -7.66) if abs(b - x) < 0.22), max(x, -19.6))
            v = rail.days(min(max(x, -19.58), -7.67) + (0.004 if x < -12 else -0.004), s)
            z = sorted(float((q[0][2] + q[1][2]) / 2) for n, _, q in v if n == "wall")
            top = [
                float((q[0][1] + q[1][1]) / 2)
                for n, _, q in v
                if n == "ground" and abs(q[0][2] - q[1][2]) < 1.3 and z[0] - 0.1 < (q[0][2] + q[1][2]) / 2 < z[-1] + 0.1
            ]
            und = [
                float((q[0][1] + q[1][1]) / 2)
                for n, _, q in v
                if n == "ceiling" and z[0] - 0.1 < (q[0][2] + q[1][2]) / 2 < z[-1] + 0.1
            ]
            hi = w[i, 1].mean()
            m_ = w[i, 2].mean()
            for n in i:
                up = w[n, 1] > hi
                b = z[0] if w[n, 2] < m_ else z[-1]
                o.append(put(k[n], (x, max(top) if up else min(und), b + (0.03 if w[n, 2] < m_ else -0.03) * up)))
        for j in range(len(k)):
            if (
                k[j, 0] > -26.9
                and w[j, 1] > -0.815
                and (h := [q for q in layers(F_, w[j, 0], w[j, 2]) if q > -0.62])
                and max(h) > w[j, 1] + 0.01
            ):
                o.append(put(k[j], (w[j, 0], max(h), w[j, 2])))
    rails = len(o)
    d = np.unique(
        P[
            (T == 24)
            & (P[..., 0].min(1) > -39.2)
            & (P[..., 0].max(1) < -28)
            & (P[..., 2].min(1) > -1)
            & (P[..., 2].max(1) < 4)
        ]
        .reshape(-1, 3)
        .round(4),
        axis=0,
    )
    line = lambda x: float(
        np.interp(x, (-19.609, -15.27, -13.0586, -11.2158, -9.0566), (0.3828, -1.7666, -1.9785, -2.1875, -1.4863))
    )
    for q in d:
        w = M.fwd(q)
        if -19.4 < w[0] < -9.1:
            o.append(put(q, (w[0], line(w[0]), w[2])))
    print(
        "the bridge: %d corners of its rails, %d of its deck put on Days's, most %.2f up"
        % (rails, len(o) - rails, max(abs(float(l.split()[3])) for _, l, _ in o))
    )
    other = np.unique(P[~np.isin(COMP, (8, 9))].reshape(-1, 3).round(4), axis=0)
    out = []
    for y, l, k in o:  # (a line each: only at its own height)
        n = other[(np.abs(other[:, [0, 2]] - A(k)[[0, 2]]) < 0.02).all(1) & (np.abs(other[:, 1] - y) < 0.012)]
        out.append("stretch_corners y %s %s %s" % (f3(y - 0.012), f3(y + 0.012), l))
    return ["# the bridge on Days's: its rails' corners and its deck's"] + out


def layout():
    pr, used = props()
    o = [
        "# KINGDOM HEARTS FINAL MIX's nm00_02 (the graveyard) laid out as Days's Halloween Town room 7 (docs/KH2_MAPS.md,",
        '# "Halloween Town rooms 1 and 7"), in that room\'s units: generated by tools/hd/kh1_rooms/nmx/r7.py.',
        "# The plan: KH1's river as it is, its yard drawn out east to Days's walls; then the ground put on Days's own exactly.",
    ]
    from polyhit import hits

    o += (
        bridge(MESH)
        + MESH.lines()
        + under_bed(MESH)
        + TILE
        + lay_ground(
            [t for t in EARTH_ if hits(t[:, [0, 2]], YARD) and t[:, 1].max() > -6.55],
            YARD,
            bare=[[(-9.7, -2.75), (-6.05, -2.75), (-6.05, 3.75), (-9.7, 3.75)]],
        )
    )
    last = ""
    for n, ids, fr, to, turn, s, c in pr:
        if n != last:
            o.append("# " + n)
            last = n
        o += move(ids, fr, to, turn, s, copy=c)
    o += ["# the loose things beyond, whole"]
    for n, ids, fr, to, turn, s, c in rest(used):
        o += move(ids, fr, to, turn, s)
    o += (
        ["# the river's ledges, on Days's"]
        + [ledge(n) for n in range(len(LEDGES))]
        + ["# the north gate's bars and their copies under the water: Days's way in"]
        + hide(NORTHBARS)
    )
    return o + kh1() + carried(MESH.fwd, S, ["mo_dr_4nm3", "mo_dr_4nm6", "mo_dr_3nm1"])


def write(d=MADE):
    b = os.path.join(d, "graphics/mi/wd")
    os.makedirs(b + "/wd_nm#20/mdl", exist_ok=True)
    open(b + "/nm00_02_room7.txt", "w").write("\n".join(layout()) + "\n")
    o = [
        "# Halloween Town's room 7 (mi/wd/wd_nm #20, nm_04; collision #19) drawn as KINGDOM HEARTS FINAL MIX's nm00_02 (kh1_third),",
        '# laid out as Days\'s (docs/KH2_MAPS.md, "Halloween Town rooms 1 and 7").',
        "map kh1map/nm00_02.bin",
        "kh1_area 4",
        "# KH1's groups less its southern yards (8: Days's rooms 2 and 3, as KH1's own area 2 leaves them out of sight) and with the hill's",
        "# curl rolled up (3) as Days's hill is, not let down (4)",
        "groups 4ef",
        "map_frame 1 1 1 0 0 0 0 0 0",
        "# in a cutscene drawn lower, as Days draws its yard under the floor it walks: nothing by the gate, 0.067 by the river",
        "shot_rise x -12 -300 -300 12 300 300 -0.067 0",
        "include mi/wd/nm00_02_room7.txt",
    ]
    open(b + "/wd_nm#20/mdl/nm_04.kh2map.txt", "w").write("\n".join(o) + "\n")


if __name__ == "__main__":
    write()
