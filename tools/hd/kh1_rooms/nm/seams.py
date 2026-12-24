"""seams.py: house a's brick band (piece 620) tops out at 4.710 while its plaster (piece 1875) begins at 4.65-4.76 a little
out from it; KH1's own slit, which its hidden walls behind closed. Drawn here: a strip from the band's top edge out and
up to the plaster's foot on each of its three sides, both ways round, moved with the house."""

import numpy as np
from heights import lift
from nm_fit import KP
from nm_fit import KT
from nm_fit import comp
from extra import U
from court import COL

BAND, PLASTER = 620, 1875


def strips():
    """the strips in KH1's places: [(tex, [(xyz, uv, rgb) x4])]"""
    n = np.cross(KP[:, 1] - KP[:, 0], KP[:, 2] - KP[:, 0])
    n /= np.linalg.norm(n, axis=1)[:, None] + 1e-12
    up = np.abs(n[:, 1]) < 0.3
    out = []
    band = np.where((comp == BAND) & up)[0]
    plaster = np.where((comp == PLASTER) & up & (KT == 11))[0]
    sides = {}
    for i in band:
        sides.setdefault(tuple(np.round(n[i, [0, 2]], 1)), []).append(i)
    for key, ids in sides.items():
        h = np.array(key) / np.linalg.norm(key)
        V = KP[ids].reshape(-1, 3)
        top = np.unique(V[V[:, 1] > V[:, 1].max() - 1e-3].round(4), axis=0)
        if len(top) < 2:
            continue
        d = top[:, [0, 2]] @ np.array([-h[1], h[0]])
        a, b = top[d.argmin()], top[d.argmax()]
        mine = [j for j in plaster if n[j, [0, 2]] @ h > 0.9]
        if not mine:
            continue
        W = KP[mine].reshape(-1, 3)
        Wu = U[mine].reshape(-1, 2)
        Wc = COL[mine].reshape(-1, COL.shape[-1])[:, :3]
        foot = W[:, 1] < W[:, 1].min() + 0.2
        off = float(np.mean((W[foot][:, [0, 2]] - a[[0, 2]]) @ h))
        y1 = W[foot][:, 1].max() + 0.02

        def at(p):  # the plaster's foot corner nearest p, for its picture and light
            k = np.argmin(np.hypot(*(W[foot][:, [0, 2]] - p[[0, 2]]).T))
            return Wu[foot][k], Wc[foot][k]

        q = [a - [0, 0.01, 0], b - [0, 0.01, 0], b + [h[0] * off, 0, h[1] * off], a + [h[0] * off, 0, h[1] * off]]
        q[2][1] = q[3][1] = y1
        out.append((11, [(p, *at(p)) for p in q]))
    return out


def faces(out, things_list, put, L):
    """the strips moved as house a is, into gen.py's `out` (add_face lines), both ways round"""
    from things import apply

    t = next(x for x in things_list if BAND in x[1])
    name, ids, frm, to, turn, s = t
    y = to[1] if to[1] is not None else lift(put, L, t)
    for tex, Q in strips():
        P = apply(np.array([p for p, _, _ in Q], float), frm, (to[0], y, to[2]), turn, s)
        V = [(*p, *uv, *c) for p, (_, uv, c) in zip(P, Q)]
        for tri in ((V[0], V[1], V[2]), (V[0], V[2], V[3]), (V[0], V[2], V[1]), (V[0], V[3], V[2])):
            out[tex].append(tri)
