"""heights.py: each mesh point's heights: KH1's floors about it (the bent piece's) against Days's where they go.
`levels(K,put)` gives per point [(KH1 y, up), ...] rising."""

import numpy as np
from nm_fit import KP, KT, comp, d4to0
from outl import grounds


def outside4(t):
    """a triangle of room 0's less what lies over room 4's own floor west of the town gate: triangles"""
    q = d4to0(np.array([[-49.59, 0, -4.28], [-66.55, 0, -10.77], [-77.06, 0, 14.68], [-52.9, 0, 25.02]]))
    rest = [v for v in t]
    out = []
    for a, b in zip(q, q[1:]):
        e = b - a
        side = lambda v: e[0] * (v[2] - a[2]) - e[2] * (v[0] - a[0])
        ins, off = [], []  # (room 4's floor on the lesser side of each edge)
        for i, v in enumerate(rest):
            w = rest[(i + 1) % len(rest)]
            s0, s1 = side(v), side(w)
            (ins if s0 <= 0 else off).append(v)
            if s0 * s1 < 0:
                c = v + (w - v) * (s0 / (s0 - s1))
                ins.append(c)
                off.append(c)
        out += [np.array([off[0], off[k], off[k + 1]]) for k in range(1, len(off) - 1)]
        rest = ins
        if len(rest) < 3:
            break
    return out


def less(t, u):
    """a triangle less what lies over another (from above): triangles"""
    turn = lambda q: (q[1, 0] - q[0, 0]) * (q[2, 2] - q[0, 2]) - (q[1, 2] - q[0, 2]) * (q[2, 0] - q[0, 0])
    u = u if turn(u) > 0 else u[[0, 2, 1]]
    rest = [v for v in t]
    out = []
    for a, b in zip(u, np.roll(u, -1, 0)):
        e = b - a
        side = lambda v: e[0] * (v[2] - a[2]) - e[2] * (v[0] - a[0])
        ins, off = [], []
        for i, v in enumerate(rest):
            w = rest[(i + 1) % len(rest)]
            s0, s1 = side(v), side(w)
            (ins if s0 >= 0 else off).append(v)
            if s0 * s1 < -1e-9:
                c = v + (w - v) * (s0 / (s0 - s1))
                ins.append(c)
                off.append(c)
        out += [np.array([off[0], off[k], off[k + 1]]) for k in range(1, len(off) - 1)]
        rest = ins
        if len(rest) < 3:
            break
    return [t] if len(rest) < 3 else [q for q in out if abs(turn(q)) > 0.02]


# The town gate's line from above: its normal, towards room 4; room 4's own flat floor behind the gate, its collision's
# alone, is drawn only as far as a body gets (GATE_A), sloped to room 0's floor at GATE_B: past that it lay over the square
GATE_N = np.array([0.7223, 0.6916])
GATE_A, GATE_B = 19.9, 18.4


def gate_cut(t, at):
    """a triangle cut along a line of the gate's: (its room 4 side, its square side), triangles"""
    s = [v[0] * GATE_N[0] + v[2] * GATE_N[1] - at for v in t]
    ins, off = [], []
    for i in range(3):
        j = (i + 1) % 3
        (ins if s[i] >= 0 else off).append(t[i])
        if s[i] * s[j] < -1e-9:
            c = t[i] + (t[j] - t[i]) * (s[i] / (s[i] - s[j]))
            ins.append(c)
            off.append(c)
    return [[np.array([q[0], q[k], q[k + 1]]) for k in range(1, len(q) - 1)] for q in (ins, off)]


def gate_slope(square, path):
    """the strip between the two lines"""
    D = np.array([GATE_N[1], -GATE_N[0]])
    row = []
    o = []
    for s in np.arange(-9, 9.01, 0.5):
        pts = []
        for at, T in ((GATE_A, path), (GATE_B, square)):
            x, z = GATE_N * at + D * (s + (16.2 - GATE_N[0] * 20) * GATE_N[1] - (14.0 - GATE_N[1] * 20) * GATE_N[0])
            h = [y for y in ys(T, x, z) if y < 2.5]
            pts.append((x, max(h) if h else np.nan, z))
        row.append(pts)
    for (a, b), (c, d) in zip(row, row[1:]):
        for t in ((a, b, c), (c, b, d)):
            if not np.isnan(t).any():
                o.append(np.array(t))
    return o


