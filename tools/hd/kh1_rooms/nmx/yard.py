"""yard.py: a walled yard made new on Days's lines in KH1's pictures (nm00_02): bricks, cap stones, thorn and iron fences, grass, all in
the light KH1's own yard has at the matching place; and KH1's things copied whole to Days's places (rooms 2 and 3)"""

import numpy as np
from kit import A, AREA, Floor, GRP, NRM, Tops, boxof, f3, face_way, foot, half, kway, wrap
from raw5 import COMP, K1
from things import P
from things import T as KTEX
from strip5 import Geo
from scipy.spatial import cKDTree
from mesh import inpoly, layers

P_, C_, T_ = P, K1["C"][..., :3], KTEX
THICK, WU, WV = 0.35, 4.25, 5.4


class Light:
    def __init__(s, m, w=(1, 1, 1), k=12, sig=0.35):
        r = np.random.default_rng(5)
        Q = []
        G = []
        for q, c, a in zip(P_[m], C_[m], AREA[m]):
            n = int(np.clip(a * 8, 6, 400))
            b = np.vstack([r.dirichlet((0.8, 0.8, 0.8), n), np.eye(3)])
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


class Yard:
    def __init__(s, runs, seed=3):
        """runs: [(room corners (x z brick-top fence-top) in order, inside on the left or right, KH1's line (x z) alongside)], end to end round the yard"""
        s.g = Geo()
        s.poly = [(q[0], q[1]) for r, _ in runs for q in r[:-1]]
        s.runs = runs
        s.kpoly = [tuple(q) for _, k in runs for q in k[:-1]]
        s.r = np.random.default_rng(seed)
        c = P_.mean(1)
        y8 = np.isin(GRP, (8, 10))
        near = lambda m: np.array(
            [
                min(
                    np.linalg.norm(
                        A(a)
                        - (q0 := c[i][[0, 2]])
                        + (A(b) - A(a))
                        * np.clip(((q0 - A(a)) @ (A(b) - A(a))) / max(((A(b) - A(a)) @ (A(b) - A(a))), 1e-9), 0, 1)
                    )
                    for a, b in zip(s.kpoly, s.kpoly[1:] + s.kpoly[:1])
                )
                < 0.75
                if m[i]
                else False
                for i in range(len(c))
            ]
        )
        W2 = (T_ == 2) & (np.abs(NRM[:, 1]) < 0.5) & y8
        W2 &= near(W2)
        CAP = (T_ == 22) & y8
        CAP &= near(CAP)
        ins = np.array([inpoly(s.kpoly, q[0], q[2]) if (W2 | CAP)[i] else False for i, q in enumerate(c)])
        s.LW = {
            1: Light(W2 & ins, (1, 0.7, 1)),
            -1: Light(W2 & ~ins, (1, 0.7, 1)) if (W2 & ~ins).sum() > 3 else Light(W2, (1, 0.7, 1)),
        }
        s.LC = {1: Light(CAP & ins), -1: Light(CAP & ~ins)}
        s.LF = Light((T_ == 43) & y8, (1, 1, 1), 8, 0.6)
        s.LI = Light((T_ == 41) & y8, (1, 1, 1), 8, 0.4)
        s.LG = Light((T_ == 1) & (np.abs(NRM[:, 1]) > 0.6) & (GRP == 8), (1, 0, 1), 16, 0.6)
        s.KT = Tops(P_[W2])
        len(s.poly)
        a = A(s.poly)
        s.turn = 1 if (np.roll(a, -1, 0)[:, 1] * a[:, 0] - np.roll(a, -1, 0)[:, 0] * a[:, 1]).sum() > 0 else -1
        s.back = None

    def line(s, run, step=1.05, wob=1.0):
        """a run's places at even steps: (way along, x z brick-top fence-top, inward normal, KH1's place), its corners sharp and mitred"""
        r, k = run
        r = A(r)
        k = A(k)
        l = np.r_[0, np.cumsum(np.hypot(*np.diff(r[:, :2], axis=0).T))]
        o = []
        for a, b in zip(l, l[1:]):
            n = max(1, round((b - a) / step))
            o += list(a + (b - a) * np.arange(n) / n)
        u = A(o + [l[-1]])
        L = np.stack([np.interp(u, l, r[:, j]) for j in range(4)], 1)
        d = np.diff(L[:, :2], axis=0)
        d /= np.linalg.norm(d, axis=1)[:, None]
        d0 = np.r_[d[:1], d]
        d1 = np.r_[d, d[-1:]]
        nn = lambda d: np.stack([-d[:, 1], d[:, 0]], 1) * s.turn
        m = nn(d0) + nn(d1)
        m /= np.linalg.norm(m, axis=1)[:, None]
        m /= np.maximum((m * nn(d0)).sum(1), 0.5)[:, None]
        lk = np.r_[0, np.cumsum(np.hypot(*np.diff(k, axis=0).T))]
        uk = u / l[-1] * lk[-1]
        K = np.stack([np.interp(uk, lk, k[:, j]) for j in (0, 1)], 1)
        return u, L, m, K

    def joined(s, runs):
        """runs end to end as one line: the normals mitred over the runs' own corners"""
        U = []
        L = []
        K = []
        at = 0
        for r in runs:
            u, l, _, k = s.line(r)
            i = 1 if U else 0
            U += list(u[i:] + at)
            L += list(l[i:])
            K += list(k[i:])
            at += u[-1]
        U, L, K = A(U), A(L), A(K)
        closed = np.hypot(*(L[0, :2] - L[-1, :2])) < 0.02
        d = np.diff(L[:, :2], axis=0)
        d /= np.linalg.norm(d, axis=1)[:, None]
        d0 = np.r_[d[-1:] if closed else d[:1], d]
        d1 = np.r_[d, d[:1] if closed else d[-1:]]
        nn = lambda d: np.stack([-d[:, 1], d[:, 0]], 1) * s.turn
        m = nn(d0) + nn(d1)
        m /= np.linalg.norm(m, axis=1)[:, None]
        m /= np.maximum((m * nn(d0)).sum(1), 0.5)[:, None]
        bend = (d0 * d1).sum(1) < 0.995
        w = s.r.normal(0, 1, (len(U), 2))
        e = np.where(bend, 0, 1.0)
        e[[0, -1]] = 0
        L[:, :2] += m * (w[:, :1] * 0.022 * e[:, None])
        L[:, 2] += w[:, 1] * 0.035 * e
        return U, L, m, K, closed

    def lit(s, way, K, under, h):
        """KH1's wall light at its place beside, as far down its own height"""
        o = []
        for k, u in zip(K, under):
            d, lo, hi = s.KT.at(k)
            o.append((k[0], hi - u / h * min(hi - 3.0, h) if hi > 3.4 else 4.9 - u, k[1]))
        return s.LW[way].at(o)

    def walls(s, runs, foot=-0.35, ends=True, caps=True, state="", thick=THICK):
        U, L, n, K, closed = s.joined(runs)
        O = L[:, :2] - n * thick
        I = L[:, :2]
        N = len(U)
        t = L[:, 2]
        g = s.g
        ks = (0, 0.2, 0.45, 0.75, 1)
        h = float((t - foot).mean())
        f3_ = lambda q, y: (q[0], y, q[1])
        col = {}
        for way, q, v0 in ((1, I, 0.12), (-1, O, 0.0)):
            col[way] = [s.lit(way, K, (t - foot) * k, h) for k in ks]
        for i in range(N - 1):
            u = U[[i, i + 1]] / WU
            m = (n[i] + n[i + 1]) / 2
            m = A((m[0], 0, m[1]))
            for way, q, v0 in ((1, I, 0.12), (-1, O, 0.0)):
                for a, (k0, k1) in enumerate(zip(ks, ks[1:])):
                    y = lambda j, k: t[j] + (foot - t[j]) * k
                    Q = [
                        f3_(q[i], y(i, k0)),
                        f3_(q[i + 1], y(i + 1, k0)),
                        f3_(q[i + 1], y(i + 1, k1)),
                        f3_(q[i], y(i, k1)),
                    ]
                    un = [(t[i] - foot) * k0, (t[i + 1] - foot) * k0, (t[i + 1] - foot) * k1, (t[i] - foot) * k1]
                    c = col[way]
                    g.face(
                        (2, state),
                        Q,
                        [(u[j], v0 + d / WV) for j, d in zip((0, 1, 1, 0), un)],
                        [c[a][i], c[a][i + 1], c[a + 1][i + 1], c[a + 1][i]],
                        m * way,
                    )
            c = col[1][0]
            g.face(
                (2, state),
                [f3_(I[i], t[i]), f3_(I[i + 1], t[i + 1]), f3_(O[i + 1], t[i + 1]), f3_(O[i], t[i])],
                [(u[0], 0.12), (u[1], 0.12), (u[1], 0.12 - thick / WV), (u[0], 0.12 - thick / WV)],
                [c[i], c[i + 1], c[i + 1], c[i]],
                (0, 1, 0),
            )
        if ends and not closed:
            for i, j in ((0, 1), (-1, -2)):
                d = A((L[i, 0] - L[j, 0], 0, L[i, 1] - L[j, 1]))
                for a, (k0, k1) in enumerate(zip(ks, ks[1:])):
                    y = lambda k: t[i] + (foot - t[i]) * k
                    g.face(
                        (2, state),
                        [f3_(I[i], y(k0)), f3_(O[i], y(k0)), f3_(O[i], y(k1)), f3_(I[i], y(k1))],
                        [
                            (0.3, 0.12 + (t[i] - y(k0)) / WV),
                            (0.3 + thick / WU, 0.12 + (t[i] - y(k0)) / WV),
                            (0.3 + thick / WU, 0.12 + (t[i] - y(k1)) / WV),
                            (0.3, 0.12 + (t[i] - y(k1)) / WV),
                        ],
                        [col[1][a][i], col[1][a][i], col[1][a + 1][i], col[1][a + 1][i]],
                        d,
                    )
        if caps:
            s.caps(U, L, n, K, closed, state)
        return U, L, n, K

    def caps(s, U, L, n, K, closed, state=""):
        """KH1's cap stones: roofs a rock wide in a row, their gables and slopes laid as KH1 lays them; a joint on every corner"""
        g = s.g
        r = np.random.default_rng(9)
        d = np.diff(L[:, :2], axis=0)
        d /= np.linalg.norm(d, axis=1)[:, None]
        c = [0] + [i for i in range(1, len(U) - 1) if d[i - 1] @ d[i] < 0.985] + [len(U) - 1]
        E = []
        for a, b in zip(c, c[1:]):
            N = max(1, round((U[b] - U[a]) / 1.13))
            e = U[a] + (U[b] - U[a]) * np.arange(N) / N
            e[1:] += r.uniform(-0.07, 0.07, N - 1)
            E += list(e)
        E = A(E + [U[-1]])
        at = lambda v: A([np.interp(v, U, L[:, j]) for j in range(3)])
        nat = lambda v: A([np.interp(v, U, n[:, j]) for j in range(2)])
        kat = lambda v: A([np.interp(v, U, K[:, j]) for j in range(2)])
        D0, D1 = 0.035, -THICK - 0.035
        f = lambda q, m, d, y: (q[0] + m[0] * d, y, q[1] + m[1] * d)
        for k in range(len(E) - 1):
            a, b = at(E[k]), at(E[k + 1])
            ms = r.uniform(0.44, 0.56)
            x = E[k] + (E[k + 1] - E[k]) * ms
            c = at(x)
            na, nb, nc = nat(E[k]), nat(E[k + 1]), nat(x)
            y = max(c[2], (a[2] + b[2]) / 2) + r.uniform(0.47, 0.58)
            u = (k % 4) * 0.25
            lo = 0.08
            hi = s.KT.at(kat(x))[2]
            hi = hi if hi > 3.4 else 5.0
            A0, B0, C0 = f(a, na, D0, a[2] - lo), f(b, nb, D0, b[2] - lo), f(c, nc, D0 - 0.02, y)
            A1, B1, C1 = f(a, na, D1, a[2] - lo), f(b, nb, D1, b[2] - lo), f(c, nc, D1 + 0.02, y)
            m = A((nc[0], 0, nc[1]))
            d_ = A((b[0] - a[0], 0, b[1] - a[1]))
            ka, kb, kc = kat(E[k]), kat(E[k + 1]), kat(x)
            kp = lambda q, y_: (q[0], hi + y_, q[1])
            g.face(
                (22, state),
                [A0, C0, B0],
                [(u, 0.5), (u + 0.125, 0), (u + 0.25, 0.5)],
                s.LC[1].at([kp(ka, 0.03), kp(kc, 0.5), kp(kb, 0.03)]),
                m,
            )
            g.face(
                (22, state),
                [A1, C1, B1],
                [(u, 0.5), (u + 0.125, 0), (u + 0.25, 0.5)],
                s.LC[-1].at([kp(ka, 0.03), kp(kc, 0.5), kp(kb, 0.03)]),
                -m,
            )
            for (p0, p1, uu, kq), w in (((A0, A1, u + 0.004, ka), -d_), ((B0, B1, u + 0.238, kb), d_)):
                g.face(
                    (22, state),
                    [p0, C0, C1, p1],
                    [(uu, 0.938), (u + 0.121, 0.938), (u + 0.121, 0.5), (uu, 0.5)],
                    s.LC[1].at([kp(kq, 0.03), kp(kc, 0.5), kp(kc, 0.5), kp(kq, 0.03)]),
                    w / np.linalg.norm(w) + A((0, 0.8, 0)),
                )

    def thorns(s, U, L, n, K, size=3.5, skip=()):
        """KH1's tall thorn fence behind the caps, a picture 3.5 long, as tall as Days's there"""
        d = np.diff(L[:, :2], axis=0)
        d /= np.linalg.norm(d, axis=1)[:, None]
        c = [0] + [i for i in range(1, len(U) - 1) if d[i - 1] @ d[i] < 0.985] + [len(U) - 1]
        at = lambda v, j: np.interp(v, U, L[:, j])
        nat = lambda v: A([np.interp(v, U, n[:, j]) for j in range(2)])
        kat = lambda v: A([np.interp(v, U, K[:, j]) for j in range(2)])
        for a, b in zip(c, c[1:]):
            N = max(1, round((U[b] - U[a]) / size))
            w = (U[b] - U[a]) / N
            for i in range(N):
                for h in range(2):
                    Q = []
                    C = []
                    for v in (U[a] + w * (i + h / 2), U[a] + w * (i + (h + 1) / 2)):
                        m = nat(v) * (-THICK / 2)
                        y0 = at(v, 2) - 0.02
                        k = kat(v)
                        Q += [(at(v, 0) + m[0], y0, at(v, 1) + m[1]), (at(v, 0) + m[0], at(v, 3), at(v, 1) + m[1])]
                        C += [(k[0], 5.4, k[1]), (k[0], 8.2, k[1])]
                    Q = [Q[0], Q[2], Q[3], Q[1]]
                    C = [C[0], C[2], C[3], C[1]]
                    uv = [(h / 2, 1), ((h + 1) / 2, 1), ((h + 1) / 2, 0.015), (h / 2, 0.015)]
                    col = s.LF.at(C)
                    nn = A((nat(U[a] + w * (i + 0.5))[0], 0, nat(U[a] + w * (i + 0.5))[1]))
                    s.g.face((43, ""), Q, uv, col, nn)
                    s.g.face((43, ""), Q, uv, col, -nn)

    def iron(s, pts, h=1.07, size=2.4, kp=(8, 4.3, 19.2)):
        """KH1's low iron fence along (x y z) places"""
        p = A(pts)
        l = np.r_[0, np.cumsum(np.hypot(*np.diff(p[:, [0, 2]], axis=0).T))]
        N = max(1, round(l[-1] / size * 2))
        u = np.linspace(0, l[-1], N + 1)
        X = np.stack([np.interp(u, l, p[:, j]) for j in range(3)], 1)
        d = p[-1] - p[0]
        nn = A((-d[2], 0, d[0]))
        nn /= np.linalg.norm(nn)
        col = s.LI.at([kp] * 4)
        for i in range(N):
            a, b = X[i], X[i + 1]
            Q = [a, b, b + [0, h, 0], a + [0, h, 0]]
            e = i % 2
            uv = [(e / 2, 1), ((e + 1) / 2, 1), ((e + 1) / 2, 0.612), (e / 2, 0.612)]
            s.g.face((41, ""), Q, uv, col, nn)
            s.g.face((41, ""), Q, uv, col, -nn)

    def ground(s, floor, back, step=1.35, keep=(), GU=6.6, off=(1.93, 0.69), grow=0.12):
        """KH1's grass over the yard, wall to wall under the walls, at the room's floor's height"""
        from scipy.spatial import Delaunay

        p = A(s.poly)
        p.mean(0)
        o = []
        for r, _ in s.runs:
            u, L, n, _k = s.line((r, _))
            o += [tuple(q) for q in (L[:, :2] - n * grow)[:-1]]
        o = A(o)
        x0, z0 = o.min(0)
        x1, z1 = o.max(0)
        G = [tuple(q) for q in keep]
        poly = [tuple(q) for q in o]
        dist = lambda q: np.min(np.linalg.norm(o - A(q), axis=1))
        G += [
            (x, z)
            for i, x in enumerate(np.arange(x0, x1, step))
            for z in np.arange(z0 + (i % 2) * step / 2, z1, step)
            if inpoly(poly, x, z) and dist((x, z)) > 0.7 and all(np.hypot(x - a, z - b) > 0.5 for a, b in keep)
        ]
        V = np.r_[o, A(G)]
        F = Delaunay(V).simplices
        F = [
            f
            for f in F
            if inpoly(poly, *V[f].mean(0))
            and abs((V[f[1]] - V[f[0]]) @ (A([[0, 1], [-1, 0]]) @ (V[f[2]] - V[f[0]]))) > 1e-3
        ]
        Y = [floor(*q) for q in V]
        b = back(V)
        C = s.LG.at(np.c_[b[:, 0], np.zeros(len(V)), b[:, 1]])
        for f in F:
            s.g.face(
                (1, ""),
                [(V[i][0], Y[i], V[i][1]) for i in f],
                [(V[i][0] / GU + off[0], V[i][1] / GU + off[1]) for i in f],
                C[list(f)],
                (0, 1, 0),
            )
        return V, F, Y


