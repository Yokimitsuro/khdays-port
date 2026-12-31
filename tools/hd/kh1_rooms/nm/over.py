"""over.py: KH1's upright faces (blue, main-piece ids; others green) at the plan scale over Days's room 0 + room 4 in room 0's units (red, corner coordinates)."""

import numpy as np

C, S = np.cos(np.radians(344.19491)), np.sin(np.radians(344.19491))


def d4to0(P):
    x, z = P[..., 0] + 75.87146, P[..., 2] + 11.59758
    return np.stack([C * x - S * z, P[..., 1] + 1.30078, S * x + C * z], -1)


def base(P):
    return np.stack([1.55 * P[..., 0] + 8.725, P[..., 1], 1.55 * P[..., 2] - 25.475], -1)
