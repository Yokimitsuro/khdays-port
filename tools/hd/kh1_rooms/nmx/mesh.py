"""mesh.py: the triangles `stretch_mesh` lays KH1's plan out by, its corners on the walls' lines and a grid between, each with how far
up by height: KH1's ground there onto the room's, what stands over it at KH1's own height"""

import numpy as np
from kit import A, Floor, GRP, NRM, along, f3, wrap
from things import P, T
from scipy.spatial import Delaunay
from steady import places_made


def kground(W, S, Y, grps):
    m = (T == 1) & (np.abs(NRM[:, 1]) > 0.35) & np.isin(GRP, grps)
    q = P[m].copy()
    n = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])
    f = n[:, 1] < 0
    q[f] = q[f][:, ::-1]
    return Floor(q[np.abs(n[:, 1]) > 1e-5])


def layers(F, x, z):
    g = A((x, z)) - F.a
    u = (g[:, 0] * F.f[:, 1] - g[:, 1] * F.f[:, 0]) / F.D
    v = (F.e[:, 0] * g[:, 1] - F.e[:, 1] * g[:, 0]) / F.D
    k = np.where((u > -1e-5) & (v > -1e-5) & (u + v < 1.00001))[0]
    y = sorted(float(F.T[i, 0, 1] * (1 - u[i] - v[i]) + F.T[i, 1, 1] * u[i] + F.T[i, 2, 1] * v[i]) for i in k)
    o = []
    for a in y:
        if not o or a - o[-1] > 0.05:
            o.append(a)
        else:
            o[-1] = a
    return o


def inpoly(p, x, z):
    c = False
    for (a, b), (d, e) in zip(p, p[1:] + p[:1]):
        if (b > z) != (e > z) and x < (d - a) * (z - b) / (e - b) + a:
            c = not c
    return c


