"""rail.py: KH1's bridge rails: pieces, corners by section, where they land (r7's plan) and Days's own rail there"""

import numpy as np
from kit import A

D = []
for l in open("dcn19.txt"):
    v, *nm = l.split("#")
    v = v.split()
    t = A(v[2:]).reshape(-1, 3)
    D.append((v[0], t))


def days(x, side):
    """Days's rail at x: (inner z, outer z, top y, under y)"""
    o = []
    for k, t in D:
        if (
            t[:, 0].min() > x
            or t[:, 0].max() < x
            or t[:, 1].max() > 1.2
            or t[:, 1].min() < -2.6
            or (t[:, 2].mean() > 0.5) != (side > 0)
            or t[:, 2].min() < -2.7
            or t[:, 2].max() > 3.7
            or -0.35 < t[:, 2].min()
            and t[:, 2].max() < 1.4
            or np.ptp(t[:, 2]) > 2.4
        ):
            continue
        n = np.cross(t[1] - t[0], t[2] - t[0])
        n /= np.linalg.norm(n)
        q = []
        for i in range(len(t)):
            a, b = t[i], t[(i + 1) % len(t)]
            if (a[0] - x) * (b[0] - x) < 0:
                q.append(a + (b - a) * (x - a[0]) / (b[0] - a[0]))
        if len(q) == 2:
            o.append((k, n, q))
    return o
