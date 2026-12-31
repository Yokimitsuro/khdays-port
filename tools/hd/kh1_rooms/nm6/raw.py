"""raw.py: KH1's nm00_05 (group 0) with colours, in Days's units at the lower level (S x + T0; the upper level UP lower)"""

import numpy as np
from lib import data


def read(f):
    P = []
    U = []
    C = []
    T = []
    A = []
    G = []
    for l in open(f):
        w = l.split()
        if len(w) < 32 or int(w[2]) < 0:
            continue
        c = np.array(w[5:20], float).reshape(3, 5)
        P.append(c[:, :3])
        U.append(c[:, 3:] / 16384)
        C.append(np.array(w[20:32], float).reshape(3, 4))
        T.append(int(w[1]))
        A.append(int(w[4]))
        G.append(int(w[2]))
    return tuple(np.array(x) for x in (P, U, C, T, A, G))


s = 1.1064
T0 = np.array((-38.03, 28.876, -40.57))
kP, kU, kC, kT, kA, kG = read(data("nm6/k0.txt"))
g0 = kG == 0
kP, kU, kC, kT, kA, kG = (v[g0] for v in (kP, kU, kC, kT, kA, kG))
