"""fence10.py: the pumpkin fence on the terrace (KH1's picture 10, piece 22996): KH1 lays one whole picture a flat panel,
1.5-2.1 wide; bent with the ground its panels stretched to 1.6 times, its west end most. Laid here instead: flat panels
of KH1's own mean width along its drawn line, one whole picture each, its foot on the paving."""

import numpy as np
from nm_fit import KP
from nm_fit import KT
from nm_fit import raw

KU = raw["U"]
from court import COL

PIECE = 22996
LINE = [
    (-7.67, -12.06),
    (-6.91, -12.96),
    (-5.70, -13.80),
    (-5.16, -14.24),
    (-3.39, -16.03),
    (-2.11, -17.19),
    (-1.44, -17.83),
    (0.28, -19.42),
    (1.93, -20.18),
    (4.62, -20.51),
    (6.92, -20.10),
    (9.24, -20.27),
]
# its foot on the drawn paving at LINE's points (-84901, measured from the dump 2026-12-20, less 0.01): the bent
# fence's foot was KH1's ground under it, 0.1-0.32 down, its picture's foot bar and lower pumpkins buried
FOOT = [3.001, 2.983, 2.956, 2.943, 2.895, 2.862, 2.844, 2.799, 2.764, 2.652, 2.569, 2.476]


def kh1():
    """KH1's fence: the metres a picture along its top edges, its height, its corners' light (top, foot)"""
    m = np.where(KT == 10)[0]
    P = KP[m].reshape(-1, 3)
    C = COL[m].reshape(-1, COL.shape[-1])[:, :3]
    top, foot = P[:, 1] > 5, P[:, 1] < 5
    T = KP[m]
    U = KU[m]
    run = pic = 0.0  # (each triangle's top edges: their length and the picture they span)
    for p, u in zip(T, U):
        for a, b in ((0, 1), (1, 2), (2, 0)):
            if p[a, 1] > 7 and p[b, 1] > 7 and np.hypot(*(p[a] - p[b])[[0, 2]]) > 0.3:
                run += np.hypot(*(p[a] - p[b])[[0, 2]])
                pic += abs(u[a, 0] - u[b, 0])
    w = run / pic
    return w, P[top][:, 1].mean() - P[foot][:, 1].mean(), C[top].mean(0), C[foot].mean(0)


def panels():
    """the panels' corners (x, z, foot y): KH1's picture width (1.67) into LINE's length (20.05) is 12, so 12 flat
    panels, their corners on LINE at even steps along it (each 1.65-1.67 across, within 0.13 of LINE's bends)"""
    w = kh1()[0]
    L = np.array(LINE)
    S = np.r_[0, np.cumsum(np.hypot(*np.diff(L, axis=0).T))]
    at = np.linspace(0, S[-1], int(round(S[-1] / w)) + 1)
    return [(np.interp(a, S, L[:, 0]), np.interp(a, S, L[:, 1]), np.interp(a, S, FOOT)) for a in at]


def faces(out):
    """the fence into gen.py's `out` (add_face lines), both ways round, as KH1 lays it: one whole picture a flat panel
    (u 0..1), the panels' corners its posts. Run on along LINE, the pictures folded round its bends and were cut
    through their pumpkins there, which looked jumbled in the game (the user, rounds 2-6); its foot on the paving"""
    w, h, ct, cf = kh1()
    P = panels()
    for (ax, az, ya), (bx, bz, yb) in zip(P, P[1:]):
        q = [(ax, ya + h, az), (bx, yb + h, bz), (bx, yb, bz), (ax, ya, az)]
        uv = [(0, 0), (1, 0), (1, 0.998), (0, 0.998)]
        c = [ct, ct, cf, cf]
        V = [(*p_, *t, *k) for p_, t, k in zip(q, uv, c)]
        for tri in ((V[0], V[1], V[2]), (V[0], V[2], V[3]), (V[0], V[2], V[1]), (V[0], V[3], V[2])):
            out[10].append(tri)
    return len(P) - 1, w


def collision():
    """gen.py's fence lines along the panels (bodies alone): from under the court to 50, as the user asked (2026-12-21:
    a jump from the court reached 7.70 over its old 7.47 top and dropped into the strip before the ledge); and the strip's
    two ends shut from the panels' end posts to the ledge's face (gen.py's ledge wall)"""
    p = panels()
    ends = [
        "fence -1 50 %.3f %.3f %.3f %.3f bodies" % (*p[0][:2], -7.291, -11.994),
        "fence -1 50 %.3f %.3f %.3f %.3f bodies" % (*p[-1][:2], 9.240, -19.589),
    ]
    return "\n".join(
        [
            "fence -1 50 " + " ".join("%.3f %.3f" % (x, z) for x, z, _ in p) + " bodies",
            "fence 2.3 7.4 " + " ".join("%.3f %.3f" % (x, z) for x, z, _ in p) + " attacks",
        ]
        + ends
    )
