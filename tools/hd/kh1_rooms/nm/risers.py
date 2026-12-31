"""risers.py: Days's low walls that carry a floor of its over a lower one, as `fence ... bodies` lines up to that floor alone"""

import numpy as np
from nm_fit import R4
from kcol import kept
import edge


def floor_at(K, B, x, z):
    k = K[(B[:, 0] <= x) & (B[:, 1] >= x) & (B[:, 2] <= z) & (B[:, 3] >= z)]
    o = []
    for a, b, c in k:
        d = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2])
        if abs(d) < 1e-9:
            continue
        u = ((b[2] - c[2]) * (x - c[0]) + (c[0] - b[0]) * (z - c[2])) / d
        v = ((c[2] - a[2]) * (x - c[0]) + (a[0] - c[0]) * (z - c[2])) / d
        if min(u, v, 1 - u - v) >= -1e-6:
            o.append(u * a[1] + v * b[1] + (1 - u - v) * c[1])
    return o


def risers(room):
    K = kept(room)
    B = np.stack([K[:, :, 0].min(1), K[:, :, 0].max(1), K[:, :, 2].min(1), K[:, :, 2].max(1)], 1)
    S = set()
    o = []
    for a, b, y0, y1 in edge.walls(room):
        if y1 >= (3.7 if room == 0 else 1.5) and not any(
            x0 <= min(a[0], b[0]) and max(a[0], b[0]) <= x1 and z0 <= min(a[1], b[1]) and max(a[1], b[1]) <= z1
            for x0, z0, x1, z1 in edge.PROPS[room]
        ):
            continue  # (edge.py's)
        if room:
            a = np.array(R4(*a))
            b = np.array(R4(*b))
            y0 += 1.30078
            y1 += 1.30078
        L = np.hypot(*(b - a))
        n = np.array((-(b - a)[1], (b - a)[0])) / L
        m = max(1, int(np.ceil(L / 1.2)))
        for i in range(m):
            p, q = a + (b - a) * i / m, a + (b - a) * (i + 1) / m
            T = []
            low = 99
            for t in (0.15, 0.5, 0.85):
                c = p + (q - p) * t
                s = [floor_at(K, B, *(c + n * e)) for e in (0.12, -0.12)]
                h = [max((y for y in v if y < y1 + 0.35), default=-9) for v in s]
                f = [y for v in s for y in v]
                if not f:
                    continue
                T.append(max(h))
                low = min(low, min(f))
            if not T or min(T) - low < 0.3 or min(T) - y0 < 0.2:
                continue
            k = tuple(sorted((tuple(p.round(2)), tuple(q.round(2)))))
            if k in S:
                continue
            S.add(k)
            o.append("fence %.2f %.2f %.2f %.2f %.2f %.2f bodies" % (y0, min(T) - 0.02, *p, *q))
    return o
