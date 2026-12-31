"""court.py: the entrance court's paving: KH1's four pictures of a quarter disc (22 43 / 15 19) laid whole round Days's
middle, cut to the hole KH1's own court floor leaves; `court(...)` gives add_face triangles (tex, 3x[x y z s t r g b])."""

import numpy as np
from nm_fit import KC, KP, KT, TC
from collections import defaultdict

COL = np.load("col.npy")
S = 6.3
TURN = -24.2
FLOOR = (
    np.isin(KT, (43, 19, 22, 9))
    & (KP[:, :, 0].mean(1) > 15.8)
    & (KP[:, :, 2].mean(1) > 22)
    & (KP[:, :, 1].max(1) < 1.0)
)


def clip(p, a, b, keep):
    """polygon p (n x 2) left of a->b (keep=1) or right"""
    d = lambda v: keep * ((b[0] - a[0]) * (v[1] - a[1]) - (b[1] - a[1]) * (v[0] - a[0]))
    o = []
    for i in range(len(p)):
        u, v = p[i], p[(i + 1) % len(p)]
        du, dv = d(u), d(v)
        if du >= -1e-9:
            o.append(u)
        if (du > 1e-9 and dv < -1e-9) or (du < -1e-9 and dv > 1e-9):
            s = du / (du - dv)
            o.append(u + (v - u) * s)
    return o


_a = np.radians(TURN)
R_ = np.array([[np.cos(_a), np.sin(_a)], [-np.sin(_a), np.cos(_a)]])


def area(p):
    p = np.array(p)
    return 0.5 * float(np.sum(p[:, 0] * np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) * p[:, 1])) if len(p) > 2 else 0


