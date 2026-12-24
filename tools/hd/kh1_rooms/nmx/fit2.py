import numpy as np
import pickle
from things import BX, P, dthings, kthings
from raw5 import COMP
from icp import icp
from concurrent.futures import ProcessPoolExecutor as PP

D_, dd = dthings("2")
N = np.array([str(x).split("#")[-1] for x in dd["key"]], dtype=object)
K_ = kthings()
P2 = dd["P"]
kq = lambda ids: P[np.isin(COMP, ids)]


def days(i, tex=None, box=None):
    f = np.array(D_[i]["f"])
    m = np.ones(len(f), bool) if tex is None else np.isin(N[f], tex)
    f = f[m]
    if box:
        c = P2[f].mean(1)
        f = f[(c[:, 0] > box[0]) & (c[:, 2] > box[1]) & (c[:, 0] < box[2]) & (c[:, 2] < box[3])]
    return P2[f]


import collections

print(collections.Counter(N[np.array(D_[1]["f"])]))
print(collections.Counter(N[np.array(D_[21]["f"])]), collections.Counter(N[np.array(D_[19]["f"])]))
print("K140", [(int(c), sorted(BX[c][2]), BX[c][3]) for c in K_[140]["ids"]])
JOBS = dict(
    cat=(K_[140]["ids"], 1, ["ndorr00", "ndorr01"]),
    hut=(K_[176]["ids"], 19, None),
    wall9=([658], 9, None),
    wall11=([720], 11, None),
    slabs=([588, 589, 602], 20, None),
    zig=([576], 27, None),
    tomb=([705], 26, None),
    coffin=(K_[195]["ids"], 7, None),
    q12=(K_[151]["ids"], 12, None),
    pillar=([533], 1, ["kabe01", "hasira00"]),
    p1=([592], 1, ["isi"]),
    tree=([616], 21, None),
)


def one(n):
    ids, i, t = JOBS[n]
    q = days(i, t)
    if n == "p1":
        q = days(i, t, (-3, -16, -1.0, -14))
    if not len(q):
        return n, None
    return n, icp(kq(ids), q, verbose=n)


if __name__ == "__main__":
    with PP(6) as p:
        R = dict(p.map(one, JOBS))
    pickle.dump(R, open("fit2.pkl", "wb"))
