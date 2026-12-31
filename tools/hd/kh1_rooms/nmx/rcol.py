"""rcol.py <1|2|3|7> ...: a yard's collision settings: Days's floors, exits and slopes; the drawn walls (wline.py); each thing its own hulls in
layers; where bodies go (no gap narrower than one, nobody behind an exit). Solids in rcol_<room>.pkl for the checks"""

import sys
import numpy as np
import os
import pickle
from kit import A, Floor, boxof, turned
from things import BX, P, T
from raw5 import COMP
from lib import MADE, load
from wline import line, simple
from rooms import ROOMS, tops
from scipy.spatial import ConvexHull
from scipy import ndimage as nd
from PIL import Image, ImageDraw

f2 = lambda v: "%.2f" % (v + 0.0)
PLAN = lambda p: A(p)[:, [0, 2]]


def hull(p):
    p = np.unique(A(p).round(3), axis=0)
    if len(p) < 3 or np.linalg.matrix_rank(p - p[0], tol=0.02) < 2:
        c, h = (p.min(0) + p.max(0)) / 2, np.maximum((p.max(0) - p.min(0)) / 2, 0.04)
        return A([c + h * (-1, -1), c + h * (1, -1), c + h * (1, 1), c + h * (-1, 1)])
    h = p[ConvexHull(p).vertices]
    k = [h[0]]
    for a in h[1:]:
        if np.linalg.norm(a - k[-1]) > 0.07:
            k.append(a)
    k = k[:-1] if len(k) > 3 and np.linalg.norm(k[-1] - k[0]) < 0.07 else k
    return A(k)


area = lambda h: 0.5 * abs(np.sum(h[:, 0] * np.roll(h[:, 1], -1) - np.roll(h[:, 0], -1) * h[:, 1]))


def cut(T3, y0, y1):
    """the places of these triangles between two heights, their edges cut there"""
    o = []
    for t in T3:
        if t[:, 1].max() < y0 or t[:, 1].min() > y1:
            continue
        o += [p for p in t if y0 <= p[1] <= y1]
        for a, b in ((0, 1), (1, 2), (2, 0)):
            p, q = t[a], t[b]
            for y in (y0, y1):
                if (p[1] - y) * (q[1] - y) < 0:
                    o.append(p + (q - p) * (y - p[1]) / (q[1] - p[1]))
    return A(o) if o else np.zeros((0, 3))


def clip(T3, ax, lo, hi):
    """these triangles cut to between two places along an axis"""
    o = []
    for t in T3:
        p = [tuple(v) for v in t]
        for w, sg in ((lo, 1), (hi, -1)):
            q = []
            for a, b in zip(p, p[1:] + p[:1]):
                x, y = (a[ax] - w) * sg, (b[ax] - w) * sg
                if x >= 0:
                    q.append(a)
                if x * y < 0:
                    r = x / (x - y)
                    q.append(tuple(np.add(a, np.multiply(np.subtract(b, a), r))))
            p = q
            if len(p) < 3:
                break
        o += [(p[0], p[k], p[k + 1]) for k in range(1, len(p) - 1)]
    return A(o).reshape(-1, 3, 3)


def layers_(T3, floor, foot, dy=0.8, more=1.25):
    """[(y0,y1,hull)] of a thing: a new layer where its outline grows or shrinks"""
    top = T3[..., 1].max()
    bot = T3[..., 1].min()
    y = max(bot, floor)
    n = max(1, int(np.ceil((top - y) / dy)))
    Y = np.linspace(y, top, n + 1)
    L = []
    for a, b in zip(Y, Y[1:]):
        q = cut(T3, a, b)
        if len(q) < 3:
            continue
        h = hull(PLAN(q))
        s = area(h)
        if L:
            u = hull(np.r_[L[-1][2], h])
            if area(u) <= more * min(area(L[-1][2]), s) + 0.02:
                L[-1] = [L[-1][0], b, u]
                continue
        L.append([a, b, h])
    if L and bot < floor + 0.35:
        L[0][0] = foot
    return L


