"""things.py: KH1's separate pieces, each to the building or prop it is of, moved whole: `things(put)` gives
[(pieces, from, to, turn, scale xyz)]; `place(put)` the map's corners as drawn."""

from nm_fit import D, KP, KT, R4, comp
import numpy as np
import pickle

BENT = (
    681,
    885,
    846,
    13581,
    13635,
    13683,
)  # what the mesh bends: the ground and walls (and the spikes, fence, far trees below)
BENT_TEX = (29, 10, 44)
box3 = {}
for i in np.unique(comp):
    p = KP[comp == i].reshape(-1, 3)
    box3[i] = (p.min(0), p.max(0), set(KT[comp == i]))


def inside(i, x0, z0, x1, z1, y0=-9, y1=99):
    a, b, _ = box3[i]
    c = (a + b) / 2
    return x0 <= c[0] <= x1 and z0 <= c[2] <= z1 and y0 <= c[1] <= y1


def T3(d, y=0):
    return (d[0], y, d[1])


SPEC = [
    ("tower", (-19, 21.9, -7.4, 32), {50, 52, 25, 57, 41, 26, 29, 30, 36}, T3(D["tower"])),
    ("spiral tower", (-34.5, -9, -25.4, 2.4), set(), None),
    ("spiral stairs", (-25.4, -5.6, -14.5, 1.4), {2}, T3(D["spiral"])),
    ("house a", (-21.7, 0.9, -13.3, 10.5), set(), T3(D["housea"])),
    ("house b", (-25.2, 8.9, -16.2, 18.2), {36, 30}, T3(D["houseb"])),
    ("pumpkin door 1", (-24.2, 18.3, -21.8, 22.9), set(), None),
    ("pumpkin door 2", (-22.7, 22.2, -19.7, 26.4), set(), None),
    ("fountain", (-5.8, 12.9, -1.7, 17.1), set(), T3(D["fountain"])),
    ("well lamp", (12.9, 17, 15.5, 18.4), {2, 51}, (30.6 - 13.55, 0, -1.6 - 17.65)),
    ("well", (11.3, 15.4, 15.8, 19.9), set(), None),
    (
        "hut",
        (6.5, 16.2, 10.8, 20.5),
        set(),
        T3(D["hut"], 0.256),
    ),  # (0.256 up: Days's ground there stands that over KH1's, which buried its base; the user, 2026-12-21)
    ("arch", (-1.6, 18.9, 10.3, 30.4), {29, 47, 39, 41, 26, 52, 25, 57, 50}, T3(D["arch"])),
    ("east house", (8.6, 6, 20.7, 17.3), set(), T3(D["east"])),
    ("tall house", (-5.6, -15, 2.7, -5.2), set(), T3(D["tall"])),
    ("west pillar", (9.6, -13.1, 11.6, -11.3), {14}, None),
    ("east pillar", (13.9, -13.2, 15.9, -11.3), {14}, None),
    ("gate top", (9.3, -12.4, 16.6, -12.0), set(), None),
    ("iron statue w", (0.8, -1.3, 3, -0.4), set(), (9.75, -0.2, -26.25)),
    ("iron statue e", (3.9, -1.4, 6.1, -0.7), set(), (10.8, -0.35, -26.8)),
    ("guillotine", (-0.5, 4.9, 2.8, 7.1), set(), T3(D["guill"])),
    ("rim lamp", (4.6, 6.5, 6, 7.8), set(), (8.1, 1.0, -27.05)),
    ("north lamp", (-10.9, 1.5, -9.6, 2.9), set(), (2.2, 0.4, -23.9)),
    ("court lamp", (-7.9, 22.7, -6.2, 23.4), set(), (5.95, -0.2, -14.65)),
]
EXACT = {
    "spiral tower": ((-24.9, 3.3, -2.2), (-25.9, 3.3, -29.0), 0, (0.85, 1, 0.85)),
    "well": ((13.55, 1.32, 17.65), (30.6, 1.45, -1.6), 0, (0.8, 1, 0.8)),
    # (the north gate, KH1's own whole: as wide as Days's, 9 units, its height and leaves after it)
    "west pillar": ((10.6, 3.3, -12.15), (25.21, 3.3, -43.9), 0, (1.5, 1.22, 1.3)),
    "east pillar": ((14.9, 3.4, -12.25), (31.66, 3.4, -43.9), 0, (1.5, 1.22, 1.3)),
    "gate top": ((12.945, 11.9, -12.19), (28.43, 13.75, -43.89), 0, (1.45, 1.45, 1.45)),
}
EXACT.update(
    {  # (its stone ring along anew's west wall, its back 0.07 in it as KH1's own: the user, 2026-12-21)
        "pumpkin door 1": ((-23.007, 7.687, 20.489), (-25.727, 7.687, 6.801), -6.45, (1, 1, 1)),
        "pumpkin door 2": ((-21.101, 4.914, 24.191), (-23.176, 4.914, 11.333), 4.93, (1, 1, 1)),
    }
)
_THINGS = {}


