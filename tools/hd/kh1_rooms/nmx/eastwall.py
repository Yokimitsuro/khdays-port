"""eastwall.py: KH1's and Days's east wall of room 7, cut at places along it: the yard's face by height, the bricks' top, the iron's top"""

import numpy as np
from kit import GRP
from things import P, T
from lib import load


def cross(tri, z):
    o = []
    for t in tri[(tri[..., 2].min(1) < z) & (tri[..., 2].max(1) > z)]:
        p = [
            t[i] + (t[(i + 1) % 3] - t[i]) * (z - t[i][2]) / (t[(i + 1) % 3][2] - t[i][2])
            for i in range(3)
            if (t[i][2] - z) * (t[(i + 1) % 3][2] - z) < 0
        ]
        if len(p) == 2:
            o.append(p)
    return o


def face(seg, y):
    """the yard's side (least x) at a height"""
    x = [a[0] + (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) for a, b in seg if (a[1] - y) * (b[1] - y) < 0]
    return min(x) if x else None


def top(seg):
    return max((max(a[1], b[1]) for a, b in seg), default=None)


_k = (
    (P[..., 0].min(1) > -17.6)
    & (P[..., 0].max(1) < -12.6)
    & (P[..., 2].min(1) > -12)
    & (P[..., 2].max(1) < 22)
    & np.isin(GRP, [0, 1, 2, 3, 5, 6, 7])
)
KB, KI = P[_k & (T == 2)], P[_k & (T == 41)]
_d = load("d7.txt")
_n = np.array([k.split("#")[-1] for k in _d["key"]])
_q = _d["P"]
_m = (_q[..., 0].min(1) > 10.5) & (_q[..., 0].max(1) < 15)
DBR, DI = _q[_m & (_n == "nm04_006")], _q[_m & (_n == "nm04_012")]
