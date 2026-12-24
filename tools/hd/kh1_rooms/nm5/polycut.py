"""polycut.py: a polygon less a hole, in triangles (from nm/breach.py)"""

import numpy as np


def _area(P):
    return 0.5 * np.sum(P[:, 0] * np.roll(P[:, 1], -1) - np.roll(P[:, 0], -1) * P[:, 1])


def _cross(o, a, b):
    return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])


def _segx(p, q, r, s):
    d1, d2, d3, d4 = _cross(r, s, p), _cross(r, s, q), _cross(p, q, r), _cross(p, q, s)
    return (
        ((d1 > 1e-12) != (d2 > 1e-12))
        and ((d3 > 1e-12) != (d4 > 1e-12))
        and min(abs(d1), abs(d2), abs(d3), abs(d4)) > 1e-12
    )


def cut(outer, hole):
    """triangles (indices into the returned points) of the polygon `outer` less `hole` (2D, no other crossing)"""
    O = np.array(outer, float)
    Hh = np.array(hole, float)
    if _area(O) < 0:
        O = O[::-1]
    if _area(Hh) > 0:
        Hh = Hh[::-1]
    i = int(Hh[:, 0].argmax())
    h = Hh[i]
    edges = [(O[k], O[(k + 1) % len(O)]) for k in range(len(O))] + [
        (Hh[k], Hh[(k + 1) % len(Hh)]) for k in range(len(Hh))
    ]
    best = None
    for k, v in sorted(enumerate(O), key=lambda e: np.hypot(*(e[1] - h))):
        if not any(_segx(h, v, p, q) for p, q in edges):
            best = k
            break
    P = list(O[: best + 1]) + [Hh[(i + j) % len(Hh)] for j in range(len(Hh) + 1)] + list(O[best:])
    P = np.array(P)
    idx = list(range(len(P)))
    tris = []

    def inside(p, a, b, c):
        return _cross(a, b, p) >= -1e-12 and _cross(b, c, p) >= -1e-12 and _cross(c, a, p) >= -1e-12

    guard = 0
    while len(idx) > 3 and guard < 100000:
        guard += 1
        n = len(idx)
        done = False
        for t in range(n):
            ia, ib, ic = idx[t - 1], idx[t], idx[(t + 1) % n]
            a, b, c = P[ia], P[ib], P[ic]
            if _cross(a, b, c) <= 1e-12:
                continue
            if any(
                inside(P[j], a, b, c) and not (np.allclose(P[j], a) or np.allclose(P[j], b) or np.allclose(P[j], c))
                for j in idx
                if j not in (ia, ib, ic)
            ):
                continue
            tris.append((ia, ib, ic))
            idx.pop(t)
            done = True
            break
        if not done:
            break
    if len(idx) == 3:
        tris.append(tuple(idx))
    return P, tris
