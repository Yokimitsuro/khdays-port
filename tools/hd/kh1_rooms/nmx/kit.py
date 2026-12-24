"""kit.py: what the four nm rooms' generators share: KH1's pieces and how settings name them, Days's walls and grounds measured,
the plan's warp (KH1's yard onto Days's by its walls), props moved or copied whole."""

import numpy as np
from things import BX, P
from raw5 import COMP, K1, normals

A = lambda v: np.array(v, float)
f3 = lambda v: (lambda t: "0" if t in ("-0", "") else t)(("%.3f" % v).rstrip("0").rstrip("."))
NRM, AREA = normals(P)
GRP = K1["grp"]


def wrap(head, groups, width=118):
    o = []
    l = head
    for g in groups:
        if len(l) + 1 + len(g) > width and l != head:
            o.append(l)
            l = head
        l += " " + g
    if l != head:
        o.append(l)
    return o


def corner_of(i, cache={}):
    """a corner of the piece no other piece has near"""
    if i in cache:
        return cache[i]
    p = np.unique(P[COMP == i].reshape(-1, 3).round(3), axis=0)
    m = COMP != i
    q = P[m]
    lo, hi = p.min(0) - 0.3, p.max(0) + 0.3
    q = q.reshape(-1, 3)
    o = q[((q >= lo) & (q <= hi)).all(1)]
    best = (9, p[0])
    if len(o):
        best = (-1, None)
        for c in p[:80]:
            d = np.min(np.abs(o - c).sum(1))
            if d > best[0]:
                best = (d, c)
        if best[0] < 0.03:
            print("piece", i, "has no corner of its own (%.3f)" % best[0])
    cache[i] = best[1]
    return best[1]


def at_(ids):
    """a place on each piece, one alone for pieces one place tells (within .011 along each axis: the port's NamedCorners)"""
    has = lambda j, q: (np.abs(P[COMP == j].reshape(-1, 3) - q) < 0.0112).all(1).any()
    c = {i: corner_of(i) for i in ids}
    near = {i: [j for j in ids if j != i and has(j, c[i])] for i in ids}
    o = []
    got = set()
    for i in sorted(ids, key=lambda i: -len(near[i])):
        if i in got:
            continue
        o.append("%s %s %s" % tuple(map(f3, c[i])))
        got |= {i, *near[i]}
    return o


def move(ids, frm, to, turn=0, s=(1, 1, 1), tilt=None, copy=False, tilts=(), seat=0):
    """turn in degrees, plan sense (x' = cos x - sin z), the settings' the other way"""
    return wrap(
        "%s %s %s %s"
        % (
            "copy_pieces kh1map/nm00_02.bin" if copy else "move_pieces",
            " ".join(map(f3, frm)),
            " ".join(map(f3, to)),
            f3(-turn),
        )
        + (" scale %s %s %s" % tuple(map(f3, s)) if tuple(s) != (1, 1, 1) else "")
        + (" tilt %s" % f3(tilt) if tilt else "")
        + (" seat %s" % f3(seat) if seat else "")
        + " at",
        at_(ids),
    )


def hide(ids):
    return wrap("hide_pieces at", at_(ids))


def boxof(ids):
    q = P[np.isin(COMP, ids)].reshape(-1, 3)
    return q.min(0), q.max(0)


def foot(ids):
    a, b = boxof(ids)
    return A([(a[0] + b[0]) / 2, a[1], (a[2] + b[2]) / 2])


def turned(p, t):
    c, s = np.cos(np.radians(t)), np.sin(np.radians(t))
    p = A(p)
    return np.stack([p[..., 0] * c - p[..., 2] * s, p[..., 1], p[..., 0] * s + p[..., 2] * c], -1)


