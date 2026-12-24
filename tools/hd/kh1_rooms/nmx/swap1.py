"""swap1.py: room 1's side of the broken wall (mo/mo #73, nm_02_gate08) in three states, made anew where KH1's wall in the room is cut
open (`hole`): its line, stones and light carried on from the wall beside it (read off the room's dump without the hole), the breaks room
5's outlines (strip5.BIG; the small one by its own picture, holesize.py), as wide and tall as Days's picture has them there"""

import numpy as np
import os
from kit import A
from strip5 import Geo, BIG, SMALL
import polycut

Z0, Z1 = -12.857, -10.789
Y0, Y1 = -1.15, 1.66
HBOX = (20.0, Y0, Z0, 21.1, Y1, Z1)  # the piece of wall the object draws
KZ, KY, G0 = (Z1 - Z0) / 2.78, 0.815, -0.25
HOLES = {"hole00": None, "hole01": BIG, "hole02": SMALL}


class Side:
    """one face of KH1's wall over the break: its x, picture place and light at (z, y), read along x"""

    def __init__(s, D, way):
        m = D["tex"] == 2
        q = D["P"][m]
        c = q.mean(1)
        n = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])
        k = (
            (q[..., 2].max(1) > Z0 - 0.6)
            & (q[..., 2].min(1) < Z1 + 0.6)
            & (c[:, 0] > 19.9)
            & (c[:, 0] < 21.2)
            & (np.abs(n[:, 0]) > 1e-7)
        )
        s.P = q[k]
        s.U = D["U"][m][k]
        s.C = D["C"][m][k][..., :3]
        s.way = way
        z = np.linspace(Z0, Z1, 13)
        y = np.linspace(Y0, Y1, 10)
        s.z, s.y = z, y
        s.R = A(
            [[s.low(a, b) for a in z] for b in y]
        )  # (KH1's faces end at y -0.24, under the grass: the wall goes on down)
        # the picture's places as one run (whole pictures taken off), from the middle out
        for i in range(len(y)):
            for j in range(len(z)):
                r = s.R[i, j]
                o = s.R[i, j - 1] if j else (s.R[i - 1, j] if i else r)
                r[1:3] -= np.round(r[1:3] - o[1:3])

    def low(s, z, y):
        if y >= -0.2:
            return s.ray(z, y)
        a, b = s.ray(z, -0.2), s.ray(z, 0.1)
        a = a.copy()
        a[1:3] += (b[1:3] - np.round(b[1:3] - a[1:3]) - a[1:3]) * (y + 0.2) / 0.3
        return a

    def ray(s, z, y):
        p = A((z, y))
        a, b, c = [s.P[:, k][:, [2, 1]] for k in range(3)]
        e, f, g = b - a, c - a, p - a
        d = e[:, 0] * f[:, 1] - e[:, 1] * f[:, 0]
        with np.errstate(all="ignore"):
            u = (g[:, 0] * f[:, 1] - g[:, 1] * f[:, 0]) / d
            v = (e[:, 0] * g[:, 1] - e[:, 1] * g[:, 0]) / d
        for t in (1e-4, 0.01, 0.03, 0.08, 0.2, 0.5):
            k = np.where((u > -t) & (v > -t) & (u + v < 1 + t))[0]
            if len(k):
                break
        x = s.P[k, 0, 0] * (1 - u[k] - v[k]) + s.P[k, 1, 0] * u[k] + s.P[k, 2, 0] * v[k]
        i = x.argmax() if s.way > 0 else x.argmin()
        w = A((1 - u[k][i] - v[k][i], u[k][i], v[k][i]))
        return np.r_[x[i], w @ s.U[k[i]], w @ s.C[k[i]]]

    def at(s, z, y):
        i = np.clip(np.searchsorted(s.y, y) - 1, 0, len(s.y) - 2)
        j = np.clip(np.searchsorted(s.z, z) - 1, 0, len(s.z) - 2)
        a = (y - s.y[i]) / (s.y[i + 1] - s.y[i])
        b = (z - s.z[j]) / (s.z[j + 1] - s.z[j])
        return (s.R[i, j] * (1 - b) + s.R[i, j + 1] * b) * (1 - a) + (
            s.R[i + 1, j] * (1 - b) + s.R[i + 1, j + 1] * b
        ) * a


def outline(px):
    """a break's edge in the wall (z, y): the opening is room 5's, as wide as Days's picture has it here; the small break, which Days's picture
    here has twice as tall as room 5's, is that picture's own edge"""
    import holesize as hs

    f = [k for k, v in HOLES.items() if v is px][0]
    R = hs.rows(f)
    lo, hi = min(a for _, a, _ in R), max(b for _, _, b in R)
    if f == "hole01":
        o = A([(Z1 - (x - 200) / 200.0 * KZ, G0 + (2.34 - y / 200.0) * KY) for x, y in px])
        m = (o[:, 0].min() + o[:, 0].max()) / 2
        o[:, 0] = (o[:, 0] - m) * (hs.Z(lo) - hs.Z(hi)) / np.ptp(o[:, 0]) + (hs.Z(lo) + hs.Z(hi)) / 2
        return o
    d = {r: (a, b) for r, a, b in R}
    K = (60, 56, 52, 48, 44, 41)
    L = [(d[r][0], r) for r in K]
    T = [(d[r][1], r) for r in K]
    top = [(d[38][0], 38), (d[40][1] - 2, 39)]
    o = [(L[0][0], 63.9), (L[0][0] - 0.3, 76)][::-1] + L + top + T[::-1] + [(T[0][0], 63.9), (T[0][0] + 0.3, 76)]
    return A([(hs.Z(x), hs.Y(r)) for x, r in o])