class Room:
    def __init__(s, r, foot, seenfoot=None):
        s.R = ROOMS[r]
        s.r = r
        s.foot = foot
        s.D = load(s.R["dump"])
        s.floor = s.R["floor"]
        s.lines = []
        s.solid = []
        s.hulls = []
        s.P0, s.V, L = line(s.D, s.R["loop"], s.floor, tex=(2, 22, 15, 10, 0))
        L = [
            l
            if l is not None and not ("river" in s.R and -15.2 < p[0] < -11.7)
            else (s.R["miss"](*p) if "miss" in s.R else None)
            for p, l in zip(s.P0, L)
        ]
        s.wall = s.close(L)

    def close(s, L):
        """the wall's line, corner to corner: runs straightened, a corner carried on to where its two walls meet"""
        _P0, V = s.P0, s.V
        runs = []
        cur = []
        for i, l in enumerate(L):
            if i and np.linalg.norm(V[i] - V[i - 1]) > 1e-6:
                runs.append(cur)
                cur = []
            if l is not None:
                cur.append(l)
        runs.append(cur)
        runs = [simple(q, 0.04) if len(q) > 2 else A(q) for q in runs if len(q)]
        o = []
        for a, b in zip(runs, runs[1:] + runs[:1]):
            o += [tuple(p) for p in a]
            if len(a) > 1 and len(b) > 1:
                d, e = a[-1] - a[-2], b[1] - b[0]
                m = d[0] * e[1] - d[1] * e[0]
                if abs(m) > 0.15 * np.hypot(*d) * np.hypot(*e):
                    g = b[0] - a[-1]
                    t = (g[0] * e[1] - g[1] * e[0]) / m
                    x = a[-1] + d * t
                    if t > 0 and np.hypot(*(x - a[-1])) < 2.6 and np.hypot(*(x - b[0])) < 2.6:
                        o.append(tuple(x))
        o = A(o)
        k = [0] + [i for i in range(1, len(o)) if np.hypot(*(o[i] - o[i - 1])) > 0.05]
        return o[k]

    def top(s, a, b):
        m = np.isin(s.D["tex"], (2, 22, 15, 10))
        q = s.D["P"][m]
        if not hasattr(s, "_q"):
            s._q = q[np.ptp(q[..., 0], 1) + np.ptp(q[..., 2], 1) < 9]
        q = s._q
        o = []
        for t in np.linspace(0.1, 0.9, 5):
            p = a + (b - a) * t
            k = (
                (q[..., 0].min(1) < p[0] + 0.25)
                & (q[..., 0].max(1) > p[0] - 0.25)
                & (q[..., 2].min(1) < p[1] + 0.25)
                & (q[..., 2].max(1) > p[1] - 0.25)
            )
            k.any() and o.append(q[k][..., 1].max())
        return np.median(o) if o else None

    def fence(s, y0, y1, p, how):
        s.lines.append("fence %s %s %s %s" % (f2(y0), f2(y1), " ".join("%.2f %.2f" % tuple(q) for q in p), how))

    def walls(s, lo=1.6, skip=lambda a, b: False, up=50):
        w = np.r_[s.wall, s.wall[:1]]
        tops = [s.top(a, b) for a, b in zip(w, w[1:])]
        known = [t for t in tops if t is not None]
        mid = float(np.median(known))
        s.lines.append(
            "# the drawn walls: all three stopped up to the wall's top, the camera on up (Days's walls there are as high)"
        )
        run = [w[0]]
        ht = None

        def flush():
            if len(run) > 1:
                s.fence(s.foot, ht, run, "seen")
                s.fence(ht, up, run, "camera")

        for a, b, t in zip(w, w[1:], tops):
            t = round((mid if t is None else t) * 4) / 4
            if skip(a, b):
                flush()
                run = [b]
                ht = None
                continue
            if ht is not None and (abs(t - ht) > 0.3 or len(run) > 8):
                flush()
                run = [a]
                ht = None
            ht = t if ht is None else max(ht, t)
            run.append(b)
        flush()

    def crate(s, y0, y1, h):
        s.lines.append("crate %s %s %s" % (f2(y0), f2(y1), " ".join("%.2f %.2f" % tuple(q) for q in h)))

    def thing(s, T3, name="", body=True, **k):
        c = (T3.reshape(-1, 3).min(0) + T3.reshape(-1, 3).max(0)) / 2
        g = s.floor(c[0], c[2])
        L = layers_(T3, g, min(s.foot, g - 0.4) if s.foot > -3 else g - 0.4, **k)
        if name and s.lines[-1] != "# " + name and name != getattr(s, "_n", ""):
            s.lines.append("# " + name)
            s._n = name
        for a, b, h in L:
            s.crate(a, b, h)
        low = [h for a, b, h in L if a < g + 1.5]
        if body and low:
            s.solid.append(hull(np.concatenate(low)))
        s.hulls.append((name, L))
        return L

    def trunk(s, T3, least=0.18, most=0.6):
        q = T3.reshape(-1, 3)
        g = q[:, 1].min()
        p = PLAN(cut(T3, g + 0.1, g + 1.3))
        c = (p.min(0) + p.max(0)) / 2 if len(p) else PLAN(q).mean(0)
        r = np.clip(np.hypot(*(p - c).T).max() if len(p) else least, least, most)
        s.round_(c, r)

    def round_(s, c, r):
        s.solid.append(A([(c[0] + r * np.cos(t), c[1] + r * np.sin(t)) for t in np.linspace(0, 2 * np.pi, 9)[:-1]]))

    def props(s, pr, skiptex=(1,), fences=False):
        """pr: (name,KH1 pieces,from,to,turn,scale,...): each thing's parts that stand over one another taken as one"""
        inside = s.inside()
        for q in pr:
            name, ids, fr, to, turn, sc = q[:6]
            sc = A(sc)
            G = lambda i: turned((P[COMP == i] - A(fr)) * sc, turn) + A(to)
            M = {i: G(i) for i in ids}
            c = np.concatenate(list(M.values())).reshape(-1, 3)
            m = (c.min(0) + c.max(0)) / 2
            if not inside(m[0], m[2], 0.6):
                continue
            if name.startswith("the bent low wall"):
                iron = [i for i in ids if BX[i][2] == {41}]
                s.lines.append("# %s, as it is drawn" % name)
                s.drawn(np.concatenate([M[i] for i in ids if i not in iron]))
                iron and s.bars(np.concatenate([M[i] for i in iron]), 4)
                continue
            tree = [i for i in ids if BX[i][2] == {14}]
            bush = [i for i in ids if BX[i][2] == {45}]
            rest = [i for i in ids if i not in tree and i not in bush]
            for i in tree:
                if np.ptp(M[i][..., 1]) > 1.5 and M[i][..., 1].min() < s.floor(m[0], m[2]) + 0.6:
                    s.trunk(M[i])
            for i in bush:
                b = M[i].reshape(-1, 3)
                s.round_(PLAN(b).mean(0), min(0.42, 0.4 * min(np.ptp(b[:, 0]), np.ptp(b[:, 2]))))
            B = {i: (M[i].reshape(-1, 3).min(0), M[i].reshape(-1, 3).max(0)) for i in rest}
            g = []
            for i in rest:
                if max(B[i][1] - B[i][0]) < 0.22:
                    continue
                lo, hi = B[i][0][[0, 2]], B[i][1][[0, 2]]
                near = []
                for k in g:
                    a, b = k[0], k[1]
                    w = np.maximum(0, np.minimum(b, hi) - np.maximum(a, lo)).prod()
                    least = min((b - a).prod(), (hi - lo).prod())
                    if w > 0.35 * max(least, 1e-4):
                        near.append(k)
                n = [lo, hi, [i]]
                for k in near:
                    n = [np.minimum(n[0], k[0]), np.maximum(n[1], k[1]), n[2] + k[2]]
                    g = [x for x in g if x is not k]
                g.append(n)
            for _, _, ii in g:
                T3 = np.concatenate([M[i] for i in ii])
                for a, b in ((-99, -8.1), (-8.1, -7.1), (-7.1, 99)) if "low wall on the hill" in name else ((-99, 99),):
                    s.thing(clip(T3, 2, a, b) if a > -99 or b < 99 else T3, name)

    def drawn(s, T3, px=50):
        """a bent wall (no box fits one): its tops as drawn (`bank`), and straight sides along the tops' own outline"""
        n = np.cross(T3[:, 1] - T3[:, 0], T3[:, 2] - T3[:, 0])
        a = np.linalg.norm(n, axis=1)
        T3 = T3[a > 4e-3]
        n = (n[a > 4e-3].T / a[a > 4e-3]).T
        hi = T3[:, :, 1].mean(1)
        T3.mean(1)
        one = {}
        for t in T3[(abs(n[:, 1]) > 0.7) & (hi > T3[:, :, 1].max() - 0.5)]:
            one.setdefault(frozenset(tuple(np.round(v, 2)) for v in t), t)
        up = list(one.values())
        q = A(up).reshape(-1, 3)
        x0, z0 = PLAN(q).min(0) - 0.2
        W, H = ((PLAN(q).max(0) + 0.2 - A((x0, z0))) * px).astype(int)
        im = Image.new("L", (int(W), int(H)))
        d = ImageDraw.Draw(im)
        for t in up:
            d.polygon([tuple(v) for v in (t[:, [0, 2]] - A((x0, z0))) * px], fill=1)
        G = np.pad(np.asarray(im) > 0, 1)
        E = {}
        F = []
        for (dy, dx), (p0, p1) in {
            (0, 1): ((0, 1), (1, 1)),
            (1, 0): ((1, 1), (1, 0)),
            (0, -1): ((1, 0), (0, 0)),
            (-1, 0): ((0, 0), (0, 1)),
        }.items():
            for y, x in np.argwhere(G[1:-1, 1:-1] & ~np.roll(G, (-dy, -dx), (0, 1))[1:-1, 1:-1]):
                E.setdefault((x + p0[1], y + p0[0]), []).append((x + p1[1], y + p1[0]))
        while E:
            k = s0 = next(iter(E))
            o = [s0]
            while k in E:
                m = E[k].pop()
                if not E[k]:
                    del E[k]
                o.append(m)
                k = m
            if len(o) < 40:
                continue
            o = A(o) / px + A((x0, z0))
            far = int(np.hypot(*(o - o[0]).T).argmax())
            o = np.r_[simple(o[: far + 1], 0.04)[:-1], simple(o[far:], 0.04)]

            def top(e):  # the height of the tops at their own edge: on the nearest one's plane
                b = None
                for t in up:
                    p = t[:, [0, 2]]
                    dd = min(
                        np.hypot(
                            *(e - (a + (b_ - a) * np.clip(((e - a) @ (b_ - a)) / max((b_ - a) @ (b_ - a), 1e-9), 0, 1)))
                        )
                        for a, b_ in ((p[0], p[1]), (p[1], p[2]), (p[2], p[0]))
                    )
                    n = np.cross(t[1] - t[0], t[2] - t[0])
                    y = t[0, 1] - (n[0] * (e[0] - t[0, 0]) + n[2] * (e[1] - t[0, 2])) / n[1]
                    if b is None or dd < b[0] - 1e-3:
                        b = (dd, y)
                return b[1]

            o[:-1].mean(0)
            sg = np.sign(sum(p[0] * q_[1] - q_[0] * p[1] for p, q_ in zip(o, o[1:])))
            for u, v in zip(o, o[1:]):
                a, b = A((u[0], s.foot, u[1])), A((v[0], s.foot, v[1]))
                a1, b1 = A((u[0], top(u), u[1])), A((v[0], top(v), v[1]))
                d_ = (v - u) / max(np.hypot(*(v - u)), 1e-9)
                out = A((d_[1], -d_[0])) * sg
                # (an edge under the middle of a body holds it up between itself and the ground: as high there as Days's own, 3.45)
                m_ = (u + v) / 2 + out * 0.35
                gy = s.lay.at(*m_) if hasattr(s, "lay") else None
                if gy is not None and max(a1[1], b1[1]) - gy < 0.7:
                    a1[1] = max(a1[1], 3.45)
                    b1[1] = max(b1[1], 3.45)
                for t in ([a, b, b1], [a, b1, a1]):
                    F.append([t[0], t[2], t[1]] if np.cross(t[1] - t[0], t[2] - t[0])[[0, 2]] @ out < 0 else t)
            s.solid.append(o[:-1])
        for t in up:
            F.append([t[0], t[2], t[1]] if np.cross(t[1] - t[0], t[2] - t[0])[1] < 0 else list(t))
        for i in range(0, len(F), 4):
            s.lines.append("bank " + "  ".join("%.3f %.3f %.3f" % tuple(q) for t in F[i : i + 4] for q in t))
        print("  %d tops as drawn" % len(F))

    def bars(s, T3, bins):
        """a thin iron fence along its own bend: seen, not walked through"""
        p = T3.reshape(-1, 3)
        p = p[np.argsort(p[:, 2])]
        e = np.linspace(p[0, 2], p[-1, 2], bins + 1)
        L = []
        for z in e:
            q = p[abs(p[:, 2] - z) <= max((e[1] - e[0]) * 0.3, 0.12)]
            L.append((float(q[:, 0].mean()), float(z)))
        for i in range(bins):
            q = p[(p[:, 2] >= e[i] - 0.05) & (p[:, 2] <= e[i + 1] + 0.05)]
            s.fence(q[:, 1].min(), q[:, 1].max(), L[i : i + 2], "seen")

    def days(s, n, box, y0, y1, exc=(), wide=0.9, one=False):
        """Days's own upright faces wholly in the box (x0 z0 x1 z1) and heights, unnamed or only `nohit`, as fences: a slanting edge in strips"""
        k = 0
        seen = set()
        for l in open("dcn%d.txt" % n):
            v, *nm = l.split("#")
            v = v.split()
            if v[0] != "wall" or any(x.strip() != "nohit" for x in nm):
                continue
            t = A(v[2:]).reshape(-1, 3)
            a, b = t.min(0), t.max(0)
            w = lambda e: e[0] <= a[0] and b[0] <= e[2] and e[1] <= a[2] and b[2] <= e[3]
            if not w(box) or a[1] < y0 or b[1] > y1 or any(w(e) and (e not in ARCH or b[0] - a[0] > 0.5) for e in exc):
                continue
            if one:  # as Days's are, stopping from their front alone: some stand over a slope one comes down through their back
                key = tuple(np.round(np.sort(t, axis=0), 2).ravel())
                if key not in seen:
                    seen.add(key)
                    s.lines.append(
                        "bank front "
                        + "  ".join("%.3f %.3f %.3f" % tuple(p) for m in range(1, len(t) - 1) for p in t[[0, m, m + 1]])
                    )
                    k += 1
                continue
            u = PLAN(t)
            i, j = max(((i, j) for i in range(len(u)) for j in range(i)), key=lambda q: np.hypot(*(u[q[0]] - u[q[1]])))
            p, q = u[j], u[i]
            L = np.hypot(*(q - p))
            c = (u - p) @ (q - p) / L**2

            def span(r):
                h = []
                for m in range(len(t)):
                    f, g = c[m], c[(m + 1) % len(t)]
                    if min(f, g) - 1e-6 <= r <= max(f, g) + 1e-6:
                        h += (
                            [t[m, 1], t[(m + 1) % len(t), 1]]
                            if abs(f - g) < 1e-6
                            else [t[m, 1] + (t[(m + 1) % len(t), 1] - t[m, 1]) * (r - f) / (g - f)]
                        )
                return min(h), max(h)

            e = [span(r) for r in (0.001, 0.999)]
            m = 1 if max(abs(e[0][0] - e[1][0]), abs(e[0][1] - e[1][1])) < 0.06 else max(1, int(np.ceil(L / wide)))
            for z in range(m):
                g, f = span((z + 0.02) / m), span((z + 0.98) / m)
                lo, hi = min(g[0], f[0]), (g[1] + f[1]) / 2
                if hi - lo < 0.05:
                    continue
                P_, Q_ = p + (q - p) * z / m, p + (q - p) * (z + 1) / m
                key = tuple(np.round([lo, hi, *min(tuple(P_), tuple(Q_)), *max(tuple(P_), tuple(Q_))], 2))
                if key in seen:
                    continue
                seen.add(key)
                s.fence(lo, hi, (P_, Q_), "seen")
                k += 1
        print("  %d of Days's own upright faces" % k)

    def hill(s, n, W):
        """in the plan polygon W the ground is walked on as it is drawn (`bank`), Days's facets that reach into it cut off at its edge"""
        from mesh import inpoly, layers

        C = A(W)
        m = C.mean(0)
        D = load(ROOMS["1"]["dump"])
        P = D["P"].reshape(-1, 3, 3)
        T = np.asarray(D["tex"])
        c = P.mean(1)
        # KH1's own triangles there (the drawn ones are cut to slivers), by the room's plan, each corner at the height drawn there
        import r1
        from kit import GRP
        from things import P as KP
        from things import T as KT

        k = np.isin(P[:, :, 1].min(1) < 99, [True]) & np.isin(T, [1]) & (np.hypot(c[:, 0] - m[0], c[:, 2] - m[1]) < 12)
        DR = Floor(P[k])
        V = KP[(KT == 1) & np.isin(GRP, [g for g in range(16) if 0x4EF >> g & 1])]
        kc = V.mean(1)
        V = V[(np.hypot(kc[:, 0] - 1.5, kc[:, 2] - 3.7) < 12)]
        V = r1.MESH.cut(V, lambda t: np.hypot(t[:, 0] - 1.96, t[:, 2] - 3.75).max() < 3.9 or t[:, 1].min() > 7.2)
        V = r1.MESH.fwd(V)
        V = V[~np.isnan(V).any((1, 2))]
        V = V[V[:, :, 1].max(1) > 0.2]
        # its curl rolled up is a group KH1's own dump leaves out (3): from the room drawn before its ground is laid, its slivers' corners drawn together
        R = load("b1.txt")
        R = R["P"][np.asarray(R["grp"]) == 3]
        seed = [A(v) for t in V for v in t if v[0] < -0.5 and v[1] > 4]

        def one_(v):
            for q in seed:
                if abs(q - v).max() < 0.13:
                    return q
            seed.append(A(v))
            return seed[-1]

        R = [[one_(v) for v in t] for t in R]
        R = [A(t) for t in R if np.linalg.norm(np.cross(t[1] - t[0], t[2] - t[0])) > 4e-3]
        near = {}

        def set_(q):
            t = tuple(np.round(q, 3))
            if t not in near:
                h = [y for y in layers(DR, q[0], q[2]) if abs(y - q[1]) < 0.6]
                near[t] = A([q[0], min(h, key=lambda y: abs(y - q[1])) if h else q[1], q[2]])
            return near[t]

        F = []
        for t in V:
            hi = t[:, 1].min() > 5.5 or not all(inpoly(W, v[0], v[2]) for v in t) and t[:, 1].min() > 4.8
            if not hi and not any(inpoly(W, v[0], v[2]) for v in t):
                continue
            p = [A(v) for v in t]
            if not hi:
                for i in range(len(C)):
                    if len(p) < 3:
                        break
                    p = s.cut(C, p, C[i], C[(i + 1) % len(C)], False)
            if len(p) < 3:
                continue
            p = [set_(v) for v in p] if t[:, 1].min() < 6.5 or t[:, 0].max() > -1.5 else p
            F += [
                [p[0], p[j], p[j + 1]]
                for j in range(1, len(p) - 1)
                if np.linalg.norm(np.cross(p[j] - p[0], p[j + 1] - p[0])) > 4e-3
            ]
        F += [list(t) for t in R]
        print("  its curl: %d faces" % len(R))
        F = oriented(F)
        G = []
        hit = []
        gone = set()
        for l in open("dcn%d.txt" % n):
            v, *nm = l.split("#")
            v = v.split()
            if v[0] == "ground":
                G.append(A(v[2:]).reshape(-1, 3))

        def outside(g):
            p = [A(q) for q in g]
            o = []
            for i in range(len(C)):
                if len(p) < 3:
                    break
                q = s.cut(C, p, C[i], C[(i + 1) % len(C)], True)
                len(q) > 2 and o.append(q)
                p = s.cut(C, p, C[i], C[(i + 1) % len(C)], False)
            return o, p

        wall = lambda g: (
            g[:, 0].max() < -3 and np.ptp(g[:, 1]) < 0.5 and 3.3 < g[:, 1].min() < 5
        )  # the bent low wall's tops
        for i, g in enumerate(G):
            if wall(g):
                hit.append(i)
                gone.add(i)
                continue
            if g[:, 1].min() > 6.8 and np.hypot(*(g[:, [0, 2]].mean(0) - m)) < 9:
                hit.append(i)
                continue  # the curl
            o, p = outside(g)
            ar = (
                0
                if len(p) < 3
                else abs(
                    sum(p[i][0] * p[(i + 1) % len(p)][2] - p[(i + 1) % len(p)][0] * p[i][2] for i in range(len(p)))
                )
                / 2
            )
            if ar > 0.02:
                hit.append(i)
        B = [(G[i][:, [0, 2]].min(0) - 0.01, G[i][:, [0, 2]].max(0) + 0.01) for i in hit]
        e = [[float(q) for q in w.split()] for w in EXC(n).split("except")[1:]]
        within = lambda g, b: (g[:, [0, 2]].min(0) >= b[0]).all() and (g[:, [0, 2]].max(0) <= b[1]).all()
        n0 = len(F)
        for i, g in enumerate(G):
            if i in hit:
                ps = outside(g)[0] if not g[:, 1].min() > 6.8 and i not in gone else []
            elif any(within(g, b) for b in B) and not any(within(g, (A(x[:2]), A(x[2:4]))) for x in e):
                ps = [list(g)]
            else:
                continue
            F += [
                [p[0], p[j], p[j + 1]]
                for p in ps
                for j in range(1, len(p) - 1)
                if np.linalg.norm(np.cross(p[j] - p[0], p[j + 1] - p[0])) > 2e-3
            ]
        # which way Days's facets look: up
        for t in F[n0:]:
            if np.cross(t[1] - t[0], t[2] - t[0])[1] < 0:
                t[1], t[2] = t[2], t[1]
        s.more = "".join(" except %.2f %.2f %.2f %.2f" % (*b[0], *b[1]) for b in B)
        s.lines.append(
            "# the hill and its rolled curl: walked on as they are drawn, KH1's own shape at Days's height; Days's ground cut off about it"
        )
        s.lines.append("bank_drawn 1 ef whole 4.8 -8.5 -11.5 2.5 -4.7 " + " ".join("%.3f %.3f" % tuple(q) for q in W))
        F = F[n0:] if not __import__("os").environ.get("WRITTEN") else F
        for i in range(0, len(F), 4):
            s.lines.append("bank " + "  ".join("%.3f %.3f %.3f" % tuple(q) for t in F[i : i + 4] for q in t))
        print(
            "  hill: %d drawn faces, %d of Days's grounds given way to them, %d pieces of those about it"
            % (n0, len(hit), len(F))
        )

    def cut(s, C, p, a, b, out):  # the side of the edge a-b that is in (or out of) W, W wound one way
        sg = np.sign(sum(C[i][0] * C[(i + 1) % len(C)][1] - C[(i + 1) % len(C)][0] * C[i][1] for i in range(len(C))))
        f = lambda q: ((b[0] - a[0]) * (q[2] - a[1]) - (b[1] - a[1]) * (q[0] - a[0])) * sg * (-1 if out else 1)
        o = []
        for u, v in zip(p, p[1:] + p[:1]):
            x, y = f(u), f(v)
            if x >= 0:
                o.append(u)
            if x * y < 0:
                r = x / (x - y)
                o.append(u + (v - u) * r)
        return o

    more = ""  # (what `hill` leaves out of the grounds kept)

    def inside(s):
        w = s.wall
        u = np.roll(w, -1, 0)

        def pin(x, z):
            k = (w[:, 1] > z) != (u[:, 1] > z)
            return bool(
                np.sum(k & (x < (u[:, 0] - w[:, 0]) * (z - w[:, 1]) / np.where(k, u[:, 1] - w[:, 1], 1) + w[:, 0])) % 2
            )

        def f(x, z, far=0.0):
            if pin(x, z):
                return True
            d = np.min(
                [
                    np.hypot(
                        *(
                            A((x, z))
                            - (a + (b - a) * np.clip(((A((x, z)) - a) @ (b - a)) / max((b - a) @ (b - a), 1e-9), 0, 1))
                        )
                    )
                    for a, b in zip(s.wall, np.roll(s.wall, -1, 0))
                ]
            )
            return d < far

        return f

    def exit(s, pts, back=0.08, deep=3.0):
        """nobody behind an exit's wall: a solid from just behind it to the drawn wall; pts: its two ends, the yard on the left going a to b"""
        a, b = map(A, pts)
        d = (b - a) / np.hypot(*(b - a))
        n = A((d[1], -d[0]))
        s.solid.append(A([a + n * back, b + n * back, b + n * deep, a + n * deep]))

    def bodies(s, seed, r=0.62, px=40, up=50, every=12):
        """the edges of the floor a disc of radius r gets over (the way out along the walls), as lines"""
        x0, z0 = s.wall.min(0) - 1
        W, H = ((s.wall.max(0) + 1 - A((x0, z0))) * px).astype(int)
        im = Image.new("L", (int(W), int(H)))
        d = ImageDraw.Draw(im)
        q = lambda p: [tuple(v) for v in (A(p)[:, :2] - A((x0, z0))) * px]
        d.polygon(q(s.wall), fill=1)
        for k in s.solid:
            d.polygon(q(k), fill=0)
        free = np.asarray(im) > 0
        core = nd.distance_transform_edt(np.pad(free, 1))[1:-1, 1:-1] > r * px
        L, _ = nd.label(core)
        core = L == L[int((seed[1] - z0) * px), int((seed[0] - x0) * px)]
        keep = (nd.distance_transform_edt(~core) <= r * px) & free
        print("room %s: floor under the body line %.1f of %.1f" % (s.r, keep.sum() / px**2, free.sum() / px**2))
        fill = nd.binary_fill_holes(keep)
        s.keep = (keep, x0, z0, px)
        G = np.pad(fill, 1)
        E = {}
        for (dy, dx), (p0, p1) in {
            (0, 1): ((0, 1), (1, 1)),
            (1, 0): ((1, 1), (1, 0)),
            (0, -1): ((1, 0), (0, 0)),
            (-1, 0): ((0, 0), (0, 1)),
        }.items():
            for y, x in np.argwhere(G[1:-1, 1:-1] & ~np.roll(G, (-dy, -dx), (0, 1))[1:-1, 1:-1]):
                E.setdefault((x + p0[1], y + p0[0]), []).append((x + p1[1], y + p1[0]))
        s.lines.append(
            "# where bodies go: round the things along the walls, no gap narrower than a body left, nobody behind an exit"
        )
        while E:
            k = s0 = next(iter(E))
            c = [s0]
            while k in E:
                n = E[k].pop()
                if not E[k]:
                    del E[k]
                c.append(n)
                k = n
            if len(c) < 20:
                continue
            c = A(c) / px + A((x0, z0))
            far = int(np.hypot(*(c - c[0]).T).argmax())
            c = np.r_[simple(c[: far + 1], 0.05)[:-1], simple(c[far:], 0.05)]
            for a in range(0, len(c) - 1, every):
                s.fence(s.foot, up, c[a : a + every + 1], "bodies")

    def write(s, member, head, keeps, d=MADE):
        b = os.path.join(d, "graphics/mi/wd/wd_nm#%d/collision.kh2map.txt" % member)
        os.makedirs(os.path.dirname(b), exist_ok=True)
        open(b, "w").write(
            "\n".join(
                head
                + (
                    ["map kh1map/nm00_02.bin", "kh1_area 2", "map_frame 1 1 1 0 0 0 0 0 0"]
                    + (["include mi/wd/nm00_02_ground1.txt"] if member == 4 else [])
                )
                + [k + s.more if k.startswith("keep grounds") else k for k in keeps]
                + ["drop_faces others"]
                + s.lines
            )
            + "\n"
        )
        pickle.dump(dict(wall=s.wall, solid=s.solid, hulls=s.hulls, keep=s.keep), open("rcol_%s.pkl" % s.r, "wb"))
        print(
            "  %d fences, %d crates"
            % (sum(l.startswith("fence") for l in s.lines), sum(l.startswith("crate") for l in s.lines))
        )


