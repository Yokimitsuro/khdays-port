"""plan5.py: where KH1's nm00_02 plan goes in Days's room 5 (room units): the mesh `stretch_mesh` takes, its map and back."""

import numpy as np

UP = -3.05
XA, TA = (-150, 19.8, 24, 31, 33, 150), (-177, -7.2, -2.0, 8.0, 10.2, 127.2)  # rows by the strip (z <= 17)
XB, TB = XA, (-177, -7.2, -0.65, 6.35, 8.35, 125.35)  # rows by the gate and past it: as they are, moved
ROWS = [
    (-150, -176.8, TA),
    (-9.5, -36.3, TA),
    (-2.3, -20, TA),
    (9.7, -8, TA),
    (17, 6.8, TA),
    (19.5, 10.1, TB),
    (150, 140.6, TB),
]


def mesh():
    K = []
    T = []
    F = []
    for z, tz, tx in ROWS:
        for x, t in zip(XA, tx):
            K.append((x, z))
            T.append((t, tz))
    n = len(XA)
    for r in range(len(ROWS) - 1):
        for i in range(n - 1):
            a = r * n + i
            F += [(a, a + 1, a + n), (a + 1, a + n + 1, a + n)]
    return np.array(K, float), np.array(T, float), F


_K, _T, _F = mesh()


def _put(p, A, B):
    p = np.asarray(p, float)
    s = p.shape[:-1]
    q = p.reshape(-1, 2)
    o = np.full_like(q, np.nan)
    best = np.full(len(q), -9.0)
    for f in _F:
        a, b, c = A[list(f)]
        M = np.array([b - a, c - a]).T
        l = np.linalg.solve(M, (q - a).T).T
        w = np.c_[1 - l.sum(1), l]
        m = w.min(1) > np.maximum(best, -1e-6)
        best[m] = w[m].min(1)
        o[m] = w[m] @ B[list(f)]
    return o.reshape(*s, 2)


fwd = lambda p: _put(p, _K, _T)  # KH1's plan (x z) -> the room's
back = lambda p: _put(p, _T, _K)
