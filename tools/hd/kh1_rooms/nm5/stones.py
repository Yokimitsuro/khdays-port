"""stones.py: clusters of small things (tomb pictures) in KH1's nm00_02 and Days's room 5; sheets of them. clusters(D,tex): label by nearness"""

import numpy as np
from comps5 import clumps


def clusters(D, keep, gap=0.12):
    """whole things: faces of the kept pictures joined by a corner of any picture or by boxes overlapping within gap"""
    i = np.where(keep)[0]
    S = {k: (v[i] if len(v) == len(keep) else v) for k, v in D.items()}
    l = clumps(S, False)
    L = np.unique(l)
    B = np.array([[S["P"][l == q].reshape(-1, 3).min(0), S["P"][l == q].reshape(-1, 3).max(0)] for q in L])
    n = len(L)
    par = list(range(n))

    def f(a):
        while par[a] != a:
            a = par[a]
        return a

    for a in range(n):
        o = np.where(((B[a, 0] - gap <= B[:, 1]) & (B[:, 0] <= B[a, 1] + gap)).all(1))[0]
        for b in o:
            par[f(b)] = f(a)
    out = {}
    for a in range(n):
        out.setdefault(f(a), []).append(L[a])
    return [i[np.isin(l, v)] for v in out.values()]


KT = [3, 4, 8, 27, 36, 37, 40, 41, 43, 9, 18, 23]
