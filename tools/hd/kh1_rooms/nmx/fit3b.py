"""fit3b.py: room 3's big things at KH1's size: the best turn against no turn at all, KH1's surface onto Days's and back"""

import numpy as np
import pickle
from kit import A, turned
from raw5 import COMP
from things import P, dthings, kthings
from scipy.spatial import cKDTree
from icp import samples
from concurrent.futures import ProcessPoolExecutor as PP
from scipy.optimize import minimize

D_, dd = dthings("3")
N = np.array([str(x).split("#")[-1] for x in dd["key"]], dtype=object)
K_ = kthings()
P3 = dd["P"]
n6 = lambda *t: ["nm06_%03d" % i for i in t]


def days(i, tex=None, box=None):
    f = np.concatenate([np.array(D_[j]["f"]) for j in (i if isinstance(i, tuple) else (i,))])
    f = f if tex is None else f[np.isin(N[f], tex)]
    if box:
        c = P3[f].mean(1)
        f = f[(c[:, 0] > box[0]) & (c[:, 2] > box[1]) & (c[:, 0] < box[2]) & (c[:, 2] < box[3])]
    return P3[f]


JOBS = dict(
    coffin=([61, 69, 80, 101, 109, 116, 128], 21, n6(5, 23, 24, 25, 26)),
    chimney=([193], 6, n6(28)),
    handtomb=([184, 185, 191, 194, 210, 226], 6, n6(5, 21, 22)),
    monster=([369, 375, 378, 380, 382, 421], 10, None),
    handhut=(K_[129]["ids"][:-1], 20, None),
    dome=([439], 35, n6(13)),
    steps=([422], 35, n6(5)),
    dometree=([436, 465, 474, 485], 35, n6(11, 12)),
    skel=([155], 33, None),
    pointed=([117], 51, None),
    pointree=([108, 125, 126, 127, 130, 131], 46, n6(11, 12)),
    tiger=(K_[174]["ids"], 60, None),
    casket=([345], 64, None),
    roof=([420], 47, n6(17, 16)),
    hutbody=([424], 47, n6(15)),
    huttree=([462, 477, 479, 480], 47, n6(11, 12)),
    wall13=([440], 13, n6(28)),
    wall56=([161], 56, n6(28)),
    thorn=([], 28, None),
)


def fit_(KQ, DQ, t0, s=1.0):
    k = samples(KQ, 1200)
    d = samples(DQ, 1200)
    lo, hi = KQ.reshape(-1, 3).min(0), KQ.reshape(-1, 3).max(0)
    f = A(((lo[0] + hi[0]) / 2, lo[1], (lo[2] + hi[2]) / 2))
    D = cKDTree(d)

    def err(v, cap=0.5):
        q = turned((k - f) * s, v[0] * 20) + A(v[1:4])
        return np.minimum(D.query(q)[0], cap).mean() + np.minimum(cKDTree(q).query(d)[0], cap).mean()

    a, b = DQ.reshape(-1, 3).min(0), DQ.reshape(-1, 3).max(0)
    m = A(((a[0] + b[0]) / 2, b[1] - (hi - lo)[1] * s, (a[2] + b[2]) / 2))
    r = minimize(
        err,
        [t0 / 20, *m],
        method="Nelder-Mead",
        options=dict(
            maxiter=220,
            initial_simplex=A(
                [[t0 / 20, *m]]
                + [
                    [
                        t0 / 20 + (0.35 if i == 0 else 0),
                        m[0] + (0.35 if i == 1 else 0),
                        m[1] + (0.15 if i == 2 else 0),
                        m[2] + (0.35 if i == 3 else 0),
                    ]
                    for i in range(4)
                ]
            ),
        ),
    )
    return r.fun, (r.x[0] * 20 + 180) % 360 - 180, r.x[1:4], f


def one(n):
    ids, i, t = JOBS[n]
    q = days(i, t)
    if not len(q) or not ids:
        return n, None, "%s: none" % n
    KQ = P[np.isin(COMP, ids)]
    R = sorted((fit_(KQ, q, t0) for t0 in range(0, 360, 30)), key=lambda r: r[0])
    z = min((r for r in R if abs(r[1]) < 8), default=(9, 0, A((0, 0, 0)), 0), key=lambda r: r[0])
    return (
        n,
        R[0],
        "%-9s best turn %.1f err %.3f to %s | next %.1f %.3f | near none: %.1f %.3f to %s off %s"
        % (
            n,
            R[0][1],
            R[0][0],
            R[0][2].round(2),
            R[1][1],
            R[1][0],
            z[1],
            z[0],
            z[2].round(2),
            (z[2] - z[3]).round(2) if z[0] < 9 else "",
        ),
    )


if __name__ == "__main__":
    with PP(8) as p:
        R = list(p.map(one, JOBS))
    for n, r, t in R:
        print(t)
    pickle.dump({n: r for n, r, t in R if r}, open("fit3b.pkl", "wb"))