def days_ground(room=0):
    """the two rooms' floor in room 0's units; about the town gate, where both have it, room 0's or room 4's"""
    out = []
    far = []
    whole = []
    path = []
    for p in ("dcn0.txt", "dcn4.txt"):
        for k, P in grounds(p):
            if p == "dcn4.txt":
                P = d4to0(P)
            for i in range(1, len(P) - 1):
                t = P[[0, i, i + 1]]
                c = t.mean(0)
                n = np.cross(t[1] - t[0], t[2] - t[0])
                n /= np.linalg.norm(n) + 1e-9
                if abs(n[1]) < 0.5:
                    continue
                if p == "dcn0.txt":
                    if c[0] > 38 or t[:, 1].max() > 3.6 and not (27 < c[0] < 31.5 and -12.6 < c[2] < -9.4):
                        continue
                    if abs(c[0] - 2.93) + abs(c[2] + 2.93) < 2.8:
                        continue  # the fountain
                    if 22.5 < c[0] < 33.6 and -3.3 < c[2] < 3.6 and t[:, 1].max() > 1.75:
                        continue  # hut, well
                    if (
                        24 < c[0] < 33
                        and c[2] < -35
                        and t[:, 1].max() > 2.3
                        or 9 < c[0] < 15
                        and -38 < c[2] < -32.5
                        and t[:, 1].max() > 2.8
                    ):
                        continue
                    if -2.5 < c[0] < 0.6 and 8 < c[2] < 9.6 and t[:, 1].max() > 1.4:
                        continue
                elif not (c[0] > 14 and c[1] < 2.2) and not room:
                    continue
                if room:
                    (whole if p == "dcn0.txt" else path).append(t)
                    continue
                if p == "dcn4.txt" and not room:  # (room 0's own floor goes on past the gate: room 4's beyond it alone)
                    q = [t]
                    for u in [
                        u
                        for u in out
                        if u[:, 0].max() > 14
                        and u[:, 1].min() > 1
                        and abs(np.cross(u[1] - u[0], u[2] - u[0])[1]) > 0.01
                    ]:
                        q = [w for v in q for w in less(v, u)]
                    far += [v for v in q if v[:, 0].mean() > 15]
                    continue
                out.append(t)
    if room:  # (room 0's floor cut about room 4's and the strip between, so that none is left open)
        far = gate_slope(np.array(whole), np.array(path))
        for u in path:
            out += gate_cut(u, GATE_A)[0]
        for u in whole:
            over, past = gate_cut(u, GATE_B)
            out += past
            for v in over:
                far_side, band = gate_cut(v, GATE_A)
                out += [w for q in far_side for w in outside4(q)]
                for s in far:
                    band = [w for q in band for w in less(q, s)]
                out += band
    return np.array(out + far)


def ys(T, x, z):
    """heights of the triangles over a place"""
    a, b, c = T[:, 0], T[:, 1], T[:, 2]
    D = (b[:, 0] - a[:, 0]) * (c[:, 2] - a[:, 2]) - (c[:, 0] - a[:, 0]) * (b[:, 2] - a[:, 2])
    D = np.where(abs(D) < 1e-9, np.nan, D)
    u = ((x - a[:, 0]) * (c[:, 2] - a[:, 2]) - (c[:, 0] - a[:, 0]) * (z - a[:, 2])) / D
    v = ((b[:, 0] - a[:, 0]) * (z - a[:, 2]) - (x - a[:, 0]) * (b[:, 2] - a[:, 2])) / D
    m = (u > -1e-4) & (v > -1e-4) & (u + v < 1 + 1e-4)
    return (a[:, 1] + u * (b[:, 1] - a[:, 1]) + v * (c[:, 1] - a[:, 1]))[m]


n = np.cross(KP[:, 1] - KP[:, 0], KP[:, 2] - KP[:, 0])
n /= np.linalg.norm(n, axis=1)[:, None] + 1e-9
# KH1's floor: the bent pieces' level faces, below the walls' tops (path walls' tops are tex 3/30/2 over 3.5: left by KTOP)
KG = KP[
    np.isin(comp, (681, 885, 846, 13581, 13635, 13683))
    & (abs(n[:, 1]) > 0.7)
    & np.isin(KT, (1, 8, 3, 9, 43, 19, 22, 15, 46, 30))
]


