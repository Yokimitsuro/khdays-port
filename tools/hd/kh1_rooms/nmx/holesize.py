"""holesize.py: the breaks in Days's pictures of room 1's wall (mo/mo #73, holes.npz) in the room's units, for swap1.py's
outlines."""

import numpy as np
from lib import data
from scipy import ndimage as nd

PICTURES = np.load(data("nmx/holes.npz"))


# (its quad: u -.004 at z -10.785 to 1.083 at -12.82; v .005 at y 1.80 to 1.162 at -.375)
def Z(x):
    return -10.792 - x / 64 * 1.872


def Y(r):
    return 1.809 - r / 64 * 1.880


def rows(name):
    """The dark break's first and last column, row by row."""
    a = PICTURES[name].astype(int).sum(2)
    label, n = nd.label(a <= a.min() + 12)
    m = label == np.argmax(nd.sum(label > 0, label, range(1, n + 1))) + 1
    return [(r, np.where(m[r])[0].min(), np.where(m[r])[0].max() + 1) for r in range(64) if m[r].any()]
