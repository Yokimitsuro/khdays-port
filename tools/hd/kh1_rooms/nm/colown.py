"""colown.py: each of nm00_01's collision faces to the drawn thing it stands for: the mesh (-1), or a thing things() moves.
Writes own.npy (the thing's index a face, -1 the mesh) and prints each thing's faces by their collision piece."""

import numpy as np
from nm_fit import KP, comp
from gen import build
from things import things
from scipy.spatial import cKDTree


def tri_samples(P, d=0.25):
    o = []
    own = []
    for i, t in enumerate(P):
        e = max(np.linalg.norm(t[1] - t[0]), np.linalg.norm(t[2] - t[0]), np.linalg.norm(t[2] - t[1]))
        n = min(40, max(1, int(np.ceil(e / d))))
        a, b = np.mgrid[0 : n + 1, 0 : n + 1]
        k = a + b <= n
        a = a[k] / n
        b = b[k] / n
        o.append(t[0] + a[:, None] * (t[1] - t[0]) + b[:, None] * (t[2] - t[0]))
        own.append(np.full(len(a), i))
    return np.concatenate(o), np.concatenate(own)


def raw_collision():
    L = [l.split() for l in open("kraw.txt")]
    P = np.array([list(map(float, l[3:12])) for l in L]).reshape(-1, 3, 3) / 100
    return P, np.array([int(l[2]) for l in L]), np.array([int(l[0]) for l in L]), np.array([int(l[1]) for l in L])


if __name__ == "__main__":
    K, T, F, put, G0, L = build()
    Th = things(put)
    of = np.full(len(KP), -1)
    for n, t in enumerate(Th):
        of[np.isin(comp, t[1])] = n
    S, sw = tri_samples(KP)
    so = of[sw]
    C, fl, gr, tr = raw_collision()
    kc = np.load("kcomp.npy")
    trees = {n: cKDTree(S[so == n]) for n in range(-1, len(Th)) if (so == n).any()}
    dist = np.full((len(C), len(Th) + 1), 9e9)
    for i, t in enumerate(C):
        q = np.array([t[0], t[1], t[2], (t[0] + t[1]) / 2, (t[1] + t[2]) / 2, (t[0] + t[2]) / 2, t.mean(0)])
        q = t.mean(0) + (q - t.mean(0)) * 0.9
        for n, k in trees.items():
            dist[i, n + 1] = np.mean(np.minimum(k.query(q)[0], 3))
    np.save("coldist.npy", dist)
    own = dist.argmin(1) - 1
    np.save("own.npy", own)
    N = np.cross(C[:, 1] - C[:, 0], C[:, 2] - C[:, 0])
    up = N[:, 1] / np.maximum(np.linalg.norm(N, axis=1), 1e-9)
    print("mesh", (own == -1).sum())
    for n, t in enumerate(Th):
        m = own == n
        if m.any():
            print(
                "%-18s" % t[0],
                m.sum(),
                "up",
                (m & (up > 0.7)).sum(),
                {int(i): int((m & (kc == i)).sum()) for i in np.unique(kc[m])},
                "far %.2f" % dist[m, n + 1].max(),
            )