def kground(x, z):
    h = ys(KG, x, z)
    return sorted(h)


def levels(K, T, put, G0, r=0.3, far=1.45):
    """per point: [(height there, how far up)...]; what has no floor of both by it: about as its neighbours go"""
    out = []
    for k, t in zip(K, T):
        got = []
        for f, rr in ((0, 0), *[(a, q) for a in np.arange(8) * np.pi / 4 for q in (r * 0.35, r)]):
            p = k + rr * np.array([np.cos(f), np.sin(f)])
            h = kground(*p)
            if not h:
                continue
            d = ys(G0, *put(p))
            if not len(d):
                continue
            for y in h:
                if y > 3.7:
                    continue
                e = d[np.argmin(abs(d - y))]
                if abs(e - y) < (far if k[0] > 8.5 and k[1] > 22.3 else 0.75):
                    got.append((y, e - y, 1 / (rr + 0.05)))
        got.sort()
        cl = []
        for g in got:
            if cl and g[0] - cl[-1][-1][0] < 0.28:
                cl[-1].append(g)
            else:
                cl.append([g])
        out.append(
            [
                (
                    float(np.average([g[0] for g in c], weights=[g[2] for g in c])),
                    float(np.average([g[1] for g in c], weights=[g[2] for g in c])),
                )
                for c in cl
            ]
        )
    have = [i for i, o in enumerate(out) if o]
    H = T[have]
    top = np.array([out[i][-1][1] for i in have])
    FV = KG.reshape(-1, 3)
    FV = FV[FV[:, 1] < 2.45]
    LANE = lambda t: 24 < t[0] < 35 and -42.5 < t[1] < -21
    for i, o in enumerate(out):
        if o:
            continue
        if LANE(T[i]):  # (the walls' feet along the gate's lane: KH1's lane floor nearest to them, to Days's)
            d = ys(G0, *T[i])
            d = d[d < 2.3]
            e = np.hypot(FV[:, 0] - K[i][0], FV[:, 2] - K[i][1])
            j = int(np.argmin(e))
            if len(d) and e[j] < 3:
                out[i] = [(0.0, float(d.max() - FV[j, 1]))]
                continue
        d = np.hypot(*(H - T[i]).T) + 0.2
        j = np.nonzero(d <= np.sort(d)[:6][-1] + 1e-6)[0]  # (the six nearest, and any as near as the sixth)
        w = 1 / d[j] ** 2
        u = float((w * top[j]).sum() / w.sum())
        out[i] = [(0.0, u)]
    return out, set(have)


_RG = None


def raw_ground(x, z):
    """KH1's own ground (its grass and paving) at a place of its map"""
    global _RG
    if _RG is None:
        m = np.isin(KT, (1, 8, 30, 43, 22, 19, 15, 46, 9))
        _RG = KP[m]
    h = ys(_RG, x, z)
    return max(h) if len(h) else None


def up_at(put, L, x, z, y):  # how far up the mesh takes a place
    i, b = put.shares((x, z))
    u = [np.interp(y, [a for a, _ in L[j]], [c for _, c in L[j]]) for j in put.F[i]]
    return float(b @ u)


def lift(put, L, t):
    """how far up a thing goes: its own say, else from KH1's ground at its foot to the new grass where it goes"""
    import anew

    name, ids, frm, to, turn, s = t
    if to[1] is not None:
        return to[1]
    p = KP[np.isin(comp, ids)].reshape(-1, 3)
    g = anew.grass_y(to[0], to[2])
    r = raw_ground(frm[0], frm[2])
    if g is None or r is None or abs(p[:, 1].min() - r) > 2.5:
        return up_at(put, L, frm[0], frm[2], p[:, 1].min())
    if name == "tree":  # every corner of its foot down to the grass under it: on a slope its low side stood in the air
        from things import apply

        f = p[p[:, 1] < p[:, 1].min() + 0.6]
        q = apply(f, frm, (to[0], 0, to[2]), turn, s)
        G = [anew.grass_y(x, z) for x, _, z in q]
        if all(v is not None for v in G):
            return min(v - y for v, (_, y, _) in zip(G, q)) - 0.1
        return min(g - r, g - 0.15 - p[:, 1].min())
    return g - r
