"""wallfill.py: KH1's south wall closed where its leaning arch stood (Days's is one wall behind gate 9's hut): brick, bars and two cap
stones between the wall's own ends, KH1's pictures carried on from the one end to the other; the ends' places read off the room without the arch"""

from kit import boxof, hide, move
from strip5 import Geo
import raw5
from scipy.spatial import cKDTree

ARCH = [592, 614, 631, 598, 596, 606]  # the arch's slabs, its grating, its low walls
# (x, y, u, v): the west end down, the east end down; z front and back at both
FW = [
    (7.37, 2.79, 8.10, 0.59, 0),
    (6.44, 1.37, 7.96, 0.5, 0.258),
    (6.44, 0.63, 7.96, 0.5, 0.395),
    (6.44, -0.12, 7.96, 0.5, 0.527),
    (6.44, -2.7, 7.96, 0.5, 0.99),
]
FE = [
    (8.61, 2.79, 8.21, 0.871, 0),
    (8.62, 2.72, 8.22, 0.872, 0.015),
    (8.99, 1.04, 8.27, 0.901, 0.34),
    (9.06, 0.73, 8.27, 0.906, 0.398),
    (9.28, 0.67, 8.26, 0.942, 0.409),
    (9.64, 0.58, 8.23, 1, 0.426),
    (9.68, -0.58, 8.23, 1, 0.613),
    (9.68, -2.7, 8.23, 1, 0.99),
]
BW = [
    (7.38, 2.79, 8.50, 0.59, 0),
    (6.59, 1.55, 8.39, 0.513, 0.223),
    (6.45, 1.33, 8.37, 0.5, 0.262),
    (6.45, -2.7, 8.37, 0.5, 0.99),
]
BE = [
    (8.61, 2.79, 8.61, 0.871, 0),
    (8.87, 1.78, 8.65, 0.895, 0.2),
    (9.13, 0.72, 8.64, 0.918, 0.398),
    (9.65, 0.59, 8.61, 1, 0.426),
    (9.76, -2.7, 8.62, 1, 0.98),
]


def lines(dump="ar1.txt"):
    D = raw5.read(dump)
    g = Geo()
    L = {}
    for t in (2, 43):
        m = D["tex"] == t
        p = D["P"][m].reshape(-1, 3)
        c = D["C"][m][..., :3].reshape(-1, 3)
        k = (abs(p[:, 0] - 8) < 4.5) & (abs(p[:, 2] - 8.4) < 1.2)
        L[t] = (cKDTree(p[k]), c[k])

    def lit(t, p, n=8):
        d, i = L[t][0].query(p, k=n)
        w = 1 / (d + 0.08) ** 2
        return (L[t][1][i] * w[:, None]).sum(0) / w.sum()

    def strip(W, E, n):
        """two chains, top to bottom, filled between: the next point down of the higher one"""
        i = j = 0
        while i < len(W) - 1 or j < len(E) - 1:
            if j == len(E) - 1 or i < len(W) - 1 and W[i + 1][1] >= E[j + 1][1]:
                t = (W[i], W[i + 1], E[j])
                i += 1
            else:
                t = (W[i], E[j + 1], E[j])
                j += 1
            g.face((2, None), [q[:3] for q in t], [q[3:] for q in t], [lit(2, q[:3]) for q in t], n)

    strip(FW, FE, (0, 0, -1))
    strip(BW, BE, (0, 0, 1))
    top = [FW[0], FE[0], BE[0], BW[0]]
    g.face(
        (2, None),
        [q[:3] for q in top],
        [(0.59, 0), (0.871, 0), (0.871, 0.075), (0.59, 0.075)],
        [lit(2, q[:3]) for q in top],
        (0, 1, 0),
    )
    bars = [
        (7.55, 5.08, 8.33, 0, 0.016),
        (8.23, 5.17, 8.45, 0.215, 0.008),
        (8.36, 2.53, 8.48, 0.238, 1),
        (7.51, 2.43, 8.32, 0, 1.008),
    ]
    for n in ((0, 0, -1), (0, 0, 1)):
        g.face((43, None), [q[:3] for q in bars], [q[3:] for q in bars], [lit(43, q[:3], 3) for q in bars], n)
    o = (
        ["# the wall closed where KH1's leaning arch stands: Days's is one wall behind the hut"]
        + hide(ARCH)
        + g.lines()
    )
    a, b = boxof([591])
    foot_ = ((a[0] + b[0]) / 2, a[1], (a[2] + b[2]) / 2)
    s = 0.93 / (b[0] - a[0])
    for x, z in ((7.28, 8.31), (8.15, 8.40)):
        o += move([591], foot_, (x, 2.76, z), 0, (s, 1.03, 0.9), copy=True)
    return o
