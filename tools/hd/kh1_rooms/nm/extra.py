"""extra.py: what is added beside the bent map: the west steps, the fences' copies, KH1's objects' places."""

import numpy as np
from court import COL
from nm_fit import KP, KT, R4, raw

U = raw["U"]


def quad(out, tex, P, uv, col):
    V = [(*p, *t, *c) for p, t, c in zip(P, uv, col)]
    out[tex].append((V[0], V[1], V[2]))
    out[tex].append((V[0], V[2], V[3]))


def steps(out, A, B, C, Dd, n=16, over=0.12):
    """ordinary steps down from A-B (top) to D-C: KH1's own (nm00_01's court steps, its picture 3's slabs), four slabs wide"""
    A, B, C, Dd = map(np.array, (A, B, C, Dd))
    w = B - A
    w = w / np.linalg.norm(w)
    A, Dd = A - w * over, Dd - w * over
    B, C = B + w * over, C + w * over
    m = 4
    rows = [(0.99, 0.885), (0.74, 0.635), (0.49, 0.385), (0.885, 0.78)]
    ris = [(0.0, 0.11), (0.51, 0.62), (0.26, 0.35)]
    y0 = (
        A[1] + (Dd[1] - A[1]) * 0.5 / n
    )  # (a riser from the floor at the top, a little over A's height, down to the top tread)
    for k in range(m):
        f, g = k / m, (k + 1) / m
        s0, s1 = ((0, 0.5), (0.5, 1))[k % 2]
        q0, q1 = A + (B - A) * f, A + (B - A) * g
        r0, r1 = ris[k % 3]
        quad(
            out,
            3,
            [(q0[0], A[1] + 0.03, q0[2]), (q0[0], y0, q0[2]), (q1[0], y0, q1[2]), (q1[0], A[1] + 0.03, q1[2])],
            [(s0, r0), (s0, r1), (s1, r1), (s1, r0)],
            [(0.19, 0.18, 0.2), (0.1, 0.085, 0.09), (0.1, 0.085, 0.09), (0.19, 0.18, 0.2)],
        )
    for i in range(n):
        a, b = A + (Dd - A) * i / n, B + (C - B) * i / n
        a1, b1 = A + (Dd - A) * (i + 1) / n, B + (C - B) * (i + 1) / n
        # the tread half a step above the slope's end, so the slope runs through the steps' middles
        y = A[1] + (Dd[1] - A[1]) * (i + 0.5) / n
        y1 = A[1] + (Dd[1] - A[1]) * (i + 1.5) / n if i < n - 1 else Dd[1] - 0.15
        for k in range(m):
            f, g = k / m, (k + 1) / m
            s0, s1 = ((0, 0.5), (0.5, 1))[(k + i) % 2]
            if (k // 2 + i) % 2:
                s0, s1 = s1, s0
            p = [a + (b - a) * f, a + (b - a) * g, a1 + (b1 - a1) * g, a1 + (b1 - a1) * f]
            v0, v1 = rows[(i * 7 + k) % len(rows)]
            T_ = [np.array([q[0], y, q[2]]) for q in p]
            t = (0.33, 0.28, 0.29)
            e = (0.27, 0.23, 0.26)
            quad(out, 3, [T_[0], T_[3], T_[2], T_[1]], [(s0, v1), (s0, v0), (s1, v0), (s1, v1)], [e, t, t, e])
            r0, r1 = ris[(i + k) % 3]
            q0, q1 = p[3], p[2]
            quad(
                out,
                3,
                [(q0[0], y, q0[2]), (q0[0], y1, q0[2]), (q1[0], y1, q1[2]), (q1[0], y, q1[2])],
                [(s0, r0), (s0, r1), (s1, r1), (s1, r0)],
                [(0.19, 0.18, 0.2), (0.1, 0.085, 0.09), (0.1, 0.085, 0.09), (0.19, 0.18, 0.2)],
            )
        # its side over the terrace by the upper half (from the tread down to the terrace), KH1's wall bricks
        e, e1 = min(((a, a1), (b, b1)), key=lambda q: np.hypot(q[0][0] + 7.3, q[0][2] + 12))
        o = A - B if e is a else B - A
        o = o / np.linalg.norm(o)
        if y > 1.1:
            q = [
                np.array((e[0], y, e[2])),
                np.array((e1[0], y, e1[2])),
                np.array((e1[0], 1.0, e1[2])),
                np.array((e[0], 1.0, e[2])),
            ]
            h = [((v[0] * 0.68 + v[2] * 0.73) / 5.2, -v[1] / 5.0) for v in q]
            c = [(0.2, 0.18, 0.2)] * 2 + [(0.12, 0.11, 0.12)] * 2
            up = np.cross(T_[3] - T_[0], T_[2] - T_[0])[1] > 0  # (the treads' own front)
            if (np.cross(q[1] - q[0], q[2] - q[0]) @ o > 0) != up:
                q, h, c = q[::-1], h[::-1], c[::-1]
            quad(out, 4, q, h, c)


def frame(ka, kb, ky, ta, tb, ty):
    """a fence between two places and heights put between two others: (from,to,turn,scale)"""
    ka, kb, ta, tb = map(np.array, (ka, kb, ta, tb))
    s = np.linalg.norm(tb - ta) / np.linalg.norm(kb - ka)
    sy = (ty[1] - ty[0]) / (ky[1] - ky[0])
    turn = np.degrees(np.arctan2(*(tb - ta)[::-1]) - np.arctan2(*(kb - ka)[::-1]))
    kc, tc = (ka + kb) / 2, (ta + tb) / 2
    return (kc[0], ky[0], kc[1]), (tc[0], ty[0], tc[1]), (turn + 180) % 360 - 180, (s, sy, s)


FA = ((2307, 2312, 2386, 2388, 2422, 2441), (19.38, 22.9), (23.6, 23.52), (2.3, 4.95))
FB = ((2232, 2234, 2251, 2271, 2334, 2352, 2368, 2384, 2507, 2572), (25.6, 26.0), (25.7, 30.06), (2.05, 3.85))
FC = ((2192, 2199, 2203, 2275, 2291, 2547), (23.9, 34.0), (26.0, 31.42), (2.0, 4.1))
r = lambda x, z: R4(x, z)
lerp = lambda a, b, f: tuple(np.array(a) + (np.array(b) - a) * f)
N = ((-4.9, -10.3), (1.5, -11.75))
E_ = ((11.75, -4.3), (12.48, 4.5))
S_ = ((3.3, 13.25), (-3.7, 11.36))
NE = ((4.66, -10.93), (9.2, -7.95))


def put_fences():
    """(the map's own three), (copies)"""
    h = 1.30  # (FC's lit side to the court: its ends the other way round)
    own = [
        ("fence n", FA, frame(*FA[1:], r(*N[0]), r(*N[1]), (2.2 + h, 4.75 + h))),
        ("fence e", FB, frame(*FB[1:], r(*lerp(*E_, 0)), r(*lerp(*E_, 0.56)), (1.65 + h, 3.95 + h))),
        ("fence s", FC, frame(*FC[1:], r(*lerp(*S_, 0.48)), r(*S_[0]), (2.3 + h, 4.75 + h))),
    ]
    cop = [
        (FB, frame(*FB[1:], r(*NE[0]), r(*NE[1]), (2.0 + h, 4.2 + h))),
        (FC, frame(*FC[1:], r(*lerp(*E_, 1)), r(*lerp(*E_, 0.6)), (1.95 + h, 4.6 + h))),
        (FB, frame(*FB[1:], r(*lerp(*S_, 0.53)), r(*lerp(*S_, 1)), (2.3 + h, 4.65 + h))),
    ]
    return own, cop


EARTH = [(lambda c: (c[:, 0] > 22) & (c[:, 2] > 26.5), "pumpkin stand"), (lambda c: c[:, 0] < 20.5, "court tree")]


def earth(d):
    """KH1's earth patches (picture 9) in its court's paving, carried with what stands in them: [(corners, their pieces)]"""
    from things import apply

    o = []
    for of, name in EARTH:
        m = (KT == 9) & (KP[:, :, 0].mean(1) > 17) & (KP[:, :, 2].mean(1) > 22) & of(KP.mean(1))
        o.append((apply(KP[m], *d[name][2:]), m))
    return o


def patch(out, E, at):
    for P, m in E:
        for p, u, c in zip(P, U[m], COL[m]):
            out[9].append(tuple((p[i][0], at(p[i]) + 0.035, p[i][2], *u[i], *c[i, :3]) for i in range(3)))


# behind the hairline between two of the bank's faces (picture 1) by the court's east rim, .06 under: x y z s t r g b
_c = lambda x, y, z, s, t, r, g, b: (x, y, z, s / 16384, t / 16384, r, g, b)
CRACK = [
    (
        _c(87.501, 1.315, -7.732, 3007.6, 16125, 0.378, 0.318, 0.354),
        _c(88.557, 1.863, -8.126, 4991.7, 16730.7, 0.438, 0.362, 0.392),
        _c(89.771, 2.615, -7.494, 7423.5, 18680.8, 0.520, 0.422, 0.447),
    ),
    (
        _c(87.501, 1.315, -7.732, 3007.6, 16125, 0.378, 0.318, 0.354),
        _c(89.771, 2.615, -7.494, 7423.5, 18680.8, 0.520, 0.422, 0.447),
        _c(88.2, 1.55, -6.9, 4200, 17500, 0.42, 0.35, 0.38),
    ),
]
RAMP = ((-13.55, 3.02, -6.19), (-7.30, 3.02, -12.0), (-3.38, -0.98, -7.77), (-9.72, -0.98, -1.94))
# Days's ramp below the fountain's terrace: KH1's four steps there drawn in its place (gen.py KH1_STEPS), not the ramp
FOUNTAIN_RAMP = ((5.414, -0.225, -9.004), (8.334, -0.062, -8.318), (9.062, 0.857, -11.217), (6.057, 0.902, -11.865))
