"""icp.py: lay a thing of KH1's on Days's one by their surfaces: turn, even size and place with the least mean distance between them"""

import numpy as np
from kit import A, turned
from scipy.spatial import cKDTree


def samples(Q, n=1500, seed=1):
    r = np.random.default_rng(seed)
    a = np.linalg.norm(np.cross(Q[:, 1] - Q[:, 0], Q[:, 2] - Q[:, 0]), axis=1)
    i = r.choice(len(Q), n, p=a / a.sum())
    b = r.dirichlet((1, 1, 1), n)
    return (Q[i] * b[..., None]).sum(1)


def icp(KQ, DQ, s=None, sr=(0.8, 1.3), step=15, near=None, verbose=""):
    """-> dict(turn (plan sense), s, to: where KH1's foot-middle goes, err); near: only turns within so many degrees of this one"""
    k = samples(KQ)
    d = samples(DQ)
    lo, hi = KQ.reshape(-1, 3).min(0), KQ.reshape(-1, 3).max(0)
    f = A(((lo[0] + hi[0]) / 2, lo[1], (lo[2] + hi[2]) / 2))
    a, b = DQ.reshape(-1, 3).min(0), DQ.reshape(-1, 3).max(0)
    s0 = (b[1] - a[1]) / (hi[1] - lo[1]) if s is None else s
    m = A(((a[0] + b[0]) / 2, a[1], (a[2] + b[2]) / 2))
    D = cKDTree(d)
    best = []

    def err(q):
        x = D.query(q)[0]
        y = cKDTree(q).query(d)[0]
        return np.minimum(x, 0.6).mean() + np.minimum(y, 0.6).mean()

    for t in np.arange(0, 360, step):
        if near is not None and abs((t - near + 180) % 360 - 180) > step * 1.5:
            continue
        best.append((err(turned((k - f) * s0, t) + m), t))
    best.sort()
    out = None
    from scipy.optimize import minimize

    for e, t in best[:3]:
        g = lambda v: (
            err(turned((k - f) * v[4], v[0] * 20) + A((v[1], v[2], v[3])))
            + (0 if sr[0] * s0 <= v[4] <= sr[1] * s0 else 1)
        )
        r = minimize(
            g,
            [t / 20, *m, s0],
            method="Nelder-Mead",
            options=dict(
                maxiter=260,
                initial_simplex=A(
                    [[t / 20, *m, s0]]
                    + [
                        [
                            t / 20 + (0.4 if i == 0 else 0),
                            m[0] + (0.3 if i == 1 else 0),
                            m[1] + (0.12 if i == 2 else 0),
                            m[2] + (0.3 if i == 3 else 0),
                            s0 * (1.06 if i == 4 else 1),
                        ]
                        for i in range(5)
                    ]
                ),
            ),
        )
        if out is None or r.fun < out["err"]:
            v = r.x
            out = dict(turn=float((v[0] * 20 + 180) % 360 - 180), s=float(v[4]), to=A(v[1:4]), err=float(r.fun), foot=f)
    print(
        verbose,
        "turn %.1f size x%.3f to %s err %.3f (height would give x%.3f)"
        % (out["turn"], out["s"], out["to"].round(2), out["err"], s0),
    )
    return out