HEAD = lambda r, m, sec, f: [
    "# Halloween Town room %s's collision (mi/wd/wd_nm #%d), for KINGDOM HEARTS FINAL MIX's nm00_02 drawn as that room's own settings lay"
    % (r, m),
    '# it out: the yard alone is walked, as in Days (docs/KH2_MAPS.md, "Halloween Town rooms %s"); generated by the'
    % sec,
    "# tools/hd/kh1_rooms/nmx/%s." % f,
]


def oriented(F):
    """these triangles all looking out of the surface they make together: turned alike across every edge two share, each part's most level face up"""
    key = lambda v: tuple(np.round(v, 2))
    E = {}
    one = {}
    for t in F:
        one.setdefault(frozenset(key(v) for v in t), t)  # (KH1 draws some of the curl twice)
    F = [t for k, t in one.items() if len(k) == 3]
    for i, t in enumerate(F):
        for a, b in ((0, 1), (1, 2), (2, 0)):
            E.setdefault(frozenset((key(t[a]), key(t[b]))), []).append(i)
    ny = lambda t: np.cross(t[1] - t[0], t[2] - t[0])[1]
    way = lambda t, e: next(
        ((key(t[a]), key(t[b])) for a, b in ((0, 1), (1, 2), (2, 0)) if frozenset((key(t[a]), key(t[b]))) == e), None
    )
    done = [False] * len(F)
    bad = 0
    for i in sorted(range(len(F)), key=lambda i: -abs(ny(F[i]))):
        if done[i]:
            continue
        if ny(F[i]) < 0:
            F[i][1], F[i][2] = F[i][2], F[i][1]
        done[i] = True
        q = [i]
        while q:
            j = q.pop()
            for a, b in ((0, 1), (1, 2), (2, 0)):
                e = frozenset((key(F[j][a]), key(F[j][b])))
                w = way(F[j], e)
                if len(E[e]) != 2:
                    continue
                k = E[e][0] if E[e][1] == j else E[e][1]
                same = way(F[k], e) == w
                if done[k]:
                    bad += same
                    continue
                if same:
                    F[k][1], F[k][2] = F[k][2], F[k][1]
                done[k] = True
                q.append(k)
    for t in (
        F
    ):  # (a second sheet about the hill's foot lies on the first, joined to it upside down; no overhang is that low)
        if ny(t) < 0 and min(v[1] for v in t) < 4.5:
            t[1], t[2] = t[2], t[1]
    print("  turned alike; edges that disagree:", bad)
    return F


