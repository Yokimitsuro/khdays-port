"""kcol.py: the collision's faces that go with the moved things, as `move_pieces` and `move_faces` lines (gen.py writes them)."""

import numpy as np
from nm_fit import KP, comp, d4to0
from gen import build, f3, wrap
from outl import grounds
from heights import lift, up_at
from colown import raw_collision

NEAR = 0.42  # how near its thing's drawing a face of the joined ground is


def owners(Th):
    """each face's thing (-1: bent with the map): a piece of its own goes whole with the thing most of it is nearest"""
    d = np.load("coldist.npy")
    kc = np.load("kcomp.npy")
    own = d.argmin(1) - 1
    m = d.min(1)
    out = np.where(m < NEAR, own, -1)
    if Th is not None:  # (hulls of things, apart from what is drawn)
        n = {t[0]: k for k, t in enumerate(Th)}
        out[kc == 1388] = n["house a"]
        w = (kc == 2703) & (out < 0)
        out[w] = n["well"]
    for i in np.unique(kc):
        if Th is not None and i in (1388,):
            continue
        f = kc == i
        if f.sum() > 200 or i == 2703 or i == 79:
            continue
        v, n = np.unique(out[f], return_counts=True)
        k = v[n.argmax()]
        out[f] = (
            k
            if k >= 0 and n.max() > 0.5 * f.sum()
            else own[f][m[f].argmin()]
            if m[f].min() < 0.15 and f.sum() < 20
            else -1
        )
    return out


def target(put, L, t):
    """a thing's move with its height said (None: as far up as the mesh takes the ground at its foot)"""
    name, ids, frm, to, turn, s = t
    if to[1] is None:
        KP[np.isin(comp, ids)].reshape(-1, 3)
        to = (to[0], lift(put, L, t), to[2])
    return frm, to, turn, s


def move_lines(put, L, Th):
    C, fl, gr, tr = raw_collision()
    kc = np.load("kcomp.npy")
    own = owners(Th)
    o = []
    live = (fl & 7) == 0
    for n, t in enumerate(Th):
        m = (own == n) & live
        if not m.any():
            continue
        frm, to, turn, s = target(put, L, t)
        tail = (
            "%s %s %s %s %s %s %s" % (*map(f3, frm), *map(f3, to), f3(-turn))
            + (" scale %s %s %s" % tuple(map(f3, s)) if s != (1, 1, 1) else "")
            + " at"
        )
        o.append("# " + t[0])
        whole = [i for i in np.unique(kc[m]) if (own[kc == i] == n).all()]
        loose = m & ~np.isin(kc, whole)
        f4 = lambda v: ("%.4f" % v).rstrip("0").rstrip(".")
        if whole:  # a corner no other piece has
            at = []
            for i in whole:
                p = np.unique(C[kc == i].reshape(-1, 3), axis=0)
                q = C[kc != i].reshape(-1, 3)
                k = max(p[:40], key=lambda c: np.abs(q - c).sum(1).min())
                at.append("%s %s %s" % tuple(map(f4, k)))
            o += wrap("move_pieces " + tail, at)
        if loose.any():
            o += wrap(
                "move_faces " + tail,
                ["%s %s %s" % tuple(map(f4, c)) for c in np.unique(C[loose].mean(1).round(4), axis=0)],
            )
    return o


KEEP = {
    0: [
        "# Days's own floor kept (its heights exactly; the ramp the west steps are drawn on), but for its fountain's, blocks', hut's and well's tops",
        "# (not its ramp under the clock house's steps: their own treads hold a body, step_faces)",
        "keep grounds -50 -60 50 40 y -9 2.765",
        "keep grounds -31 -45 14 3 y -9 3.1",
        "# the landing before the north gate, to the gate itself",
        "keep grounds 24 -45 33 -40.8 y 5.5 5.7",
        "# Days's invisible walls over its own: the ways out of play a jump finds",
        "keep nohit -50 -60 50 40 except 26.95 -12.4 31.2 -9.6",
        "# (but not Days's walls on the clock house's steps: one across them, Days never letting one climb its ramp (KH1's\n# steps are climbed), and its rails along both edges from 3.1 to 7.5, where a jump on the steps met them unseen)",
    ],
    4: [
        "# Days's own floor kept (its heights exactly)",
        "keep grounds -80 -20 15 30",
        "# Days's invisible walls over its own: the ways out of play a jump finds",
        "keep nohit -80 -20 15 30",
    ],
}


def kept(room):
    """Days's floor as KEEP keeps it, in room 0's units"""
    o = []
    for k, P in grounds("dcn%d.txt" % room):
        ok = False
        for l in KEEP[room]:
            w = l.split()
            if w[:2] != ["keep", "grounds"]:
                continue
            x0, z0, x1, z1 = map(float, w[2:6])
            y0, y1 = map(float, w[7:9]) if len(w) > 6 else (-99, 99)
            ok |= bool(
                (
                    (P[:, 0] >= x0)
                    & (P[:, 0] <= x1)
                    & (P[:, 2] >= z0)
                    & (P[:, 2] <= z1)
                    & (P[:, 1] >= y0)
                    & (P[:, 1] <= y1)
                ).all()
            )
        if ok:
            Q = d4to0(P) if room else P
            o += [Q[[0, i, i + 1]] for i in range(1, len(Q) - 1)]
    return np.array(o)


def ground_lines(put, room, d=None):
    """KH1's collision left out but for its things' (kh2_collision's `drop_faces others`), and the branches of the tree by the tall house"""
    from things import things, apply

    C, fl, gr, tr = raw_collision()
    Th = things(put)
    own = owners(Th)
    put3(put, C[0][0])
    drop = []
    for i, t in enumerate(C):
        if room == 0 and not fl[i] & 7 and own[i] >= 0 and Th[own[i]][0] == "tree":  # (they would hold a body)
            q = apply(t, *target(put, _L, Th[own[i]]))
            if q[:, 1].min() > 3.9 and 4.5 < q[:, 0].mean() < 8 and -33 < q[:, 2].mean() < -28:
                drop.append(i)
    f4 = lambda v: ("%.4f" % v).rstrip("0").rstrip(".")
    return (
        KEEP[room]
        + ["# KH1's own ground and walls left out: its things alone"]
        + (
            wrap("drop_faces", ["%s %s %s" % tuple(map(f4, c)) for c in np.unique(C[drop].mean(1).round(4), axis=0)])
            if drop
            else []
        )
        + ["drop_faces others"]
    )


_L = None


def put3(put, c):
    """a place as the mesh puts it, height and all"""
    global _L
    if _L is None:
        _L = build()[5]
    x, z = put((c[0], c[2]))
    return np.array([x, c[1] + up_at(put, _L, c[0], c[2], c[1]), z])
