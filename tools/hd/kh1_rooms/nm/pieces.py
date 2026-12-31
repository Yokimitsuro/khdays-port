"""pieces.py: what the town's scripts read of the dumps, made once: the pieces nm00_01's triangles hang together in
(comp.npy, by corners a thousandth apart; its collision's kcomp.npy), their colours (col.npy), Days's two rooms as one
in room 0's units (dboth.txt)."""

import numpy as np
from over import d4to0


def pieces(corners):
    """Each triangle's piece: those sharing a corner, any number between them, are one."""
    root = list(range(len(corners)))
    at = {}

    def find(i):
        while root[i] != i:
            root[i] = root[root[i]]
            i = root[i]
        return i

    for i, t in enumerate(corners):
        for c in map(tuple, t):
            j = at.setdefault(c, i)
            root[find(i)] = find(j)
    return np.array([find(i) for i in range(len(corners))])


def solids(corners):
    """The same, each piece named by a corner's number (the order kcol.py writes them in)."""
    root, ids, first = [], {}, []

    def find(i):
        while root[i] != i:
            root[i] = root[root[i]]
            i = root[i]
        return i

    for t in corners:
        at = []
        for c in map(tuple, t):
            if c not in ids:
                ids[c] = len(root)
                root.append(len(root))
            at.append(ids[c])
        for b in at[1:]:
            root[find(b)] = find(at[0])
        first.append(at[0])
    return np.array([find(i) for i in first])


def rows(path):
    return [w for w in (line.split() for line in open(path)) if len(w) >= 20]


def both_rooms():
    """Room 0 to the town gate and room 4 past it."""
    out = []
    for w in rows("d0.txt"):
        c = np.array(w[5:20], float).reshape(3, 5)
        if c[:, 0].mean() <= 40:
            out.append(" ".join(w))
    for w in rows("d4.txt"):
        c = np.array(w[5:20], float).reshape(3, 5)
        c[:, :3] = d4to0(c[:, :3])
        x, _, z = c[:, :3].mean(0)
        square = (20 - 14.4) * (z - 16) - (12.7 - 16) * (x - 14.4) < 0 and x < 40
        if not square and not (x < 38 and z < 9):
            out.append(" ".join(w[:5] + ["%.4f" % v for v in c.ravel()] + w[20:]))
    return out


if __name__ == "__main__":
    raw = [w for w in rows("raw.txt") if w[3] == "1"]
    corners = np.array([w[5:20] for w in raw], float).reshape(-1, 3, 5)[:, :, :3]
    np.save("comp.npy", pieces(np.round(corners * 1000).astype(int)))
    np.save("col.npy", np.array([w[20:32] for w in raw], float).reshape(-1, 3, 4))
    solid = np.array([line.split()[3:12] for line in open("kraw.txt")], float).reshape(-1, 3, 3) * 0.01
    np.save("kcomp.npy", solids(np.round(solid * 200).astype(int)))
    with open("dboth.txt", "w") as f:
        f.write("\n".join(both_rooms()) + "\n")