def width_of(Q, way):
    """how wide a thing is across the way it looks (degrees)"""
    a = np.radians(way + 90)
    u = Q.reshape(-1, 3)[:, [0, 2]] @ A((np.cos(a), np.sin(a)))
    return np.ptp(u)


def fit(ids, DQ, turn=None, s=None, limit=1.25, sink=0.05, y=None, flat=True):
    """KH1's pieces as `copy_pieces` onto a thing of Days's (its triangles): place, the way it looks, its height, its width within a quarter"""
    lo, hi = DQ.reshape(-1, 3).min(0), DQ.reshape(-1, 3).max(0)
    a, b = boxof(ids)
    kw = kway(ids)
    dw = face_way(DQ)
    t = half(dw - kw) if turn is None else turn
    sy = (hi[1] - lo[1]) / (b[1] - a[1]) if s is None else s
    q = P[np.isin(COMP, ids)]
    w = (
        np.clip(width_of(DQ, dw) / max(width_of(q, kw), 1e-3), sy / limit, sy * limit)
        if s is None and turn is None
        else sy
    )
    return dict(
        ids=list(ids),
        frm=foot(ids),
        to=((lo[0] + hi[0]) / 2, (lo[1] if y is None else y) - (sink if y is None else 0), (lo[2] + hi[2]) / 2),
        turn=t,
        s=(w, sy, w),
    )


