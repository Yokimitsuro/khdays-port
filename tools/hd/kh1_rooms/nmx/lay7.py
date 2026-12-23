"""lay7.py: where KH1's nm00_02 plan goes in Days's room 7 (WARP): the river's side as it is, the yard east of it drawn out to twice its width"""

import numpy as np
from kit import A, Warp, line_pairs
from things import P, T

o = lambda x, z: (x + 19.15, z - 0.7)
L = [
    (
        [(-38.29, -10.76), (-38.32, -6.05), (-38.8, -3.56), (-38.97, -1.0)],
        [(-18.66, -11.4), (-18.67, -7.27), (-19.29, -3.03), (-19.38, -1.7)],
    ),
    (
        [(-38.7, 3.65), (-38.9, 6.32), (-38.72, 9.15), (-38.8, 12.36), (-38.2, 17.72), (-38.25, 19.8)],
        [(-19.39, 2.98), (-19.44, 8.48), (-18.95, 19.1)],
    ),
    (
        [(-27.93, -10.29), (-24.16, -10.46), (-22.62, -10.32), (-19.62, -8.95), (-16.7, -8.98)],
        [(-8.79, -10.8), (-4.99, -10.5), (-2.09, -10.45), (4.2, -10.1), (11.6, -9.66)],
    ),
    (
        [(-28.11, 19.79), (-24.1, 19.69), (-20.73, 19.21), (-17.98, 19.3), (-16.9, 19.2)],
        [(-9.13, 19.08), (-4.87, 19.04), (11.4, 18.15)],
    ),
    ([(-16.0, -5.36), (-15.69, -1.13)], [(12.72, -5.4), (12.78, -1.6)]),
    ([(-15.69, -1.13), (-14.72, 1.29)], [(12.78, -1.6), (12.8, 0.6)]),
    (
        [
            (-14.72, 1.29),
            (-14.92, 2.87),
            (-14.89, 6.18),
            (-15.12, 8.45),
            (-15.35, 10.86),
            (-15.91, 13.15),
            (-16.14, 14.78),
            (-16.6, 18.6),
        ],
        [(12.8, 0.6), (12.83, 6.59), (11.45, 18.1)],
    ),
    (
        [(-28.3, -9.0), (-28.3, 0), (-28.3, 9), (-28.3, 18.5)],
        [(-9.15, -9.7), (-9.15, -0.7), (-9.15, 8.3), (-9.15, 17.8)],
    ),
]  # the river's east bank
PT = (
    [((-15.6, -9.2), (12.9, -9.45)), ((-38.79, 1.4), (-19.42, 0.7))]
    + [((x, z), o(x, z)) for x in (-37.2, -34, -31) for z in (-10.5, -6, -1, 1.4, 4, 9, 14, 19.6)]
    + [((x, z), o(x, z)) for x in (-27.2, -26.3, -25.4) for z in (-2.2, -0.6, 1.2, 3, 4.6)]
)
# the river's seven ledges: Days's boxes (x0 z0 x1 z1, their top), the way the river is, KH1's own (its box), where the bank is at that top
LEDGES = [
    ((-15.95, -4.44, -14.68, -2.37), -4.14, 1, (-35.4, -1.03, -3.82, -33.97, -0.49, -1.63), -16.09),
    ((-13.04, -7.39, -11.92, -5.32), -5.10, -1, (-31.89, -2.02, -6.76, -30.66, -1.47, -4.57), -11.49),
    ((-15.57, 16.21, -14.14, 18.86), -6.05, 1, (-34.72, -3.04, 16.78, -33.44, -2.49, 18.97), -15.34),
    ((-16.58, 8.72, -15.1, 10.77), -2.84, 1, (-36.27, 0.26, 9.28, -34.78, 0.77, 11.47), -16.63),
    ((-11.92, 7.11, -10.56, 9.16), -3.27, -1, (-30.96, -0.18, 7.72, -29.53, 0.37, 9.91), -10.43),
    ((-17.56, -11.22, -16.45, -9.17), -1.86, 1, (-37.33, 1.26, -10.55, -35.92, 1.66, -8.43), -17.74),
    ((-13.12, -0.36, -11.74, 1.78), -5.94, -1, (-31.98, -3.02, 0.34, -30.94, -2.48, 2.53), -11.73),
]


