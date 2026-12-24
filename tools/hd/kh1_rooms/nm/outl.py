"""outl.py: outlines: Days's ground (room 0, room 4 in room 0's units), KH1's court and path floor."""

import numpy as np


def grounds(p, walls=False):
    o = []
    for l in open(p):
        w = l.split("#")[0].split()
        if not w or not w[0].startswith("wall" if walls else "ground"):
            continue
        P = np.array([float(x) for x in w[2:]][:12])
        P = P[: len(P) // 3 * 3].reshape(-1, 3)
        o.append((w[1], P))
    return o