def ears(P):
    P = [np.array(p) for p in P]
    if area(P) < 0:
        P = P[::-1]
    o = []
    cr = lambda a, b, c: (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    while len(P) > 3:
        best = None
        for i in range(len(P)):
            a, b, c = P[i - 1], P[i], P[(i + 1) % len(P)]
            if cr(a, b, c) <= 1e-9:
                continue
            if any(
                cr(a, b, q) >= -1e-9 and cr(b, c, q) >= -1e-9 and cr(c, a, q) >= -1e-9
                for q in P
                if not (q is a or q is b or q is c)
            ):
                continue
            L = [np.hypot(*(a - b)), np.hypot(*(b - c)), np.hypot(*(a - c))]
            g = cr(a, b, c) / max(L) ** 2
            if best is None or g > best[0]:
                best = (g, i)
        if best is None:
            i = min(range(len(P)), key=lambda i: abs(cr(P[i - 1], P[i], P[(i + 1) % len(P)])))
            P.pop(i)
            continue
        i = best[1]
        o.append([P[i - 1], P[i], P[(i + 1) % len(P)]])
        P.pop(i)
    if len(P) == 3:
        o.append(P)
    return o


def outline():
    """the floor's outer edge in KH1's plan (a loop of x z)"""
    return np.array(
        [
            (16.87, 31.54),
            (17.77, 32.35),
            (19.41, 33.07),
            (21.05, 33.29),
            (21.81, 33.16),
            (22.48, 32.95),
            (23.41, 32.33),
            (23.71, 31.94),
            (24.64, 30.77),
            (24.79, 30.52),
            (24.83, 29.47),
            (25.0, 28.27),
            (24.83, 27.03),
            (24.15, 25.83),
            (24.05, 25.63),
            (23.36, 25.08),
            (22.88, 24.63),
            (22.02, 24.21),
            (21.54, 23.97),
            (21.05, 23.86),
            (20.11, 23.67),
            (19.1, 23.78),
            (18.96, 23.8),
            (18.32, 23.88),
            (17.68, 24.19),
            (17.4, 24.49),
            (16.87, 25.03),
            (15.95, 26.96),
            (15.82, 28.27),
            (16.19, 30.32),
        ]
    )


def mapped(L, put):
    """a KH1 plan line through the mesh, with a corner where it crosses the mesh's edges"""
    o = []
    for a, b in zip(L, np.roll(L, -1, 0)):
        n_ = max(2, int(np.hypot(*(b - a)) / 0.02))
        q = [a + (b - a) * i / n_ for i in range(n_ + 1)]
        f = [put.shares(v)[0] for v in q]
        o.append(put(a))
        for i in range(n_):
            if f[i] != f[i + 1]:
                lo, hi = q[i], q[i + 1]
                for _ in range(24):
                    m = (lo + hi) / 2
                    if put.shares(m)[0] == f[i]:
                        lo = m
                    else:
                        hi = m
                v = put(lo)
                if np.hypot(*(v - o[-1])) > 1e-3 and np.hypot(*(v - put(b))) > 1e-3:
                    o.append(v)
    return np.array(o)


def plane(t, v):
    a, b, c = t
    D = (b[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (b[2] - a[2])
    u = ((v[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (v[1] - a[2])) / D
    w = ((b[0] - a[0]) * (v[1] - a[2]) - (v[0] - a[0]) * (b[2] - a[2])) / D
    return a[1] + u * (b[1] - a[1]) + w * (c[1] - a[1])


def shade(v, inv, T0=None):
    """KH1's own colour of its floor there: turned so that its pumpkin's and tree's dark lie under Days's"""
    d = np.asarray(v) - TC
    r = np.hypot(*d)
    f = np.degrees(np.arctan2(d[1], d[0]))
    g = lambda at, w: np.exp(-((((f - at + 180) % 360 - 180) / w) ** 2))
    q = 2.75 + 1.1 * g(-41.5, 22) - 0.45 * g(-167, 25)
    k = np.radians(f + 40.9)
    k = KC + np.array([np.cos(k), np.sin(k)]) * min(r / q, 4.3)
    P = KP[FLOOR][:, :, [0, 2]]
    c = COL[FLOOR][:, :, :3]
    a, b, d = P[:, 0], P[:, 1], P[:, 2]
    D = (b[:, 0] - a[:, 0]) * (d[:, 1] - a[:, 1]) - (d[:, 0] - a[:, 0]) * (b[:, 1] - a[:, 1])
    D = np.where(abs(D) < 1e-9, 1e-9, D)
    u = ((k[0] - a[:, 0]) * (d[:, 1] - a[:, 1]) - (d[:, 0] - a[:, 0]) * (k[1] - a[:, 1])) / D
    w = ((b[:, 0] - a[:, 0]) * (k[1] - a[:, 1]) - (k[0] - a[:, 0]) * (b[:, 1] - a[:, 1])) / D
    m = np.minimum(np.minimum(u, w), 1 - u - w)
    i = int(np.argmax(m))
    s = np.clip([1 - u[i] - w[i], u[i], w[i]], 0, 1)
    s /= s.sum()
    return s @ c[i]


def edge_y(v, mid):
    c = mid[:, :, [0, 2]].mean(1)
    i = int(np.argmin(np.hypot(*(c - np.asarray(v)).T)))
    return plane(mid[i], v)


def court(K, T, F, put, G0, ymax=1.6, pits=()):
    """`pits`: the plan triangles KH1's earth patches take, left out of the paving"""
    inv = None
    P = mapped(outline(), put)
    a = np.radians(TURN)
    R = np.array([[np.cos(a), np.sin(a)], [-np.sin(a), np.cos(a)]])  # room -> tile frame
    far = np.array([R_ @ (p - TC) for p in P])[:, 0] > -12
    wide = np.array([TC + (p - TC) * (1 + 0.45 / np.hypot(*(p - TC))) for p in P])
    E = [(t, 0) for t in ears(P)]
    for i in range(len(P)):  # a border of it under the grass
        j = (i + 1) % len(P)
        if far[i] and far[j] and np.hypot(*(P[i] - P[j])) > 1e-3:
            E += [([P[i], P[j], wide[j]], 0.03), ([P[i], wide[j], wide[i]], 0.03)]
    out = []
    g = S / 3
    mid = G0[G0[:, :, 1].max(1) < ymax]
    tot = 0
    to = lambda v: R @ (np.asarray(v) - TC)
    back = lambda q: R.T @ q + TC
    for e, down in E:
        e2 = [to(v) for v in e]
        lo, hi = np.min(e2, 0), np.max(e2, 0)
        for i in range(int(np.floor(lo[0] / g)), int(np.ceil(hi[0] / g))):
            for j in range(int(np.floor(lo[1] / g)), int(np.ceil(hi[1] / g))):
                q = [np.array(v) for v in e2]
                for A, B in (
                    ((i * g, j * g), (i * g + g, j * g)),
                    ((i * g + g, j * g), (i * g + g, j * g + g)),
                    ((i * g + g, j * g + g), (i * g, j * g + g)),
                    ((i * g, j * g + g), (i * g, j * g)),
                ):
                    if len(q) >= 3:
                        q = clip(q, A, B, 1)
                if len(q) < 3 or abs(area(q)) < 1e-5:
                    continue
                tot += abs(area(q))
                c = np.mean(q, 0)
                left = [q]
                for t in pits:
                    w = [to(v) for v in t]
                    s = 1 if area(w) > 0 else -1
                    nx = []
                    for piece in left:
                        p = piece
                        for k in range(3):
                            if len(p) < 3:
                                break
                            x = clip(p, w[k], w[(k + 1) % 3], -s)
                            if len(x) >= 3 and abs(area(x)) > 1e-5:
                                nx.append(x)
                            p = clip(p, w[k], w[(k + 1) % 3], s)
                    left = nx
                for t in mid:
                    w = [to(v) for v in t[:, [0, 2]]]
                    s = 1 if area(w) > 0 else -1
                    nx = []
                    for piece in left:
                        p = piece
                        for k in range(3):
                            if len(p) < 3:
                                break
                            x = clip(p, w[k], w[(k + 1) % 3], -s)
                            if len(x) >= 3 and abs(area(x)) > 1e-5:
                                nx.append(x)
                            p = clip(p, w[k], w[(k + 1) % 3], s)
                        if len(p) >= 3 and abs(area(p)) > 1e-5:
                            out.append((p, c, t, down))
                    left = nx
                for p in left:
                    out.append((p, c, None, down))
    faces = defaultdict(list)
    for p, c, t, down in out:
        ix, iz = int(abs(c[0]) // S), int(abs(c[1]) // S)
        tex = {(0, 0): 43, (1, 0): 22, (0, 1): 19, (1, 1): 15}.get((min(ix, 1), min(iz, 1)))
        V = []
        for q in p:
            v = back(q)
            y = (plane(t, v) if t is not None else edge_y(v, mid)) - down
            u_, v_ = abs(q[0]) / S - min(ix, 1), abs(q[1]) / S - min(iz, 1)
            V.append((v[0], y, v[1], np.clip(1 - u_, 0.004, 0.996), np.clip(v_, 0.004, 0.996), *shade(v, inv)))
        for k in range(1, len(V) - 1):
            faces[tex].append((V[0], V[k + 1], V[k]))
    return faces