def tris(f, box, not_=(1,)):
    D = load(f)
    q = D["P"]
    m = (
        ~np.isin(D["tex"], not_)
        & (q[..., 0].min(1) > box[0])
        & (q[..., 0].max(1) < box[2])
        & (q[..., 2].min(1) > box[1])
        & (q[..., 2].max(1) < box[3])
    )
    return q[m]


EXC = lambda n: "".join(" except " + " ".join(f2(v) for v in b) for b in tops(n))
GROUNDS = "# Days's own floors and slopes kept (their heights exactly); its exits as they are"


def room2():
    import r2

    s = Room("2", -0.5)
    s.walls()
    s.props(r2.OUT)
    curl(s, (1.40, 3.12, 22.60, 2.45, 4.45, 23.42), (1.94, 3.11, 23.02), (-9.25, -0.02, -11.45), 1.03)
    s.exit(((-7.03, 13.53), (-8.07, 12.13)), deep=1.2)
    s.exit(((-6.54, -10.60), (-4.63, -12.08)), deep=1.2)
    s.bodies((0, 0))
    s.write(7, HEAD("2", 7, "2 and 3", "rcol.py"), [GROUNDS, "keep grounds -90 -90 90 90 y -2 0.05"])
    return s


def room3():
    import r3

    s = Room("3", -0.5)
    s.walls()
    s.props([q for q in r3.OUT if q[0] != "the iron fences" and "dome" not in q[0]])
    dome = [q for q in r3.OUT if "dome" in q[0]][0]
    dm = lambda i: boxof([i])
    s.props([(dome[0], [i for i in dome[1] if not (dm(i)[1][1] < 3.75)], *dome[2:])])
    s.lines.append("# the iron fences")
    F = [q for q in r3.OUT if q[0] == "the iron fences"]
    for q in F:
        T3 = np.concatenate([turned((P[COMP == i] - A(q[2])) * A(q[5]), q[4]) + A(q[3]) for i in q[1]])
        s.thing(T3)
    s.lines.append("# the domed house's three steps")
    s.days(10, (10.9, -2.8, 12.75, -1.2), -1, 0.7)
    s.thing(tris("t3.txt", (9.0, -12.35, 10.5, -8.6)), "the low wall by the hand hut")
    curl(s, (-19.25, 3.10, 20.5, -18.5, 4.5, 21.82), (-18.88, 3.1, 21.1), (-11.4, -0.05, -10.9))
    curl(s, (-22.42, 3.05, 24.25, -21.38, 4.5, 25.5), (-22.0, 3.08, 24.95), (-15.1, -0.05, -5.65))
    s.exit(((17.06, -9.81), (18.18, -8.63)), deep=1.2)
    s.bodies((0, 0))
    s.write(10, HEAD("3", 10, "2 and 3", "rcol.py"), [GROUNDS, "keep grounds -90 -90 90 90 y -2 1"])
    return s


