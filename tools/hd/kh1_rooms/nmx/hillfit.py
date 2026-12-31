"""hillfit.py: KH1's hill with its curl (kg.txt, groups 2 and 3) as one piece on Days's (d1.txt): a turn, a scale (one, or one an axis) and a
place, by the outlines seen from round it; writes hill.npz (M 3x3, t)"""

import numpy as np
from kit import A
from lib import load
from PIL import Image, ImageDraw
from scipy.optimize import minimize


def tris(f, g, c, r, tex):
    D = load(f)
    P = D["P"]
    G = np.asarray(D["grp"])
    m = P.mean(1)
    k = (np.hypot(m[:, 0] - c[0], m[:, 2] - c[1]) < r) & (
        np.linalg.norm(np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]), axis=1) > 1e-6
    )
    if tex is not None:
        k &= np.asarray(D["tex"]) == tex
    if g:
        k &= np.isin(G, g)
    return P[k], np.asarray(D["key"])[k]


O, _ = tris("kg.txt", [2, 3], (1.5, 3.7), 10.5, 1)
D, dk = tris("d1.txt", None, (-0.5, -8.05), 8.5, None)
D = D[np.array([("nm02_0" in k or "nm_02" in k) for k in dk])]
C = A([-0.5, 6, -8.05])
AZ = np.radians(np.arange(0, 180, 15))
PX = 14


def masks(P):
    o = []
    for a in AZ:
        u = (P[..., 0] - C[0]) * np.cos(a) + (P[..., 2] - C[2]) * np.sin(a)
        im = Image.new("1", (int(18 * PX), int(5.5 * PX)))
        d = ImageDraw.Draw(im)
        X = (u + 9) * PX
        Y_ = (9.6 - P[..., 1]) * PX
        for x, y in zip(X, Y_):
            if y.min() < 5 * PX:
                d.polygon([(x[i], y[i]) for i in range(3)], fill=1)
        o.append(np.asarray(im)[: int(5 * PX)])
    return np.stack(o)


def xf(v, P, mode):
    if mode == 1:
        th, s, tx, ty, tz = v
        sc = (s, s, s)
    else:
        th, a, b, c, tx, ty, tz = v
        sc = (a, b, c)
    c, s = np.cos(th), np.sin(th)
    R = A([[c, 0, s], [0, 1, 0], [-s, 0, c]])
    M = R @ np.diag(sc)
    o = A([1.5, 8, 3.7])
    t = A([tx, ty, tz]) - M @ o
    return M, t


if __name__ == "__main__":
    print(
        "KH1 hill",
        O.shape,
        O.reshape(-1, 3).min(0),
        O.reshape(-1, 3).max(0),
        "Days",
        D.shape,
        D[D[:, :, 1].max(1) > 5].reshape(-1, 3).min(0),
        D.reshape(-1, 3).max(0),
    )
    MD = masks(D)

    def cost(v, mode):
        M, t = xf(v, O, mode)
        m = masks(O @ M.T + t)
        return (m ^ MD).sum() / (m | MD).sum()

    for mode, v0 in ((1, (0, 0.95, 0.72, 5.3, -8.05)), (3, (0, 0.95, 0.95, 0.95, 0.72, 5.3, -8.05))):
        best = None
        for th in (-0.25, 0, 0.25):
            v = [th, *v0[1:]]
            n = len(v)
            sim = np.array(
                [v] + [[v[j] + (0.12 if j == i else 0) * (1 if j < n - 3 else 3) for j in range(n)] for i in range(n)]
            )
            r = minimize(
                cost, v, (mode,), "Nelder-Mead", options=dict(initial_simplex=sim, maxiter=260, xatol=1e-3, fatol=1e-5)
            )
            if best is None or r.fun < best.fun:
                best = r
        print("scales", mode, "differing part of the outlines %.3f" % best.fun, best.x.round(3).tolist())
        M, t = xf(best.x, O, mode)
        np.savez("hill%d.npz" % mode, M=M, t=t)
