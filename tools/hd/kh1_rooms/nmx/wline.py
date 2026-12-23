"""wline.py: the drawn walls' inner line of a room: rays from a loop inside the yard outward at a body's heights, first wall-pictured face met; its top"""

import numpy as np
from kit import A

WALLTEX = (2, 22, 15, 10, 0)


def rays(T3, o, d, reach):
    """for each ray (o,d): the nearest hit's distance on triangles T3 (n,3,3)"""
    a, b, c = T3[:, 0], T3[:, 1], T3[:, 2]
    e1, e2 = b - a, c - a
    best = np.full(len(o), np.inf)
    for i, (p, v) in enumerate(zip(o, d)):
        h = np.stack(
            [v[1] * e2[:, 2] - v[2] * e2[:, 1], v[2] * e2[:, 0] - v[0] * e2[:, 2], v[0] * e2[:, 1] - v[1] * e2[:, 0]], 1
        )
        det = (e1 * h).sum(1)
        ok = np.abs(det) > 1e-9
        iv = np.where(ok, 1 / np.where(ok, det, 1), 0)
        s = p - a
        u = (s * h).sum(1) * iv
        q = np.stack(
            [
                s[:, 1] * e1[:, 2] - s[:, 2] * e1[:, 1],
                s[:, 2] * e1[:, 0] - s[:, 0] * e1[:, 2],
                s[:, 0] * e1[:, 1] - s[:, 1] * e1[:, 0],
            ],
            1,
        )
        w = (v * q).sum(1) * iv
        t = (e2 * q).sum(1) * iv
        k = ok & (u >= -1e-4) & (w >= -1e-4) & (u + w <= 1.0001) & (t > 0) & (t < reach)
        if k.any():
            best[i] = t[k].min()
    return best


def line(D, loop, floor, hs=(0.35, 1.1, 1.9), step=0.5, reach=4.0, tex=WALLTEX, only=None):
    """[(x,z,y top) or None at each sample], loop: a closed list of places inside the walls, counter to nothing in particular"""
    m = np.isin(D["tex"], tex)
    m = m if only is None else m & only
    q = D["P"][m]
    L = A(list(loop) + [loop[0]])
    area = 0.5 * np.sum(L[:-1, 0] * L[1:, 1] - L[1:, 0] * L[:-1, 1])
    o = []
    for a, b in zip(L, L[1:]):
        n = max(1, int(round(np.hypot(*(b - a)) / step)))
        d = (b - a) / np.hypot(*(b - a))
        out = A((d[1], -d[0])) * (1 if area > 0 else -1)
        for i in range(n + 1):
            o.append((a + (b - a) * i / n, out))
    P0 = A([p for p, _ in o])
    V = A([(v[0], 0, v[1]) for _, v in o])
    r = []
    for h in hs:
        r.append(rays(q, A([(p[0], floor(*p) + h, p[1]) for p in P0]), V, reach))
    r = np.min(r, 0)
    res = []
    for p, v, t in zip(P0, V[:, [0, 2]], r):
        res.append(None if not np.isfinite(t) else tuple(p + v * t))
    return P0, V[:, [0, 2]], res


def simple(p, e=0.05):
    p = A(p)
    if len(p) < 3:
        return p
    a, b = p[0], p[-1]
    v = b - a
    l = np.hypot(*v)
    t = np.hypot(*(p - a).T) if l < 1e-9 else np.abs(v[0] * (p[:, 1] - a[1]) - v[1] * (p[:, 0] - a[0])) / l
    k = int(t.argmax())
    return np.r_[simple(p[: k + 1], e)[:-1], simple(p[k:], e)] if t[k] > e else A([a, b])