# ---- Days: collision grounds and drawn walls
def days_grounds(f, skip=lambda flags, name: False):
    o = []
    for l in open(f):
        w = l.split("#")
        v = w[0].split()
        if not v or v[0] != "ground" or skip(v[1], w[1] if len(w) > 1 else ""):
            continue
        q = A(v[2:]).reshape(-1, 3)
        for k in range(1, len(q) - 1):
            t = q[[0, k, k + 1]]
            n = np.cross(t[1] - t[0], t[2] - t[0])
            if abs(n[1]) > 1e-6:
                o.append(t if n[1] > 0 else t[::-1])
    return A(o)


class Floor:
    def __init__(s, T):
        s.T = T
        s.a = T[:, 0][:, [0, 2]]
        s.e = T[:, 1][:, [0, 2]] - s.a
        s.f = T[:, 2][:, [0, 2]] - s.a
        s.D = s.e[:, 0] * s.f[:, 1] - s.e[:, 1] * s.f[:, 0]

    def at(s, x, z, below=1e9, none=None):
        g = A((x, z)) - s.a
        u = (g[:, 0] * s.f[:, 1] - g[:, 1] * s.f[:, 0]) / s.D
        v = (s.e[:, 0] * g[:, 1] - s.e[:, 1] * g[:, 0]) / s.D
        k = np.where((u > -1e-5) & (v > -1e-5) & (u + v < 1.00001))[0]
        y = [float(s.T[i, 0, 1] * (1 - u[i] - v[i]) + s.T[i, 1, 1] * u[i] + s.T[i, 2, 1] * v[i]) for i in k]
        y = [q for q in y if q < below]
        return max(y) if y else none


class Tops:
    """how high a wall's upright faces reach at the plan place nearest to one asked: (distance, foot, top)"""

    def __init__(s, T):
        n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
        n /= np.linalg.norm(n, axis=1)[:, None] + 1e-12
        T = T[np.abs(n[:, 1]) < 0.4]
        s.T = T
        H_ = T[:, :, [0, 2]]
        L = np.stack([np.linalg.norm(H_[:, i] - H_[:, j], axis=1) for i, j in ((0, 1), (1, 2), (2, 0))], 1)
        k = L.argmax(1)
        r = np.arange(len(T))
        i = A([0, 1, 2]).astype(int)[k]
        j = A([1, 2, 0]).astype(int)[k]
        s.a = H_[r, i]
        s.b = H_[r, j]
        s.l = L[r, k]
        d = (s.b - s.a) / np.maximum(s.l, 1e-9)[:, None]
        s.u = ((H_ - s.a[:, None]) * d[:, None]).sum(2)
        s.d = d

    def at(s, p, r=0.12):
        p = A(p)
        t = np.clip(((p - s.a) * s.d).sum(1), 0, s.l)
        q = s.a + s.d * t[:, None]
        g = np.linalg.norm(q - p, axis=1)
        m = g.min()
        lo, hi = 1e9, -1e9
        for i in np.where(g < m + r)[0]:
            U, Y = s.u[i], s.T[i][:, 1]
            y = [
                Y[a] + (Y[b] - Y[a]) * (t[i] - U[a]) / (U[b] - U[a])
                for a, b in ((0, 1), (1, 2), (2, 0))
                if abs(U[a] - U[b]) > 1e-9 and min(U[a], U[b]) - 1e-6 <= t[i] <= max(U[a], U[b]) + 1e-6
            ]
            if y:
                lo, hi = min(lo, min(y)), max(hi, max(y))
        return m, lo, hi


