"""comps5.py <dump> x0 x1 z0 z1 [tex ...]: the drawn clumps (faces of one picture sharing a corner) whose middle lies in that box"""

import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components


def clumps(D, bytex=True):
    P = D["P"]
    q = P.reshape(-1, 3).round(3)
    if bytex:
        q = np.c_[q, np.repeat(D["tex"], 3)]
    _, v = np.unique(q, axis=0, return_inverse=True)
    v = v.reshape(-1, 3)
    n = v.max() + 1
    return connected_components(
        coo_matrix((np.ones(2 * len(v)), (np.r_[v[:, 0], v[:, 1]], np.r_[v[:, 1], v[:, 2]])), (n, n)), directed=False
    )[1][v[:, 0]]