def ledge_plan(b, top, way, k, back):
    """a ledge is a slab (picture 11) on a block of the ground's own (1) that comes out of the bank. KH1's river edge x, level top's back x, its two ends z, the
    block's foot x and y in the bank, the level's height, the block's faces; then Days's edge, back, ends"""
    k = A(k)
    m = (T == 11) & ((P >= k[:3] - 0.02) & (P <= k[3:] + 0.02)).all((1, 2))
    q = P[m]
    n = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])
    u = np.abs(n[:, 1]) / np.linalg.norm(n, axis=1)
    v = q[u > 0.99].reshape(-1, 3)
    y = float(np.median(v[:, 1]))
    a = q.reshape(-1, 3)
    lip = a[np.abs(a[:, 1] - (y - 0.064)) < 0.02][:, 0]
    f = (
        (T == 1)
        & (P[..., 0].min(1) > k[0] - 0.02)
        & (P[..., 0].max(1) < k[3] + 0.02)
        & (P[..., 2].min(1) > k[2] - 0.02)
        & (P[..., 2].max(1) < k[5] + 0.02)
        & (P[..., 1].max(1) < y + 0.05)
        & (P[..., 1].min(1) > y - 1.2)
    )
    g = P[f].reshape(-1, 3)
    kb = v[:, 0].min() if way > 0 else v[:, 0].max()
    d = g[g[:, 1] < g[:, 1].min() + 0.06]
    foot = d[np.abs(d[:, 0] - kb).argmin()]
    w = (b[3] - b[1]) / (k[5] - k[2])
    return (
        lip.max() if way > 0 else lip.min(),
        v[:, 0].min() if way > 0 else v[:, 0].max(),
        v[:, 2].min(),
        v[:, 2].max(),
        foot[0],
        foot[1],
        y,
        f,
    ), (b[2] if way > 0 else b[0], back, b[1] + (v[:, 2].min() - k[2]) * w, b[3] - (k[5] - v[:, 2].max()) * w)


UNDER_ = {
    3: 0.16,
    4: 0.16,
    5: 0.215,
}  # (where Days's bank is a hand under the slab: nearer the back its edge stood over it, a hole between them)


def ledge_pairs(l):  # (the hole KH1's bank has there: its upper side a hand before the slab's back, under it)
    (kr, kb, k0, k1, kx, _, _, _), (dr, db, d0, d1) = ledge_plan(*l)
    dx = dr + (kx - kr) * (db - dr) / (kb - kr)
    db += UNDER_.get(LEDGES.index(l), 0.09) * l[2]
    d0 += 0.03
    d1 -= 0.03
    return [
        ((a, z), (e, g))
        for a, e in ((kb, db), (kx, dx))[: 2 if abs(kx - kb) > 0.15 else 1]
        for z, g in ((k0, d0), (k1, d1))
    ]


PT = [
    q
    for q in PT
    if not any(k[0] - 0.5 < q[0][0] < k[3] + 0.5 and k[2] - 0.5 < q[0][1] < k[5] + 0.5 for _, _, _, k, _ in LEDGES)
] + [q for l in LEDGES for q in ledge_pairs(l)]
FAR = [(x, z) for x in (-150, -75, 0, 75, 150) for z in (-150, -75, 0, 75, 150) if max(abs(x), abs(z)) > 70]
Warp.fixed = 1.0
WARP = Warp([q for k, d in L for q in line_pairs(k, d)] + PT, FAR)
Warp.fixed = None