class Land:
    """KH1's land outside the walls (group 10) carried round the yard: under the yard out of sight, by the walls at their foot"""

    def __init__(s, W, kpoly, poly, inner, outer, base, box, grid=3.2):
        q = P[(T_ == 1) & np.isin(GRP, (9, 10)) & (np.abs(NRM[:, 1]) > 0.2)].copy()
        n = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])
        q[n[:, 1] < 0] = q[n[:, 1] < 0][:, ::-1]
        F = Floor(q)
        s.W = W
        from scipy.spatial import Delaunay

        K = [(tuple(k), lv) for ring, lv in ((inner, "in"), (outer, "out")) for k in ring]
        have = [k for k, _ in K]
        x0, z0, x1, z1 = box
        for x in np.arange(x0, x1, grid):
            for z in np.arange(z0, z1, grid):
                if all(np.hypot(x - a[0], z - a[1]) > 1.2 for a in have):
                    K.append(((x, z), "in" if inpoly(kpoly, x, z) else "out"))
        m = ((x0 + x1) / 2, (z0 + z1) / 2)
        K += [
            ((m[0] + r * np.cos(t), m[1] + r * np.sin(t)), "out")
            for r in (45, 75, 110, 170)
            for t in np.linspace(0, 2 * np.pi, 21)[:-1]
        ]
        s.K = A([k for k, _ in K])
        s.T = W(s.K)
        s.F = Delaunay(s.K).simplices
        e = lambda V, f: (
            (V[f[:, 1], 0] - V[f[:, 0], 0]) * (V[f[:, 2], 1] - V[f[:, 0], 1])
            - (V[f[:, 1], 1] - V[f[:, 0], 1]) * (V[f[:, 2], 0] - V[f[:, 0], 0])
        )
        s.F = s.F[np.abs(e(s.K, s.F)) > 1e-3]
        print("land mesh", len(K), "folded", int((e(s.K, s.F) * e(s.T, s.F) <= 0).sum()))
        s.up = []
        rim = cKDTree(A(outer))
        for (k, lv), t in zip(K, s.T):
            l = layers(F, *k)
            y = l[-1] if l else 3.0
            d = rim.query(k)[0]
            if lv == "in":
                s.up.append(base(*t) - 1.4 - y)
                continue
            nat = y - 3.05
            f = np.clip((d - 1) / 14, 0, 1)
            f = f * f * (3 - 2 * f)
            near = base(*t) - 0.12
            s.up.append((near * (1 - f) + max(nat, near - 0.6) * f) - y)

    def lines(s):
        return wrap(
            "stretch_mesh",
            ["%s %s %s %s %s" % (f3(k[0]), f3(k[1]), f3(t[0]), f3(u), f3(t[1])) for k, t, u in zip(s.K, s.T, s.up)],
        ) + wrap("stretch_mesh_faces", ["%d %d %d" % tuple(f) for f in s.F])


def ring(line, d, step=2.0):
    """places beside a closed line, d outward (minus: inward)"""
    p = A(line)
    a = (np.roll(p, -1, 0)[:, 1] * p[:, 0] - np.roll(p, -1, 0)[:, 0] * p[:, 1]).sum()
    o = []
    for i in range(len(p)):
        q, r = p[i], p[(i + 1) % len(p)]
        e = r - q
        l = np.hypot(*e)
        e /= l
        n = A((e[1], -e[0])) * (1 if a > 0 else -1)
        N = max(1, round(l / step))
        o += [tuple(q + e * l * (j + 0.5) / N + n * d) for j in range(N)]
    return o
