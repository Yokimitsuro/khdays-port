"""things.py: every loose thing of KH1's yards and of Days's rooms, numbered (kthings(), dthings(n)); contact sheets when run"""

import pickle
import numpy as np
import os
from lib import data, load
from raw5 import K1, COMP
from comps5 import clumps

P, T = K1["P"], K1["tex"]
BX = {
    c: (
        P[COMP == c].reshape(-1, 3).min(0),
        P[COMP == c].reshape(-1, 3).max(0),
        set(T[COMP == c].tolist()),
        int((COMP == c).sum()),
        set(K1["grp"][COMP == c].tolist()),
    )
    for c in np.unique(COMP)
}


def group(ids, lo, hi, gap, block=None):
    par = list(range(len(ids)))

    def f(a):
        while par[a] != a:
            a = par[a]
        return a

    for i in range(len(ids)):
        for j in np.where(((lo[i] - gap <= hi) & (lo <= hi[i] + gap)).all(1))[0]:
            if j > i and (block is None or not block(ids[i], ids[j])):
                par[f(j)] = f(i)
    G = {}
    [G.setdefault(f(i), []).append(ids[i]) for i in range(len(ids))]
    return list(G.values())


FLAT = {1, 7, 10}  # ground, far


def loose(c):
    a, b, t, n, g = BX[c]
    e = b - a
    return (
        not (t & FLAT and max(e[0], e[2]) > 1.2)
        and not (t & {22})
        and max(e[0], e[2]) < 8.5
        and not (t == {2} and max(e[0], e[2]) > 5.5)
        and not (t & {41} and a[1] > 4.4)
    )


def kthings(gap=0.03):
    f = data("nmx/kthings.pkl")
    if os.path.exists(f):
        return pickle.load(open(f, "rb"))
    ids = [c for c in BX if loose(c)]
    lo = np.array([BX[c][0] for c in ids])
    hi = np.array([BX[c][1] for c in ids])
    G = group(ids, lo, hi, gap)
    o = []
    for g in G:
        q = P[np.isin(COMP, g)].reshape(-1, 3)
        o.append(
            dict(
                ids=g,
                lo=q.min(0),
                hi=q.max(0),
                tex=sorted(set().union(*(BX[c][2] for c in g))),
                n=sum(BX[c][3] for c in g),
                grp=sorted(set().union(*(BX[c][4] for c in g))),
            )
        )
    o.sort(key=lambda r: (r["grp"][0], (r["lo"] + r["hi"])[2] // 4, (r["lo"] + r["hi"])[0]))
    pickle.dump(o, open(f, "wb"))
    return o


def dthings(n, gap=0.03):
    D = load(data("nmx/d%s.txt" % n))
    nm = np.array([k.split("#")[-1] for k in D["key"]])
    l = clumps(D, False)
    ids = []
    B = {}
    for c in np.unique(l):
        m = l == c
        q = D["P"][m].reshape(-1, 3)
        e = q.max(0) - q.min(0)
        s = set(nm[m])
        if (
            s
            <= {
                "jimen00",
                "kumo",
                "moon",
                "nm06_027",
                "nm06_038",
                "nm06_039",
                "nm04_000",
                "nm04_014",
                "nm04_015",
                "nm04_007",
                "nm04_008",
            }
            or max(e[0], e[2]) > 9
        ):
            continue
        B[c] = (q.min(0), q.max(0), s, int(m.sum()))
        ids.append(c)
    G = group(ids, np.array([B[c][0] for c in ids]), np.array([B[c][1] for c in ids]), gap)
    o = []
    for g in G:
        m = np.isin(l, g)
        q = D["P"][m].reshape(-1, 3)
        o.append(dict(f=np.where(m)[0], lo=q.min(0), hi=q.max(0), tex=sorted(set(nm[m])), n=int(m.sum())))
    o.sort(key=lambda r: ((r["lo"] + r["hi"])[2] // 4, (r["lo"] + r["hi"])[0]))
    return o, D
