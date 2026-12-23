"""walls.py: the main piece's upright faces from above, each plan corner numbered (walls.txt: id x z, heights, pictures)."""

import numpy as np
from lib import load

k = load("raw.txt")
comp = np.load("comp.npy")
ids, c = np.unique(comp, return_counts=True)
m = np.isin(comp, (int(__import__("os").environ.get("PIECE", ids[c.argmax()])),))
P, T = k["P"][m], k["tex"][m]
n = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0])
n /= np.linalg.norm(n, axis=1)[:, None] + 1e-9
ok = (abs(n[:, 1]) < 0.6) & np.isin(T, (2, 3, 4, 30, 32, 21, 8))
seg = {}
vx = {}
for t, x, nn in zip(P[ok], T[ok], n[ok]):
    for a, b in ((0, 1), (1, 2), (2, 0)):
        p, q = t[a], t[b]
        e = tuple(sorted(((round(p[0], 2), round(p[2], 2)), (round(q[0], 2), round(q[2], 2)))))
        if e[0] != e[1]:
            seg.setdefault(e, set()).add(int(x))
    for p in t:
        vx.setdefault((round(p[0], 2), round(p[2], 2)), set()).add((round(p[1], 2), int(x)))
V = sorted(vx)
I = {v: i for i, v in enumerate(V)}
if __name__ == "__main__":
    o = open("walls.txt", "w")
    for v in V:
        o.write("%d %.2f %.2f : %s\n" % (I[v], *v, " ".join("%.2f/%d" % h for h in sorted(vx[v]))))