class Mesh:
    def __init__(
        s,
        W,
        lines,
        box,
        grid,
        fine=(),
        S=1.0,
        Y=0.0,
        kg=None,
        dg=None,
        inside=None,
        far=(110, 170),
        edge=0.8,
        reach=1.7,
        top=1.6,
        even=None,
        high=None,
        hill=None,
        must=0,
    ):
        """lines: KH1's wall lines; box: the grid's (x0 z0 x1 z1), its step; fine: (x, z, radius, step); inside: a polygon (the room's plan) where the ground is the room's"""
        s.W, s.S, s.Y = W, S, Y
        p = [tuple(q) for k in lines for q in along(k, step=2.2)[1]]
        keep = []
        for q in p:
            if all(np.hypot(q[0] - a[0], q[1] - a[1]) > (0.12 if must and len(keep) < must else 0.35) for a in keep):
                keep.append(q)
        x0, z0, x1, z1 = box
        G = [
            (x, z, edge)
            for x in np.linspace(x0, x1, round((x1 - x0) / grid) + 1)
            for z in np.linspace(z0, z1, round((z1 - z0) / grid) + 1)
            if not any(np.hypot(x - a, z - b) < r for a, b, r, _ in fine)
        ]
        for a, b, r, st in fine:
            G += [
                (x, z, edge * 0.6)
                for x in np.arange(a - r, a + r + 0.01, st)
                for z in np.arange(b - r, b + r + 0.01, st)
                if np.hypot(x - a, z - b) <= r
            ]
        for x, z, e in G:
            if all(np.hypot(x - a[0], z - a[1]) > e for a in keep):
                keep.append((x, z))
        m = ((x0 + x1) / 2, (z0 + z1) / 2)
        for r in (55, *far):
            keep += [(m[0] + r * np.cos(t), m[1] + r * np.sin(t)) for t in np.linspace(0, 2 * np.pi, 17)[:-1]]
        len(p)
        drop = 0
        plan = W
        if (
            hill is not None
        ):  # a hill kept whole: one scale (M, t), only its foot (from `core` to `out` about c) laid on the ground
            M_, t_, hc, core, out, (sx, sz) = hill
            sm = lambda q: (lambda v: v * v * (3 - 2 * v))(np.clip(q, 0, 1))
            aff = lambda k: np.c_[A(k) @ M_[np.ix_([0, 2], [0, 2])].T + t_[[0, 2]]]

            def wt(k):
                k = A(k)
                r = np.hypot(k[:, 0] - hc[0], k[:, 1] - hc[1])
                st = sm((3.6 - abs(k[:, 1] - sz)) / 1.6) * sm((k[:, 0] - sx + 1.5) / 1.5) * (k[:, 0] < hc[0])
                return np.maximum(sm((out - r) / (out - core)), st)

            plan = lambda k: W(k) + wt(k)[:, None] * (aff(k) - W(k))
            az = np.linspace(0, 2 * np.pi, 33)[:-1]
            ring = lambda r: [(hc[0] + r * np.cos(u), hc[1] + r * np.sin(u)) for u in az]
            own = [(hc[0] + core * 0.55 * np.cos(u), hc[1] + core * 0.55 * np.sin(u)) for u in az[::4]] + [
                q for r in np.linspace(core, out, 5) for q in ring(r)
            ]
            row = [(x, sz + d) for x in np.arange(sx, hc[0] - out - 0.5, 1.1) for d in (-1.9, 0, 1.9)]
            keep = (
                [
                    k
                    for k in keep
                    if np.hypot(k[0] - hc[0], k[1] - hc[1]) > out + 0.7
                    and not (sx - 0.6 < k[0] < hc[0] and abs(k[1] - sz) < 2.5)
                ]
                + own
                + row
            )
            s.rim = plan(ring(out))
            s.isown = {tuple(np.round(q, 6)) for q in own + row}
        keep = places_made(keep)
        for _ in range(12):  # a place whose triangle the plan folds over goes
            s.K = A(keep)
            s.T = plan(s.K)
            s.F = Delaunay(s.K).simplices
            e_ = lambda V, f: (
                (V[f[:, 1], 0] - V[f[:, 0], 0]) * (V[f[:, 2], 1] - V[f[:, 0], 1])
                - (V[f[:, 1], 1] - V[f[:, 0], 1]) * (V[f[:, 2], 0] - V[f[:, 0], 0])
            )
            a0, a1 = e_(s.K, s.F), e_(s.T, s.F)
            bad = (np.abs(a0) > 1e-3) & (a0 * a1 <= 0)
            if not bad.any():
                break
            out = set()
            for f in s.F[bad]:
                if not out & set(f.tolist()):
                    c = max(
                        f.tolist(),
                        key=lambda i: (
                            -1e6 * any(np.hypot(*(s.K[i] - A(q))) < 1e-6 for q in p[:must])
                            + (s.F == i).any(1) @ bad * 100
                            - min(np.hypot(*(s.K[i] - s.K[j])) for j in f if j != i)
                        ),
                    )
                    out.add(c)
            drop += len(out)
            keep = [k for i, k in enumerate(keep) if i not in out]
        drop and print("places dropped for folds:", drop)
        e = lambda V, f: (
            (V[f[:, 1], 0] - V[f[:, 0], 0]) * (V[f[:, 2], 1] - V[f[:, 0], 1])
            - (V[f[:, 1], 1] - V[f[:, 0], 1]) * (V[f[:, 2], 0] - V[f[:, 0], 0])
        )
        s.F = s.F[np.abs(e(s.K, s.F)) > 1e-3]
        bad = e(s.K, s.F) * e(s.T, s.F) <= 0
        print(
            "mesh",
            len(s.K),
            "places",
            len(s.F),
            "triangles",
            int(bad.sum()),
            "folded",
            s.K[s.F[bad]].mean(1).round(1).tolist()[:9],
        )
        # the ground's step at each place: the room's over KH1's (S y + Y)
        H = []
        for k, t in zip(s.K, s.T):
            d = None
            if inside is None or inpoly(inside, *t):
                D = layers(dg, *t)
                Kl = layers(kg, *k)
                c = [(abs(a - (b * S + Y)), a - (b * S + Y), b) for a in D for b in Kl if abs(a - (b * S + Y)) < reach]
                if c:
                    lo = [q for q in c if q[2] < min(q_[2] for q_ in c) + 0.6]
                    a = min(lo)
                    hi = [q for q in c if q[2] > a[2] + 2.2]
                    d = (a[2], a[1], *((min(hi)[2], min(hi)[1]) if hi else ()))
            H.append(d)
        if (
            even is not None
        ):  # (x z r s: a hill keeps the map's own shape there: the steps about it evened out over s, its overhang's left out)
            I = [
                i
                for i, h in enumerate(H)
                if h is not None and np.hypot(*(s.K[i] - A(even[:2]))) < even[2] + 2 * even[3]
            ]
            X = s.K[I]
            V = A([H[i][1] for i in I])
            for _ in range(3):
                g = np.exp(-((X[:, None] - X[None]) ** 2).sum(-1) / (2 * even[3] ** 2))
                m = (g @ V) / g.sum(1)
                keep = np.abs(V - m) < np.maximum(0.45, 1.5 * np.median(np.abs(V - m)))
                w = g * keep[None]
                V = np.where(keep, V, (w @ V) / w.sum(1))
            m = ((g * keep[None]) @ V) / (g * keep[None]).sum(1)
            for i, v in zip(I, m):
                f = np.clip((even[2] + even[3] - np.hypot(*(s.K[i] - A(even[:2])))) / even[3], 0, 1)
                H[i] = (H[i][0], f * v + (1 - f) * H[i][1], *(() if f > 0.5 else H[i][2:]))
        ok = np.array([h is not None for h in H])
        tr = cKDTree_(s.K[ok])
        s.L = []
        for i, k in enumerate(s.K):
            h = H[i]
            if h is None:  # no ground of both: the nearest places' step, none past 14 away
                g, j = tr.query(k, k=3)
                w = 1 / np.maximum(g, 0.01)
                q = [H[np.where(ok)[0][n]] for n in j]
                f = np.clip((14 - g.min()) / 11, 0, 1)
                near = [b for b in layers(kg, *k)] or [3.05]
                h = (near[0], float((w * [a[1] for a in q]).sum() / w.sum() * f))
            f = lambda y: (S - 1) * y + Y
            kn = [(-20.0, f(-20.0) + h[1]), (h[0], f(h[0]) + h[1])]
            if len(h) > 2:
                kn += [
                    (max(h[0] + 0.4, h[2] - 1.5), f(max(h[0] + 0.4, h[2] - 1.5)) + (h[1] + h[3]) / 2),
                    (h[2], f(h[2]) + h[3]),
                    (h[2] + top, f(h[2] + top)),
                ]
            else:
                kn += [(h[0] + top, f(h[0] + top))]
            s.L.append(kn + [(40.0, f(40.0))])
        if (
            high is not None
        ):  # (the room's x -> how much further up what stands over a height goes: (x's, ups, z, half width, from, to))
            xs, us, z0_, hw, y0_, y1_ = high
            for i, t in enumerate(s.T):
                u = np.interp(t[0], xs, us) * np.clip((hw + 1 - abs(t[1] - z0_)), 0, 1)
                if u == 0:
                    continue
                l = s.L[i]
                q = lambda y: np.interp(y, [e[0] for e in l], [e[1] for e in l])
                ys = sorted({*(e[0] for e in l), *[k - q(k) for k in ()], *np.linspace(5, 14, 10)})
                s.L[i] = [
                    (y, q(y) + u * np.clip((y + q(y) - y0_) / (y1_ - y0_), 0, 1))
                    for y in ys
                    if y in {e[0] for e in l} or 5 <= y <= 14
                ]
        if hill is not None:
            sy, ty = M_[1, 1], t_[1]
            af = lambda y: (sy - 1) * y + ty

            def ex(k):  # the ground's step over the scaled hill's at a place
                y0 = max([y for y in layers(kg, *k) if y < 8] or [3.0])
                d = [y for y in layers(dg, *plan([k])[0])]
                return y0, (min(d, key=lambda y: abs(y - sy * y0 - ty)) - sy * y0 - ty) if d else 0.0

            R = A([ex(k)[1] for k in ring(out)])
            f = np.fft.rfft(R)
            f[4:] = 0
            E = np.fft.irfft(f, 32)
            per = lambda V, u: np.interp(u % (2 * np.pi), np.r_[az, 2 * np.pi], np.r_[V, V[0]])
            print("hill foot: steps %.2f to %.2f, off their even course by %.2f" % (R.min(), R.max(), abs(R - E).max()))
            for i, k in enumerate(s.K):
                if tuple(np.round(k, 6)) not in s.isown:
                    continue
                r = np.hypot(*(k - A(hc)))
                u = np.arctan2(k[1] - hc[1], k[0] - hc[0])
                y0, e = ex(k)
                if r <= out + 1e-6:
                    e = per(E, u) * sm((r - core) / (out - core)) + per(R - E, u) * sm((r - out + 1.2) / 1.2)
                y1 = max(y0 + 2.0, 7.2)
                s.L[i] = [(-20.0, af(-20.0) + e), (y0 + 0.9, af(y0 + 0.9) + e), (y1, af(y1)), (40.0, af(40.0))]
        s.step = [h for h in H]
        s.N = [None] * len(s.K)  # (N: how far aside by height, (height, x, z) a place: `stretch_mesh_lean`)

    def fwd(s, p):
        """KH1's places (x y z) -> the room's, as the port lays them"""
        p = A(p)
        q = p.reshape(-1, 3)
        o = np.full_like(q, np.nan)
        best = np.full(len(q), -9.0)
        for f in s.F:
            a, b, c = s.K[f]
            M = np.array([b - a, c - a]).T
            l = np.linalg.solve(M, (q[:, [0, 2]] - a).T).T
            w = np.c_[1 - l.sum(1), l]
            m = w.min(1) > np.maximum(best, -1e-6)
            if m.any():
                best[m] = w[m].min(1)
                t = w[m] @ s.T[f] + sum(
                    (
                        w[m][:, i, None]
                        * np.stack(
                            [
                                np.interp(q[m][:, 1], [e[0] for e in s.N[f[i]]], [e[k] for e in s.N[f[i]]])
                                for k in (1, 2)
                            ],
                            1,
                        )
                        for i in range(3)
                        if s.N[f[i]]
                    ),
                    np.zeros((m.sum(), 2)),
                )
                up = sum(
                    w[m][:, i] * np.interp(q[m][:, 1], [e[0] for e in s.L[f[i]]], [e[1] for e in s.L[f[i]]])
                    for i in range(3)
                )
                o[m] = np.stack([t[:, 0], q[m][:, 1] + up, t[:, 1]], 1)
        return o.reshape(p.shape)

    def cut(s, V, keep=lambda t: False):
        """KH1's triangles cut along the mesh's edges, as the port cuts them (those `keep` says left whole)"""
        o = []
        K = s.K[s.F]
        a_ = (K[:, 1, 0] - K[:, 0, 0]) * (K[:, 2, 1] - K[:, 0, 1]) - (K[:, 1, 1] - K[:, 0, 1]) * (
            K[:, 2, 0] - K[:, 0, 0]
        )
        K[a_ < 0] = K[a_ < 0][:, ::-1]
        lo, hi = K.min(1), K.max(1)
        for t in A(V):
            if keep(t):
                o.append(t)
                continue
            b, c = t[:, [0, 2]].min(0), t[:, [0, 2]].max(0)
            for q in K[(lo <= c + 1e-9).all(1) & (hi >= b - 1e-9).all(1)]:
                p = list(t)
                for i in range(3):
                    u, e = q[i], q[(i + 1) % 3] - q[i]
                    d = [e[0] * (v[2] - u[1]) - e[1] * (v[0] - u[0]) for v in p]
                    r = []
                    for j in range(len(p)):
                        k = (j + 1) % len(p)
                        if d[j] >= -1e-9:
                            r.append(p[j])
                        if (d[j] > 1e-9 and d[k] < -1e-9) or (d[j] < -1e-9 and d[k] > 1e-9):
                            r.append(p[j] + (p[k] - p[j]) * d[j] / (d[j] - d[k]))
                    p = r
                    if len(p) < 3:
                        break
                o += [
                    A([p[0], p[j], p[j + 1]])
                    for j in range(1, len(p) - 1)
                    if np.linalg.norm(np.cross(p[j] - p[0], p[j + 1] - p[0])) > 2e-3
                ]
        return A(o)

    def lines(s):
        up = lambda l, y=3.05: np.interp(y, [e[0] for e in l], [e[1] for e in l])
        o = wrap(
            "stretch_mesh",
            ["%s %s %s %s %s" % (f3(k[0]), f3(k[1]), f3(t[0]), f3(up(l)), f3(t[1])) for k, t, l in zip(s.K, s.T, s.L)],
        )
        o += wrap("stretch_mesh_faces", ["%d %d %d" % tuple(f) for f in s.F])
        return (
            o
            + [
                "stretch_mesh_levels %d %d %s" % (i, len(l), " ".join("%s %s" % (f3(a), f3(b)) for a, b in l))
                for i, l in enumerate(s.L)
            ]
            + [
                "stretch_mesh_lean %d %d %s" % (i, len(l), " ".join("%s %s %s" % tuple(map(f3, e)) for e in l))
                for i, l in enumerate(s.N)
                if l
            ]
        )


def lay_ground(DG, walk, reach=0.45, fade=0.6, flat=True, bare=()):
    """the room's ground as `lay_ground_face`s (a wind up)"""
    return [
        "lay_ground %s %s%s tex 1 walk %s"
        % (
            f3(reach),
            f3(fade),
            " flat" if flat else "",
            " ".join("%s %s" % (f3(a), f3(b)) for a, b in walk)
            + "".join(" bare " + " ".join("%s %s" % (f3(a), f3(b)) for a, b in q) for q in bare),
        )
    ] + ["lay_ground_face " + "  ".join("%s %s %s" % tuple(map(f3, q)) for q in t) for t in DG]


from scipy.spatial import cKDTree as cKDTree_
