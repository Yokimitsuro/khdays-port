"""lib.py: the dumps khdays-map-dump writes, read; where the generators' inputs and outputs are (make.py runs them)."""

import os

import numpy as np

WORK = os.environ.get("KH1_ROOMS_WORK", "")
if not WORK:
    raise SystemExit("KH1_ROOMS_WORK is not set: run the generators through tools/hd/kh1_rooms/make.py")
MADE = os.path.join(WORK, "out")  # the settings made, as the repository holds them (graphics/...)

# the settings the repository holds: aw/aw_fit.py keeps their hand-written heads, nm/anew.py their light
KEPT = os.environ.get("KH1_ROOMS_SETTINGS", "")
NEW_LIGHT = os.environ.get("KH1_ROOMS_NEW_LIGHT") == "1"


def data(name):
    """A file of the work folder (`nm5/k0.txt`)."""
    return os.path.join(WORK, name)


def load(p, shown=True):
    """A drawing's dump: each triangle's picture, texture, KH1 group, alpha pass, corners and places in its picture."""
    K, T, G, A, P, U = [], [], [], [], [], []
    for line in open(p):
        w = line.split()
        if len(w) < 20 or (shown and w[3] != "1"):
            continue
        c = np.array(list(map(float, w[5:20]))).reshape(3, 5)
        K.append(w[0])
        T.append(int(w[1]))
        G.append(int(w[2]))
        A.append(int(w[4]))
        P.append(c[:, :3])
        U.append(c[:, 3:] / 16384)
    return dict(key=np.array(K), tex=np.array(T), grp=np.array(G), alpha=np.array(A), P=np.array(P), U=np.array(U))
