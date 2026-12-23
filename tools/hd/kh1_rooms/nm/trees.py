"""trees.py: the bark pieces grouped to trees by touch; plan picture v/trees.png."""

import numpy as np
from lib import load

k = load("raw.txt")
c = np.load("comp.npy")
P = k["P"]
T = k["tex"]


def dist(pts, tris):
    """least distance of each point to the triangles"""
    best = np.full(len(pts), 1e9)
    a, b, d = tris[:, 0], tris[:, 1], tris[:, 2]
    ab, ac = b - a, d - a
    for i, p in enumerate(pts):
        ap = p - a
        d1 = (ab * ap).sum(1)
        d2 = (ac * ap).sum(1)
        bp = p - b
        d3 = (ab * bp).sum(1)
        d4 = (ac * bp).sum(1)
        cp = p - d
        d5 = (ab * cp).sum(1)
        d6 = (ac * cp).sum(1)
        vc = d1 * d4 - d3 * d2
        vb = d5 * d2 - d1 * d6
        va = d3 * d6 - d5 * d4
        den = va + vb + vc
        den = np.where(abs(den) < 1e-12, 1, den)
        v = vb / den
        w = vc / den
        q = a + ab * v[:, None] + ac * w[:, None]
        ins = (v >= 0) & (w >= 0) & (v + w <= 1)
        r = np.where(ins, np.linalg.norm(p - q, axis=1), 1e9)
        for o, e in ((a, ab), (a, ac), (b, d - b)):
            t = np.clip(((p - o) * e).sum(1) / np.maximum((e * e).sum(1), 1e-12), 0, 1)
            r = np.minimum(r, np.linalg.norm(p - o - e * t[:, None], axis=1))
        best[i] = r.min()
    return best


if __name__ == "__main__":
    ids = [i for i in np.unique(c) if set(T[c == i]) == {47}]
    print(len(ids), "bark pieces")
    tri = {i: P[c == i] for i in ids}
    lo = {i: tri[i].reshape(-1, 3).min(0) for i in ids}
    hi = {i: tri[i].reshape(-1, 3).max(0) for i in ids}
    vol = {i: np.prod(hi[i] - lo[i]) for i in ids}
    par = {i: i for i in ids}

    def f(i):
        while par[i] != i:
            i = par[i]
        return i

    R = {}
    for i in ids:
        near = []
        for j in ids:
            if i == j or (lo[i] > hi[j] + 0.2).any() or (hi[i] < lo[j] - 0.2).any():
                continue
            v = np.unique(tri[i].reshape(-1, 3).round(3), axis=0)
            near.append((float(dist(v, tri[j]).min()), j))
        R[i] = sorted(near)[:3]
    D = sorted(r[0][0] if r else 9 for r in R.values())
    print("nearest dist quantiles", [round(D[int(q * (len(D) - 1))], 3) for q in (0, 0.25, 0.5, 0.75, 0.9, 0.95, 1)])
    for lim in (0.02, 0.05, 0.1, 0.2):
        par = {i: i for i in ids}
        for i in ids:
            for d, j in R[i]:
                if d < lim:
                    par[f(i)] = f(j)
        g = {}
        for i in ids:
            g.setdefault(f(i), []).append(i)
        print(lim, len(g), sorted([len(x) for x in g.values()], reverse=True)[:40])
    import pickle

    pickle.dump(R, open("trees.pkl", "wb"))