def curl(s, box, frm, to, sc=1.0):
    m = (T == 1) & (P.min(1) >= A(box[:3]) - 0.02).all(1) & (P.max(1) <= A(box[3:]) + 0.02).all(1)
    s.thing((P[m] - A(frm)) * sc + A(to), "the curled up grass")


def room1():
    import r1

    pr, used, gate, gone = r1.props()
    s = Room("1", -1.2)
    g_ = load("a1.txt")
    g_ = g_["P"][(np.asarray(g_["tex"]) == 1) & (g_["P"][:, :, 1].max(1) < 4.5)]
    n_ = np.cross(g_[:, 1] - g_[:, 0], g_[:, 2] - g_[:, 0])
    s.lay = Floor(g_[abs(n_[:, 1]) > 0.3 * np.linalg.norm(n_, axis=1) + 1e-6])
    s.walls()
    s.props(pr)
    s.lines.append("# the broken wall by the south wall")
    g = tris("a1.txt", (-9.6, 1.1, -6.6, 8.8), (1, 17, 42))
    xc = -7.9 - (g[..., 2] - 1.6) * 0.6 / 5.9
    g = g[(np.abs(g[..., 0] - xc) < 0.55).all(1)]
    print("stub", len(g), g.reshape(-1, 3).min(0), g.reshape(-1, 3).max(0))
    [s.thing(clip(g, 2, a, b)) for a, b in ((1, 2.4), (2.4, 3.1), (3.1, 5.4), (5.4, 7.9))]
    for f, b, n in (
        ("nm_02_gate09.txt", (5.9, 5.5, 8.9, 8.2), "the hut in the south wall (its gate 9)"),
        ("nm_02_gate10.txt", (17.0, -9.6, 20.9, -6.3), "the pointed tomb (its gate 10)"),
    ):
        s.thing(tris(f, b), n)
    s.hill(4, r1.HILL)
    s.exit(((-14.11, -6.44), (-13.91, -9.49)), deep=1.6)
    s.exit(((19.66, -12.78), (19.85, -10.82)), deep=1.0)
    s.exit(((17.23, -8.76), (17.23, -7.16)), deep=1.0)
    s.exit(((8.21, 5.44), (6.23, 5.44)), deep=1.0)
    s.bodies((10, -15))
    s.write(
        4,
        HEAD("1", 4, "1 and 7", "rcol.py"),
        [
            GROUNDS,
            "# (not the tops of its boxes about the pumpkins, stones and low walls: what is drawn has its own)",
            "keep grounds -90 -90 90 90 y -3 20" + EXC(4),
        ],
    )
    return s


