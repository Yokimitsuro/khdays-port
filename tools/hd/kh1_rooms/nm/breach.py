"""breach.py: the hole in the south wall behind the three pumpkin stalks, as KH1 has it (its wall broken there, the streaked
patch, picture 52, behind): KH1's opening traced as seen from the square, cut out of the new wall's front (anew.face) and
its broken edges carried back to the patch (which the stalks' move already draws)."""

import numpy as np
from nm_fit import KP
from nm_fit import KT
from nm_fit import comp

FRM, TO, TURN = (-4.915, 0, 30.34), (0.83, 0.05, 19.81), -3.6  # the stalks' own move (things.py 'pumpkin planks')
SEG = 4  # the segment of anew.WALL['west'] the stalks stand on


def _apply(P):
    from things import apply

    return apply(np.asarray(P, float), FRM, TO, TURN, (1, 1, 1))


def frame(pts):
    """the segment's start, its direction, its front's normal (side -1: the left hand), the length before it"""
    P = np.array(pts)[:, :2]
    a, b = P[SEG], P[SEG + 1]
    d = (b - a) / np.linalg.norm(b - a)
    return a, d, np.array([d[1], -d[0]]), sum(np.hypot(*(P[i + 1] - P[i])) for i in range(SEG))


def _local(X, pts):
    a, d, m, s0 = frame(pts)
    return np.stack([s0 + (X[..., [0, 2]] - a) @ d, X[..., 1], (X[..., [0, 2]] - a) @ m], -1)


def _trace(M):
    """the outline of the largest blob of M (True cells) as cell corners, walked round its edge"""
    from scipy import ndimage

    lab, n = ndimage.label(M)
    k = 1 + np.argmax(ndimage.sum(M, lab, range(1, n + 1)))
    B = lab == k
    B = ndimage.binary_fill_holes(B)
    E = {}
    H, W = B.shape
    for i in range(H):
        for j in range(W):
            if not B[i, j]:
                continue
            for (p, q), o in (
                (((i, j), (i, j + 1)), (i - 1, j)),
                (((i, j + 1), (i + 1, j + 1)), (i, j + 1)),
                (((i + 1, j + 1), (i + 1, j)), (i + 1, j)),
                (((i + 1, j), (i, j)), (i, j - 1)),
            ):
                if not (0 <= o[0] < H and 0 <= o[1] < W and B[o]):
                    E[p] = q
    s = next(iter(E))
    out = [s]
    c = E[s]
    while c != s:
        out.append(c)
        c = E[c]
    return np.array(out, float)


def _simplify(P, tol):
    def dp(a, b):
        if b - a < 2:
            return [a]
        v = P[b] - P[a]
        L = np.hypot(*v) or 1e-9
        w = P[a + 1 : b] - P[a]
        d = np.abs(v[0] * w[:, 1] - v[1] * w[:, 0]) / L
        i = a + 1 + int(d.argmax())
        return dp(a, i) + dp(i, b) if d.max() > tol else [a]

    n = len(P)
    k = int(np.argmax(np.hypot(*(P - P[0]).T)))
    return P[dp(0, k) + dp(k, n - 1) + [n - 1]][:-1] if k else P


_CACHE = {}


def opening(pts, cell=0.03):
    """(the hole in the segment's (along, height), the patch's depth behind the front as a function of both)"""
    if "o" in _CACHE:
        return _CACHE["o"]
    c = KP.mean(1)
    nn = np.cross(KP[:, 1] - KP[:, 0], KP[:, 2] - KP[:, 0])
    nn /= np.linalg.norm(nn, axis=1)[:, None] + 1e-12
    near = (c[:, 0] > -11) & (c[:, 0] < 2) & (c[:, 2] > 28.5) & (c[:, 2] < 32)
    patch = (KT == 52) & (comp == 17534)
    wallf = (comp == 681) & np.isin(KT, (2, 4)) & near & (nn[:, 2] < -0.3)
    Pp = _local(_apply(KP[patch]), pts)
    Pw = _local(_apply(KP[wallf]), pts)
    s0, s1 = Pp[..., 0].min() - 0.2, Pp[..., 0].max() + 0.2
    y0, y1 = Pp[..., 1].min() - 0.2, Pp[..., 1].max() + 0.2
    S, Y = np.meshgrid(np.arange(s0, s1, cell) + cell / 2, np.arange(y0, y1, cell) + cell / 2)
    D = np.full(S.shape, -1e9)
    K = np.zeros(S.shape, int)
    for kind, Tr in ((1, Pp), (2, Pw)):
        for t in Tr:
            (ax, ay, az), (bx, by, bz), (cx, cy, cz) = t
            den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
            if abs(den) < 1e-12:
                continue
            l1 = ((by - cy) * (S - cx) + (cx - bx) * (Y - cy)) / den
            l2 = ((cy - ay) * (S - cx) + (ax - cx) * (Y - cy)) / den
            l3 = 1 - l1 - l2
            inside = (l1 >= 0) & (l2 >= 0) & (l3 >= 0)
            z = l1 * az + l2 * bz + l3 * cz
            w = inside & (z > D)
            D[w] = z[w]
            K[w] = kind
    corner = _trace(K == 1)  # (row, column) of cell corners
    H = np.stack([s0 + corner[:, 1] * cell, y0 + corner[:, 0] * cell], -1)
    H = _simplify(H, 0.05)
    A = np.c_[np.ones(len(Pp.reshape(-1, 3))), Pp.reshape(-1, 3)[:, :2]]
    coef = np.linalg.lstsq(A, Pp.reshape(-1, 3)[:, 2], rcond=None)[0]
    _CACHE["o"] = (H, lambda s, y: coef[0] + coef[1] * s + coef[2] * y)
    return _CACHE["o"]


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


RAISE = (
    11.1,
    2.2,
)  # the wall's top over the patch (KH1's own is higher there than Days's: the patch reaches 10.7), its slopes


def raised(pts):
    """the wall's line with its stretch over the patch carried up to RAISE; the corner the hole straddles dropped (the
    segments either side are in line to 0.03 degrees), so lengths along it, which the hole is measured in, stay put"""
    P = [tuple(map(float, p)) for p in pts]
    A_ = np.array(P)
    a, d, _, s0 = frame(pts)
    S = np.r_[0, np.cumsum(np.hypot(*np.diff(A_[:, :2], axis=0).T))]
    H, _ = opening(pts)
    lo, hi = H[:, 0].min() - 0.6, H[:, 0].max() + 0.6
    top, w = RAISE
    new = [
        (*(a + d * (v - s0)), np.interp(v, S, A_[:, 2]), y if y is not None else np.interp(v, S, A_[:, 3]))
        for v, y in ((lo - w, None), (lo, top), (hi, top), (hi + w, None))
    ]
    keep = lambda j: not (lo - w <= S[j] <= hi + w)
    return (
        [P[j] for j in range(len(P)) if S[j] < lo - w and keep(j)]
        + new
        + [P[j] for j in range(len(P)) if S[j] > hi + w]
    )