def things(put):  # (once a plan: the same list each time)
    if id(put) not in _THINGS:
        _THINGS[id(put)] = (put, _things(put))
    return list(_THINGS[id(put)][1])


def _things(put):
    out = []
    left = [i for i in box3 if i not in BENT and not box3[i][2] & set(BENT_TEX)]
    trees = [i for i in left if box3[i][2] == {47}]
    left = [i for i in left if i not in trees]
    for name, b, no, mv in SPEC:
        got = [i for i in left if inside(i, *b) and not (box3[i][2] & no)]
        left = [i for i in left if i not in got]
        if not got:
            print("nothing in", name)
            continue
        if mv is not None:
            out.append((name, got, (0, 0, 0), mv, 0, (1, 1, 1)))
        else:
            out.append((name, got, *EXACT[name]))

    # the court's and path's: moved and turned with the path's bend (see `turned`)
    def own(name, b, frm, to, turn, s=(1, 1, 1), no=set()):
        nonlocal left
        got = [i for i in left if inside(i, *b) and not (box3[i][2] & no)]
        left = [i for i in left if i not in got]
        if got:
            out.append((name, got, frm, to, turn, s))
        else:
            print("nothing in", name)

    up = 1.37 - 0.49

    def r4(x, z, y=0):
        p = R4(x, z)
        return (p[0], y, p[1])

    off = lambda p, x, z: (p[0] + x, p[1], p[2] + z)  # (clear of the path's walls)
    own("pumpkin stand", (22.3, 26.2, 25.4, 30), (23.8, 0, 28.1), r4(9.45, -4.6, up), -37.5)
    left = [
        i for i in left if i != 22584
    ]  # the tree's earth: paved over where it was, laid again under the tree (extra.earth)
    own("court tree stones", (17.5, 23.9, 20, 26.2), (18.8, 0, 24.9), r4(-8.2, -4.5, up), -37.5)
    own("path lamp 1", (9, 28.9, 9.9, 30.5), (9.3, 0, 30.1), off(r4(-34.0, 11.4, 0.65), -0.2, -0.46), -28.5)
    own("path lamp 2", (14.5, 30.2, 15.3, 31.8), (14.75, 0, 31.4), off(r4(-12.8, 9.1, 0.85), -0.2, -0.46), -23)
    own("path lamp 3", (13.3, 25.1, 14.4, 26.4), (14.2, 0, 25.45), off(r4(-24.9, 0.9, 1.22), 0.25, 0.43), -56)
    from extra import put_fences

    for nm, (t, *_), f in put_fences()[0]:
        out.append((nm, list(t), *f))
        left = [i for i in left if i not in t]

    def whole(name, b):  # several pieces as one, by the ground under their middle
        nonlocal left
        got = [i for i in left if inside(i, *b)]
        left = [i for i in left if i not in got]
        p = KP[np.isin(comp, got)].reshape(-1, 3)
        c = (p.min(0) + p.max(0)) / 2
        t = put((c[0], c[2]))
        out.append((name, got, (c[0], 0, c[2]), (t[0], None, t[1]), 0, (1, 1, 1)))

    own("pumpkin planks", (-9, 27.9, 0, 31.2), (-4.915, 0, 30.34), (0.83, 0.05, 19.81), -3.6)
    whole("rim lever", (-0.4, 3.2, 0.4, 3.7))
    whole("curl n", (6, -20.5, 10.6, -17.5))
    whole("curl e", (17.3, -16.5, 21.7, -14.6))
    # the rest: whole, by the ground under its middle
    {i: [i] for i in left}
    R = pickle.load(open("trees.pkl", "rb"))
    par = {i: i for i in trees}

    def f(i):
        while par[i] != i:
            i = par[i]
        return i

    for i in trees:
        for d, j in R[i]:
            if d < 0.07:
                par[f(i)] = f(j)
    tg = {}
    for i in trees:
        tg.setdefault(f(i), []).append(i)
    # branches KH1 has apart from their tree: with the tree nearest to them
    from heights import raw_ground

    at = lambda t: KP[np.isin(comp, t)].reshape(-1, 3)
    for k, t in list(tg.items()):
        a = at(t)
        c = a[a[:, 1].argmin()]
        g_ = raw_ground(c[0], c[2])
        if len(t) < 4 and g_ is not None and c[1] - g_ > 1.5:
            near = min(
                (u for u in tg if u != k and len(tg[u]) > 4),
                key=lambda u: min(np.linalg.norm(at(tg[u]) - v, axis=1).min() for v in a),
            )
            tg[near] += t
            del tg[k]
    for k, t in list(tg.items()):
        a = KP[np.isin(comp, t)].reshape(-1, 3)
        c = (a.min(0) + a.max(0)) / 2
        if 17 < c[0] < 21.2 and 23.4 < c[2] < 27.3:
            out.append(("court tree", t, (18.8, 0, 24.9), r4(-8.2, -4.5, up), -37.5, (1, 1, 1)))
            del tg[k]
        elif -17 < c[0] < -8 and 23 < c[2] < 31 and a[:, 1].min() > 13:
            out.append(("tower tree", t, (0, 0, 0), T3(D["tower"]), 0, (1, 1, 1)))
            del tg[k]
    for t in list(tg.values()) + [[i] for i in left]:
        p = np.concatenate([KP[np.isin(comp, t)].reshape(-1, 3)])
        lo = p[:, 1].min()
        foot = p[p[:, 1] < lo + 0.3]
        c = foot.mean(0)
        to = put((c[0], c[2]))
        to = (
            (to[0] - 1.4, to[1]) if t[0] == 8123 else (26.5, 25.2) if t[0] == 5736 else to
        )  # (5736: the bending set it in the path's wall by the town gate, its trunk before the arch: out on the grass, as KH1's)
        name = "tree" if t[0] in trees else "piece %d" % t[0]
        out.append((name, t, (c[0], 0, c[2]), (to[0], None, to[1]), 0, (1, 1, 1)))
    return out


def apply(P, frm, to, turn, s):
    a = np.radians(turn)
    q = (P - np.array(frm, float)) * np.array(s, float)
    x, z = q[..., 0], q[..., 2]
    return np.stack([np.cos(a) * x - np.sin(a) * z, q[..., 1], np.sin(a) * x + np.cos(a) * z], -1) + np.array(
        [0 if v is None else v for v in to]
    )


def place(put):
    P = KP.copy()
    done = np.zeros(len(P), bool)
    for name, t, frm, to, turn, s in things(put):
        m = np.isin(comp, t)
        P[m] = apply(KP[m], frm, to, turn, s)
        done |= m
    for i in np.where(~done)[0]:
        for c in range(3):
            x, z = put((KP[i, c, 0], KP[i, c, 2]))
            P[i, c] = (x, KP[i, c, 1], z)
    return P
