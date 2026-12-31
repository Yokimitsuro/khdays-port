"""rooms.py: what each room's collision needs (rcol.py, wline.py): its dump, Days's member, a loop inside the drawn walls, the floor under it"""

import numpy as np
from kit import A, Floor, days_grounds


def tops(n):
    """boxes (x0 z0 x1 z1) about Days's own tops of its things (its pumpkins, stones, the hill's low wall): the drawn things have their own"""
    o = []
    for l in open("dcn%d.txt" % n):
        v, *nm = l.split("#")
        v = v.split()
        if v[0] != "ground" or nm:
            continue
        t = A(v[2:]).reshape(-1, 3)
        s = np.ptp(t, 0)
        a, b = t.min(0), t.max(0)
        if (
            n == 4
            and max(s[0], s[2]) < 2.6
            and s[1] < 0.01
            and not (-7 < a[0] and b[0] < 3 and -14.5 < a[2] and b[2] < -4)
        ):
            o.append((a[0] - 0.05, a[2] - 0.05, b[0] + 0.05, b[2] + 0.05))
    return o + ([(8.4, 6.8, 9.65, 8.0)] if n == 19 else [(-11.1, 1.4, -7.0, 9.7)] if n == 4 else [])


def fl(f, none=0.0):
    B = tops(int("".join(c for c in f if c.isdigit())))
    F = Floor(
        A(
            [
                t
                for t in days_grounds(f)
                if not any(
                    b[0] <= t[:, 0].min() and t[:, 0].max() <= b[2] and b[1] <= t[:, 2].min() and t[:, 2].max() <= b[3]
                    for b in B
                )
            ]
        )
    )
    return lambda x, z: (lambda y: none if y is None else y)(F.at(x, z, none=None))


ROOMS = {
    "1": dict(
        dump="a1.txt",
        mem=4,
        box=(-19, -24, 23, 10),
        floor=fl("dcn4.txt", -0.3),
        loop=[
            (-14.8, -19.3),
            (17.5, -19.8),
            (19.0, -18),
            (19.2, -9.0),
            (19.6, -6),
            (19.9, 1.6),
            (17.6, 6.4),
            (8.5, 6.4),
            (5.5, 6.4),
            (-14.3, 6.2),
            (-15.3, 3.0),
            (-13.3, -10.2),
            (-14.8, -18.5),
        ],
    ),
    "2": dict(
        dump="a2.txt",
        mem=7,
        box=(-12, -17, 12, 17),
        floor=lambda x, z: 0.0,
        loop=[
            (-9.2, -14.2),
            (9.0, -14.0),
            (9.2, -4.8),
            (8.8, 9.6),
            (8.4, 13.0),
            (6.4, 12.9),
            (-0.7, 13.7),
            (-9.0, 14.2),
            (-9.8, -4.2),
        ],
    ),
    "3": dict(
        dump="t3.txt",
        mem=10,
        box=(-19, -14, 23, 11),
        floor=lambda x, z: 0.05,
        loop=[
            (-15.6, -10.9),
            (-3.9, -11.5),
            (9.2, -11.4),
            (19.4, -11.2),
            (19.5, -7.1),
            (15.6, -0.3),
            (16.4, 7.0),
            (10.6, 8.2),
            (6.9, 7.6),
            (-11.8, 7.6),
            (-15.0, 7.8),
            (-16.4, 5.0),
            (-15.8, -7.3),
        ],
    ),
    "7": dict(
        dump="t7.txt",
        mem=19,
        box=(-21, -13, 15, 21),
        floor=fl("dcn19.txt", -0.3),
        loop=[
            (-17.6, -10.2),
            (-14.9, -10.2),
            (-11.9, -10.2),
            (-5, -9.8),
            (11.0, -8.8),
            (11.9, -7.2),
            (11.4, 5.6),
            (10.6, 16.6),
            (9.4, 17.4),
            (-5, 18),
            (-11.9, 18),
            (-14.9, 18),
            (-17.4, 18),
            (-18.1, 10),
            (-18.1, -3),
        ],
        river=1,
        miss=lambda x, z: (-19.6, z) if x < -17.9 else (x, -11.3) if z < 0 else (x, 19.3),
    ),
}