def swap(dump="t1n.txt", floor=lambda x, z: -0.1):
    D = read_(dump)
    E, W = Side(D, 1), Side(D, -1)
    print(
        "thick %.2f..%.2f, picture %s a unit"
        % (
            (E.R[..., 0] - W.R[..., 0]).min(),
            (E.R[..., 0] - W.R[..., 0]).max(),
            [
                np.round((s.R[0, -1, 1:3] - s.R[0, 0, 1:3]) / (Z1 - Z0), 3).tolist()
                + np.round((s.R[-1, 0, 1:3] - s.R[0, 0, 1:3]) / (Y1 - Y0), 3).tolist()
                for s in (E, W)
            ],
        )
    )
    g = Geo()
    for state, px in HOLES.items():
        tex = (2, state)
        zs, ys = E.z, E.y
        outer = (
            [(z, ys[0]) for z in zs]
            + [(zs[-1], y) for y in ys[1:-1]]
            + [(z, ys[-1]) for z in zs[::-1]]
            + [(zs[0], y) for y in ys[-2:0:-1]]
        )
        if px is None:
            P2 = A([(z, y) for y in ys for z in zs])
            n = len(zs)
            T2 = [
                t
                for i in range(len(ys) - 1)
                for j in range(n - 1)
                for t in (
                    (i * n + j, i * n + j + 1, (i + 1) * n + j + 1),
                    (i * n + j, (i + 1) * n + j + 1, (i + 1) * n + j),
                )
            ]
        else:
            Hh = outline(px)
            P2, T2 = polycut.cut(outer, Hh)
        for s, way in ((E, 1), (W, -1)):
            V = [s.at(*p) for p in P2]
            for t in T2:
                g.face(
                    tex,
                    [(V[j][0], P2[j][1], P2[j][0]) for j in t],
                    [V[j][1:3] for j in t],
                    [V[j][3:] for j in t],
                    (way, 0, 0),
                )
        # a finger's width over the room's wall all round, the same faces: no hairline between two models
        for s, way in ((E, 1), (W, -1)):
            for ax in (0, 1):
                L = zs if ax == 0 else ys
                for e, o in (((ys if ax == 0 else zs)[0], -0.02), ((ys if ax == 0 else zs)[-1], 0.02)):
                    if ax == 0 and o < 0:
                        continue
                    for a, b in zip(L, L[1:]):
                        q = (
                            [(a, e), (b, e), (b, e + o), (a, e + o)]
                            if ax == 0
                            else [(e, a), (e, b), (e + o, b), (e + o, a)]
                        )
                        R = [s.low(*p) for p in q]
                        r0 = [s.at(np.clip(p[0], Z0, Z1), np.clip(p[1], Y0, Y1)) for p in q]
                        for r, k in zip(R, r0):
                            r[1:3] -= np.round(r[1:3] - k[1:3])
                        g.face(
                            tex,
                            [(r[0] + way * 0.001, p[1], p[0]) for r, p in zip(R, q)],
                            [r[1:3] for r in R],
                            [r[3:] for r in R],
                            (way, 0, 0),
                        )
        if px is None:
            continue
        turn = -1.0 if 0.5 * np.sum(Hh[:, 0] * np.roll(Hh[:, 1], -1) - np.roll(Hh[:, 0], -1) * Hh[:, 1]) > 0 else 1.0
        m = len(Hh)
        r = np.random.default_rng(12)
        D_ = [0, 0.3, 0.68, 1]
        e = Hh - np.roll(Hh, 1, 0)
        f = np.roll(Hh, -1, 0) - Hh
        nrm = lambda t: A((t[:, 1], -t[:, 0])).T / np.linalg.norm(t, axis=1)[:, None] * turn
        N = nrm(e) + nrm(f)
        N /= np.linalg.norm(N, axis=1)[:, None]
        R = [Hh] + [Hh + N * r.uniform(-0.004, 0.035, (m, 1)) for _ in range(2)] + [Hh]
        per = A([abs(E.R[0, -1, 1] - E.R[0, 0, 1]) / (Z1 - Z0), abs(E.R[-1, 0, 2] - E.R[0, 0, 2]) / (Y1 - Y0)])
        for j in range(m):
            q = (j + 1) % m
            for a in range(3):
                Q = [(R[a][j], D_[a]), (R[a][q], D_[a]), (R[a + 1][q], D_[a + 1]), (R[a + 1][j], D_[a + 1])]
                X = []
                UV = []
                C = []
                for (p, d), k in zip(Q, (j, q, q, j)):
                    v0, v1 = E.at(*np.clip(p, (Z0, Y0), (Z1, Y1))), W.at(*np.clip(p, (Z0, Y0), (Z1, Y1)))
                    X.append((v0[0] * (1 - d) + v1[0] * d, p[1], p[0]))
                    h = E.at(*np.clip(Hh[k], (Z0, Y0), (Z1, Y1)))
                    th = (v0[0] - v1[0]) * d
                    i_ = nrm(f)[j]
                    UV.append(h[1:3] + A((i_[0], i_[1])) * per * th)
                    C.append((v0[3:] * (1 - d) + v1[3:] * d) * (1 - 0.45 * 4 * d * (1 - d) * 0.6))
                mid = Hh[j] + N[j]
                g.face(tex, X, UV, C, (0, mid[1] - Hh[j][1], mid[0] - Hh[j][0]))
        for a, dx, (w, h, t), turn_ in {
            "hole02": [
                (0.36, 0.42, (0.2, 0.15, 0.17), 20),
                (0.52, 0.36, (0.12, 0.1, 0.11), 70),
                (1.62, 0.40, (0.18, 0.14, 0.15), -35),
                (1.5, 0.47, (0.1, 0.08, 0.09), 10),
                (0.42, -0.32, (0.17, 0.13, 0.16), 40),
            ],
            "hole01": [
                (0.16, 0.62, (0.22, 0.16, 0.18), 25),
                (1.93, 0.66, (0.2, 0.15, 0.17), -30),
                (0.1, -0.35, (0.15, 0.12, 0.14), 60),
                (1.98, -0.33, (0.17, 0.13, 0.14), 15),
            ],
        }[state]:
            z = Z1 - a
            v = E.at(z, Y0 + 0.9)
            v[3:] = (E if dx > 0 else W).at(z, 0.2)[3:]
            x = v[0] - 0.17 + dx
            y = floor(x, z) - 0.03
            rr = np.random.default_rng(int(a * 100))
            cs, sn = np.cos(np.radians(turn_)), np.sin(np.radians(turn_))
            B = {}
            for ix in (0, 1):
                for iy in (0, 1):
                    for iz in (0, 1):
                        p = A(((ix - 0.5) * w, iy * h, (iz - 0.5) * t)) * (0.86 if iy else 1) + rr.uniform(
                            -0.014, 0.014, 3
                        )
                        B[ix, iy, iz] = A(
                            (
                                x + p[0] * cs - p[2] * sn,
                                y + max(0, p[1]) if iy == 0 else y + h + rr.uniform(-0.015, 0.015),
                                z + p[0] * sn + p[2] * cs,
                            )
                        )
            c = sum(B.values()) / 8
            u0, v0 = 0.345 + rr.uniform(0, 0.03), 0.215
            for F in (
                ((0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)),
                ((0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1)),
                ((0, 0, 0), (0, 0, 1), (0, 1, 1), (0, 1, 0)),
                ((1, 0, 0), (1, 0, 1), (1, 1, 1), (1, 1, 0)),
                ((0, 1, 0), (1, 1, 0), (1, 1, 1), (0, 1, 1)),
            ):
                Q = [B[f_] for f_ in F]
                e1 = np.linalg.norm(Q[1] - Q[0])
                e2 = np.linalg.norm(Q[3] - Q[0])
                g.face(
                    tex,
                    Q,
                    [(u0, v0 + e2 * per[1]), (u0 + e1 * per[0], v0 + e2 * per[1]), (u0 + e1 * per[0], v0), (u0, v0)],
                    [np.clip(v[3:] * (1.5 if F[0][1] and F[1][1] else 1.05), 0, 1.9)] * 4,
                    sum(Q) / 4 - c,
                )
    return g


def read_(f):
    import raw5

    return raw5.read(f, True)


HEAD = [
    "# Halloween Town room 1's side of the broken wall (mo/mo #73, nm_02_gate08: missions 603 to 606 put it at the room's origin) as KH1's",
    "# wall: its texture pattern animation shows hole00 (whole), hole01 (the opening) or hole02 (the small break); each made here where the",
    "# room's settings cut KH1's wall open (`hole`), its line, stones and light carried on, the breaks room 5's (mo/mo #72) at this side's",
    '# size (docs/KH2_MAPS.md, "Halloween Town rooms 1 and 7"). Drawn so only while the room is drawn as that map.',
    "map kh1map/nm00_02.bin",
    "prop_faces",
]


def write(d, dump, floor):
    b = os.path.join(d, "graphics/mo/mo#73/mdl")
    os.makedirs(b, exist_ok=True)
    g = swap(dump, floor)
    open(b + "/nm_02_gate08.kh2map.txt", "w").write("\n".join(HEAD + g.lines()) + "\n")
    return g
