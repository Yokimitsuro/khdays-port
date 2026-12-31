"""props.py: KH1's nm00_05 and Days's nm_05 as pieces (connected by corners): K, D lists of (ids, lo, hi, textures, count)"""

import numpy as np
from lib import load


def pieces(f, tol=3):
    d = load(f)
    q = d["P"].round(tol).reshape(-1, 3)
    _, inv = np.unique(q, axis=0, return_inverse=True)
    inv = inv.reshape(-1, 3)
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components

    n = inv.max() + 1
    e = np.r_[inv[:, [0, 1]], inv[:, [1, 2]]]
    c = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), (n, n)), False)[1][inv[:, 0]]
    d["comp"] = c
    return d
