"""raw5.py: KH1's nm00_02 as it is (k0.txt: its map in Days's units, y up), its corners, pictures, colours and pieces"""

import numpy as np
from lib import data
from comps5 import clumps


def read(f, shown=True):
    P = []
    U = []
    C = []
    T = []
    G = []
    A = []
    K = []
    for l in open(f):
        w = l.split()
        if len(w) < 32 or (shown and w[3] != "1"):
            continue
        c = np.array(w[5:20], float).reshape(3, 5)
        P.append(c[:, :3])
        U.append(c[:, 3:] / 16384)
        C.append(np.array(w[20:32], float).reshape(3, 4))
        T.append(int(w[1]))
        G.append(int(w[2]))
        A.append(int(w[4]))
        K.append(w[0])
    return dict(
        P=np.array(P),
        U=np.array(U),
        C=np.array(C),
        tex=np.array(T),
        grp=np.array(G),
        alpha=np.array(A),
        key=np.array(K),
    )


K1 = read(data("nm5/k0.txt"))
K1 = {k: v[K1["grp"] >= 0] for k, v in K1.items()}
COMP = clumps(K1, False)


def normals(P):
    n = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0])
    L = np.linalg.norm(n, axis=1)
    return n / np.maximum(L, 1e-9)[:, None], L / 2


NRM, AREA = normals(K1["P"])