ARCH = ((-15.05, -1, -13, 2), (-13.1, -1, -11.9, 2))


def arch(s):
    """the bridge's arch: its underside and sides (Days's own ceiling hangs half a unit under the arch either game draws)"""
    X = (-14.984, -14.3, -13.2, -12.3, -11.86)
    Y = (-3.06, -2.48, -2.29, -2.57, -3.36)
    D = lambda x: float(np.interp(x, (-15.27, -13.0586, -11.2158), (-1.7666, -1.9785, -2.1875)))
    q = []
    for a, b, h, k in zip(X, X[1:], Y, Y[1:]):
        for z, w in ((-0.957, 0), (1.955, 1)):
            f = [(a, h, z), (b, k, z), (b, D(b), z), (a, D(a), z)]
            q.append(f[::-1] if w == 0 else f)
        q.append([(a, h, -0.957), (b, k, -0.957), (b, k, 1.955), (a, h, 1.955)])
    s.lines.append("# the bridge's arch, as it is drawn")
    for f in q:
        s.lines.append(
            "bank front " + "  ".join("%.3f %.3f %.3f" % tuple(p) for m in (1, 2) for p in (f[0], f[m], f[m + 1]))
        )


def room7():
    import r7

    pr, used = r7.props()
    s = Room("7", -7.4)
    s.walls()
    s.props([q for q in pr if "gate" not in q[0]])
    g = tris("t7.txt", (-21.5, -4, -17.4, 5.6), (1, 2, 22, 24, 28, 41, 43, 15))
    c = g.mean(1)
    for k in (c[:, 2] < -0.95, c[:, 2] > 2.3):
        s.thing(g[k], "the bridge's gate")
    s.lines.append("# the river's banks, the steps down to it, the bridge and its rails: where Days has them")
    s.days(
        19,
        (-19.7, -11.8, -5.9, 19.6),
        -8,
        1,
        ((-18.95, -10.8, -14.6, -10.4), (-18.95, 18.1, -10.9, 18.85), (-15.05, -1, -13, 2), (-13.1, -1, -11.9, 2)),
        one=True,
    )
    arch(s)
    s.exit(((-18.93, 2.39), (-18.90, -1.05)), deep=0.6)
    s.exit(((-14.70, -10.64), (-12.15, -10.59)), deep=0.8)
    s.exit(((11.56, 2.40), (11.39, 5.76)), deep=2.0)
    s.bodies((0, 2))
    s.write(
        19,
        HEAD("7", 19, "1 and 7", "rcol.py"),
        [
            GROUNDS,
            "keep grounds -90 -90 90 90 y -9 6" + EXC(19),
            "keep ceilings -90 -90 90 90 y -9 6 except -15.05 -1 -11.9 2",
        ],
    )
    return s


if __name__ == "__main__":
    for r in sys.argv[1:]:
        globals()["room" + r]()