# ---- the plan's warp: KH1's plan onto the room's, by places that go to places (a smooth sheet through all of them)
class Warp:
    fixed = None

    def __init__(s, pairs, far):
        """pairs: [(KH1 x z, room x z)]; the best even size and shift, then what is left spread smoothly; nothing left at `far` (KH1 places)"""
        from scipy.interpolate import RBFInterpolator

        K = A([k for k, _ in pairs])
        D = A([d for _, d in pairs])
        K, i = np.unique(K.round(3), axis=0, return_index=True)
        D = D[i]
        k0, d0 = K.mean(0), D.mean(0)
        s.s = float(((K - k0) * (D - d0)).sum() / ((K - k0) ** 2).sum()) if s.fixed is None else s.fixed
        s.t = d0 - s.s * k0
        res = D - (K * s.s + s.t)
        s.res = res
        far = A(far)
        s.f = RBFInterpolator(
            np.r_[K, far], np.r_[res, np.zeros((len(far), 2))], kernel="thin_plate_spline", smoothing=1e-6
        )

    def __call__(s, p):
        p = A(p)
        q = p.reshape(-1, 2)
        return (q * s.s + s.t + s.f(q)).reshape(p.shape)


def along(line, n=None, step=1.5):
    """places along a line at even steps, its own corners kept: (share of the whole way, place)"""
    p = A(line)
    l = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]
    u = sorted(set(np.r_[l, np.linspace(0, l[-1], max(2, int(l[-1] / step) + 1))].round(4)))
    return A(u) / l[-1], np.stack([np.interp(u, l, p[:, k]) for k in (0, 1)], 1)


def line_pairs(kl, dl, step=1.5):
    """KH1's line laid along the room's, both between corners matched one by one"""
    u, p = along(kl, step=step)
    d = A(dl)
    l = np.r_[0, np.cumsum(np.hypot(*np.diff(d, axis=0).T))] / np.hypot(*np.diff(d, axis=0).T).sum()
    return [(tuple(a), (np.interp(t, l, d[:, 0]), np.interp(t, l, d[:, 1]))) for t, a in zip(u, p)]


def face_way(Q):
    """the way a thing's largest upright faces look, plan degrees (0 = +x, 90 = +z), either side alike (0..180)"""
    n = np.cross(Q[:, 1] - Q[:, 0], Q[:, 2] - Q[:, 0])
    a = np.hypot(n[:, 0], n[:, 2])
    a = np.where(np.abs(n[:, 1]) < np.linalg.norm(n, axis=1) * 0.6, a, 0)
    t = 2 * np.arctan2(n[:, 2], n[:, 0])
    return float(np.degrees(np.arctan2((a * np.sin(t)).sum(), (a * np.cos(t)).sum())) / 2) % 180


def flat_way(ids):
    """the way a flat stone looks, plan degrees 0..180: across its width (the thin way of its middle's plan)"""
    from icp import samples

    q = samples(P[np.isin(COMP, ids)], 3000)[:, [0, 2]]
    q = q - q.mean(0)
    w, v = np.linalg.eigh(q.T @ q)
    return float(np.degrees(np.arctan2(v[1, 0], v[0, 0]))) % 180


half = lambda d: (d + 90) % 180 - 90


def kway(ids):
    return face_way(P[np.isin(COMP, ids)])


def only(ids, tex):
    return [c for c in ids if BX[c][2] <= set(tex)]


# ---- nm03.ard's doors and steps, where KH1 has them (turn 0: KH1's own facing), carried by a room's mesh
KH1_AT = {
    "mo_dr_3nm1": (27.674, 5.934, 20.578),
    "item1": (27.771, 5.382, 19.440),
    "item1:2": (27.74, 4.382, 18.451),
    "item1:3": (27.708, 3.382, 17.496),
    "mo_dr_4nm3": (18.492, 3.449, 3.687),
    "mo_dr_4nm6": (8.457, 3.14, 17.909),
    "mo_dr_5nm7": (-38.793, 3.633, 1.401),
    **{
        "item1:%d" % (4 + i): (x, 2.09 - i, 15.75)
        for i, x in enumerate((-26.37, -27.34, -28.30, -29.24, -30.19, -31.15))
    },
}


def carried(fwd, S, names):
    q = lambda *v: " ".join(map(f3, v))
    return [
        "kh1_place %s %s 0%s" % (n, q(*fwd(A(KH1_AT[n]))), "" if S == 1 else " scale %s %s %s" % ((f3(S),) * 3))
        for n in names
    ]
