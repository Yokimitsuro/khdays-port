"""stonefit.py: each of Days's tombstones of room 5 as KH1's stone of the same kind, copied to its place (`stones()`): the kinds told
by Days's picture and height (sheets: stones.py, stones2.py), the side KH1's shows as Days's does told by eye"""

import numpy as np
from raw5 import K1
from lib import data, load
from stones import clusters
from stones2 import broad

D = load(data("nm5/d5.txt"))
KP = K1["P"]
KT = K1["tex"]
KC = [c for c in clusters(K1, np.isin(KT, [3, 4, 8, 27, 36])) if KP[c].reshape(-1, 3)[:, 0].max() < 34]
KC.sort(key=lambda c: KP[c].reshape(-1, 3).mean(0)[2])
KIND = {
    (16, 1.18): (24, -1),
    (15, 2.13): (1, 1),
    (15, 1.54): (8, 1),
    (8, 1.06): (3, 1),
    (24, 2.13): (18, 1),
    (21, 1.90): (13, 1),
    (23, 1.42): (10, 1),
    (23, 1.66): (34, 1),
    (21, 0.95): (23, 1),
    (16, 1.54): (22, 1),
    (18, 1.66): (17, -1),
    (18, 2.6): (26, 1),
}


def stones():
    o = []
    for t in (8, 15, 16, 18, 21, 23, 24):
        for c in clusters(D, D["tex"] == t, 0.02):
            q = D["P"][c]
            f = q.reshape(-1, 3)
            a, b = f.min(0), f.max(0)
            m = (a + b) / 2
            a[1] = max(a[1], -0.01)
            h = b[1] - a[1]  # Days's tall coffins go down through the ground
            if m[0] < -8:
                continue
            k = (
                min((k for k in KIND if k[0] == t), key=lambda k: abs(k[1] - h))
                if (t, round(h, 1)) != (24, 1.2)
                else (24, 1.18)
            )
            j, side = KIND[k] if k in KIND else ((12, 1) if len(c) > 10 else (15, 1))
            n = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])
            n = n[np.argmax(np.linalg.norm(n, axis=1))][[0, 2]]
            n /= np.linalg.norm(n)
            kq = KP[KC[j]].reshape(-1, 3)
            ka, kb = kq.min(0), kq.max(0)
            _, nk = broad(kq)
            nk = nk * side
            turn = np.degrees(np.arctan2(n[1], n[0]) - np.arctan2(nk[1], nk[0]))
            o.append(
                dict(
                    at=(m[0], a[1], m[2]),
                    h=h,
                    k=j,
                    s=h / (kb[1] - ka[1]),
                    turn=(turn + 180) % 360 - 180,
                    foot=((ka[0] + kb[0]) / 2, ka[1], (ka[2] + kb[2]) / 2),
                    box=(ka, kb),
                    tex=sorted(set(KT[KC[j]].tolist())),
                    t=t,
                )
            )
    return o
