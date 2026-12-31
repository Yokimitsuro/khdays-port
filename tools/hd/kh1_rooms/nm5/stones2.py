"""stones2.py: KH1's tombstones about the strip, each from the way its broad side faces (thin axis of its plan), both sides"""

import numpy as np


def broad(p):
    """the thin way of a thing's plan"""
    q = p.reshape(-1, 3)[:, [0, 2]]
    q = q - q.mean(0)
    best = None
    for a in np.arange(0, 180, 1.0):
        n = np.array((np.cos(np.radians(a)), np.sin(np.radians(a))))
        w = np.ptp(q @ n)
        if best is None or w < best[0]:
            best = (w, n)
    return best
