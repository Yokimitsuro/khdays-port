"""edge.py: Days's outline as `fence ... bodies` lines (room 0's units): where its play ends, whatever KH1 has there."""

import numpy as np
from nm_fit import R4
from heights import days_ground

# Days's walls about things KH1 has of its own (x0 z0 x1 z1), left out: KH1's stand there
PROPS = {
    0: [
        (-0.5, -6.5, 6.5, 0.5),
        (22, -1.5, 27, 4),
        (28.8, -3.6, 33.2, 0.9),
        (6, -17, 11, -13.5),
        (12, -21, 14.6, -19),
        (9.4, -36.47, 14.6, -32.4),
        (25.2, -41.2, 31.6, -35),
        (-2.8, 7.8, 0.3, 9.8),
        (-13.5, -7, -12, -5),
        (4.8, -12.2, 10, -9.8),
        (-8, -20.6, 9.6, -11.4),
    ],
    4: [(-55.4, 5.6, -52.6, 7.5)],
}


def walls(room):
    """[(a, b, y0, y1)]: each upright wall of Days's that stops a body, by its plan"""
    o = []
    tags = open("dcn%d.txt" % room).read().split("\n")
    for l in tags:
        w = l.split("#")[0].split()
        if not w or not w[0].startswith("wall"):
            continue
        if "nohit" in l or "gate" in l:
            continue
        v = [float(x) for x in w[2:]][:12]
        P = np.array(v[: len(v) // 3 * 3]).reshape(-1, 3)
        q = P[:, [0, 2]]
        d = np.hypot(*(q[:, None] - q[None]).transpose(2, 0, 1))
        i, j = np.unravel_index(d.argmax(), d.shape)
        if d[i, j] < 0.05:
            continue
        o.append((q[i], q[j], P[:, 1].min(), P[:, 1].max()))
    return o


def rims():
    """the rims as they are drawn (anew.RIM_), each stretch to its lower end's top: no wall stands over its floor"""
    import anew

    G = days_ground(0)
    o = []
    for r in anew.RIM_:
        b = anew.offset(r, 0.6)
        t = [anew.level_at(G, (x, y, z), (q[0], y, q[1])) for (x, z, f, y), q in zip(r, b)]
        for (p, h, f), (q, g, e) in (
            (((r[i][0], r[i][1]), t[i], r[i][2]), ((r[i + 1][0], r[i + 1][1]), t[i + 1], r[i + 1][2]))
            for i in range(len(r) - 1)
        ):
            k = max(1, int(np.ceil(abs(g - h) / 0.25)))
            for j in range(k):
                a_ = lambda u, v, w: u + (v - u) * w
                y1 = min(a_(h, g, j / k), a_(h, g, (j + 1) / k)) - 0.02
                y0 = min(a_(f, e, j / k), a_(f, e, (j + 1) / k)) - 0.3
                if y1 - y0 < 0.45:
                    continue
                o.append(
                    "fence %.2f %.2f %.2f %.2f %.2f %.2f seen"
                    % (y0, y1, *(a_(p[c], q[c], j / k) for c in (0, 1)), *(a_(p[c], q[c], (j + 1) / k) for c in (0, 1)))
                )
    return o


def unseen(room):
    """Days's invisible walls (kept by `keep nohit`): [(plan ends, foot)]"""
    o = []
    for l in open("dcn%d.txt" % room).read().split("\n"):
        w = l.split("#")[0].split()
        if not w or not w[0].startswith("wall") or "nohit" not in l:
            continue
        v = np.array([float(x) for x in w[2:]][:12])
        P = v[: len(v) // 3 * 3].reshape(-1, 3)
        q = P[:, [0, 2]]
        d = np.hypot(*(q[:, None] - q[None]).transpose(2, 0, 1))
        i, j = np.unravel_index(d.argmax(), d.shape)
        o.append((q[i], q[j], P[:, 1].min()))
    return o


_UP = {}
NEAR = 0.35  # (a drawn wall on the line; one further off has its own: drawn_wall_cameras, KH1's moved houses' own)


def drawn_upright(room):
    """the room's drawn upright faces (t<room>.txt, khdays-map-dump's, in the layout's units: run it first), as 2D footprints and
    their tops (room 4 draws banks of its own)"""
    if room not in _UP:
        from scipy.spatial import cKDTree

        F = []
        for l in open("t%d.txt" % room):
            w = l.split()
            if len(w) < 20 or "#cut" not in w[0]:
                continue
            v = np.array([[float(w[5 + 5 * k + j]) for j in range(3)] for k in range(3)])
            n = np.cross(v[1] - v[0], v[2] - v[0])
            if np.linalg.norm(n) < 1e-6 or abs(n[1]) / np.linalg.norm(n) > 0.6:
                continue
            F.append(v)
        F = np.array(F)
        c = F[:, :, [0, 2]].mean(1)
        r = np.linalg.norm(F[:, :, [0, 2]] - c[:, None], axis=2).max(1)
        _UP[room] = (F, cKDTree(c), r.max())
    return _UP[room]


def seg_dist(p, a, b):
    d = b - a
    t = np.clip(((p - a) @ d) / max(d @ d, 1e-12), 0, 1)
    return np.linalg.norm(p - (a + t * d))


def drawn_top(room, p, y0, d=None):
    """the top of what is drawn standing within 0.35 of plan point p, up from the lowest of it without a gap over 0.5 (a
    roof leaning over high above is none of it: house b's at 13.3 over its nook's 6.83); y0 if nothing"""
    F, T, R = drawn_upright(room)
    spans = []
    near = np.array(T.query_ball_point(p, R + NEAR), int)
    if len(near):  # (each face's nearest side, all at once)
        q = F[near][:, :, [0, 2]]
        e = np.roll(q, -1, 1) - q
        t = np.clip(((p - q) * e).sum(-1) / np.maximum((e * e).sum(-1), 1e-12), 0, 1)
        near = near[np.linalg.norm(p - (q + t[..., None] * e), axis=-1).min(1) < NEAR]
    for i in near:
        q = F[i][:, [0, 2]]
        if d is not None:  # (along the line, within 35 degrees: a house's side wall met at its corner is none of it)
            e = max((q[(k + 1) % 3] - q[k] for k in range(3)), key=np.linalg.norm)
            e = e / max(np.linalg.norm(e), 1e-9)
            if abs(e[0] * d[1] - e[1] * d[0]) > 0.57:
                continue
        spans.append((F[i][:, 1].min(), F[i][:, 1].max()))
    spans.sort()
    if not spans or spans[0][0] > min(y0, -0.28) + 5:
        return y0  # (nothing standing from the ground here: the room's 1 to 3.2)
    top = spans[0][1]
    for lo, hi in spans[1:]:
        if lo > top + 0.5:
            break
        top = max(top, hi)
    return max(top, y0)


def camera_split(room, y0, y1, c):
    """a Days wall line split where the camera meets it: up to what is drawn along it (KH1's camera meets drawn walls
    alone), bodies alone over that (the camera came in to 0.6 off the player against unseen walls to 50, 2026-12-21)"""
    S = []  # (point, top) along it, every 0.5 or less
    for a, b in zip(c, c[1:]):
        a, b = np.array(a), np.array(b)
        k = max(1, int(np.ceil(np.linalg.norm(b - a) / 0.5)))
        u = (b - a) / max(np.linalg.norm(b - a), 1e-9)
        S += [(a + (b - a) * i / k, u) for i in range(k)]
    S.append((np.array(c[-1]), S[-1][1]))
    tops = [min(y1, drawn_top(room, p, y0, u)) for p, u in S]
    S = [p for p, _ in S]
    o = []
    i = 0
    while i < len(S) - 1:  # runs of pieces whose tops (each the lower of its two ends') are within 0.1
        t = min(tops[i], tops[i + 1])
        j = i + 1
        while j < len(S) - 1 and abs(min(tops[j], tops[j + 1]) - t) < 0.1:
            t = min(t, tops[j + 1])
            j += 1
        o.append((S[i : j + 1], t))
        i = j
    return o


def drawn_wall_faces(room):
    """the camera's own walls on anew's drawn walls (both faces where both are seen), foot to top in pieces of 2 or less:
    KH1's camera meets its drawn walls, and Days's lines stand up to 2 off them (the lane by the clock house): with those
    the camera's alone above what is drawn, it went behind the drawn walls (2026-12-21). They stop attacks too (`attacks` on the same
    line: the same faces), which passed every wall drawn anew. In the entrance the path's walls go on up to 50 for the
    camera, as the user asked: it looked over them out of the back of the map"""
    import anew

    o = []
    for name, (pts, side, th, both, _) in anew.WALL.items():
        if name == "door top":
            pts = [(x, z, anew.DOOR_FOOT, t) for x, z, _, t in pts]  # (its door fills the doorway under it)
        if name == "west":
            import breach

            pts = breach.raised(pts)
        P = np.array(pts, float)
        lines = [P]
        if both:
            lines.append(np.hstack([anew.offset(pts, th * side), P[:, 2:]]))
        if both:
            R = lines[1]
            lines += [np.array([P[0], R[0]]), np.array([P[-1], R[-1]])]  # (its ends)
        for L in lines:
            for a, b in zip(L, L[1:]):
                k = max(1, int(np.ceil(np.hypot(*(b - a)[:2]) / 2)))
                for i in range(k):
                    p, q = a + (b - a) * i / k, a + (b - a) * (i + 1) / k
                    at = (p[0], p[1], q[0], q[1])
                    y0, y1 = min(p[2], q[2]) - 0.12, min(p[3], q[3])
                    o += ["fence %.2f %.2f %.2f %.2f %.2f %.2f %s" % (y0, y1, *at, w) for w in ("attacks", "camera")]
                    if room and L is not lines[min(1, len(lines) - 1)] and name in ("path n", "path s"):
                        o.append("fence %.2f 50 %.2f %.2f %.2f %.2f camera" % (y1, *at))
    return o


CREST = 4.0  # (how far out on the grass the entrance's camera wall stands)


def bank(G):
    """the court's grass bank (anew.grass's own faces, G its Geo) for the camera alone, and a wall for it from the floor to 50
    along it, 4 out from the paving's edge between the path's two walls: it went through the grass and out of the map"""
    import anew

    P = G.dump()
    T = np.array(G.F[1])
    c = P[T].mean(1)[:, [0, 2]]
    m = (anew.seg_dist(c, anew.COURT, False) < CREST + 3) & ~anew.inside_many(c, anew.COURT) & (c[:, 0] > 58)
    o = ["  ".join("%.2f %.2f %.2f" % tuple(P[i]) for i in t) for t in T[m]]
    n, s = anew.WALL["path n"][0][0][:2], anew.WALL["path s"][0][-1][:2]
    q = anew.offset(anew.COURT, CREST)
    if anew.inside_many([q[4]], anew.COURT)[0]:
        q = anew.offset(anew.COURT, -CREST)
    return (
        ["# the court's grass bank, for the camera, and behind its crest a wall for it alone"]
        + ["camera_bank " + "  ".join(o[i : i + 2]) for i in range(0, len(o), 2)]
        + ["fence 1.2 50 " + " ".join("%.2f %.2f" % tuple(v) for v in [n, *q, s]) + " camera"]
    )


def inner_banks(G):
    """the square's own grass (the mound by the graveyard, the lane's banks) for the camera"""
    import anew

    P = G.dump()
    T = np.array(G.F[1])
    T = T[anew.inside_many(P[T].mean(1)[:, [0, 2]], anew.OUT)]
    o = ["  ".join("%.2f %.2f %.2f" % tuple(P[i]) for i in t) for t in T]
    return ["# the grass inside the walls, for the camera"] + [
        "camera_bank " + "  ".join(o[i : i + 2]) for i in range(0, len(o), 2)
    ]


# KH1's trees, pumpkin lamps on their poles and guillotine, as moved (x0 z0 x1 z1): the camera passes them (the user, 2026-12-21)
PASS = [
    ("guillotine", 6.6, -16.6, 10.3, -14),
    ("rim lamp", 12.4, -20.8, 14.4, -18.8),
    ("north lamp", -9.1, -22.7, -7.1, -20.7),
    ("court lamp", -2.3, 7.8, 0.1, 9.1),
    ("well lamp", 30.2, -2, 31.6, 0),
    ("pumpkin stand", 82.3, -18.5, 86.2, -14.5),
    ("path lamp 1", 45.6, 8.7, 47, 11),
    ("path lamp 2", 65.4, 0.8, 66.7, 3),
    ("path lamp 3", 51.2, -2.7, 53.5, 0),
    ("court tree", 63.9, -14.4, 70.1, -8.6),
    ("trees", 2.7, -33.4, 6.5, -28.9),
    ("", 4.9, -39.7, 6.2, -35.6),
    ("", 18.5, -36, 22.7, -34.4),
]


def passes():
    return [
        "# the camera passes KH1's trees, its pumpkin lamps on poles and its guillotine (bodies and attacks do not)"
    ] + ["drop %s %s %s %s camera" % b[1:] for b in PASS]


def fences(room, G=None):
    U = unseen(room)

    def under_unseen(a, b, top):  # a low wall with an invisible one on it: without it a body goes under that
        return any(
            abs(f - top) < 0.3 and min(abs(p - a).max() + abs(q - b).max(), abs(p - b).max() + abs(q - a).max()) < 0.1
            for p, q, f in U
        )

    E = []
    for a, b, y0, y1 in walls(room):
        if any(
            x0 <= min(a[0], b[0]) and max(a[0], b[0]) <= x1 and z0 <= min(a[1], b[1]) and max(a[1], b[1]) <= z1
            for x0, z0, x1, z1 in PROPS[room]
        ):
            continue
        if y1 < (3.7 if room == 0 else 1.5) and not under_unseen(a, b, y1):
            continue  # (a step or rim: below)
        E.append((a, b, y0, y1))
    # one line for walls on the same plan (stacked, or a quad's two triangles)
    M = {}
    for a, b, y0, y1 in E:
        k = tuple(sorted((tuple(a.round(2)), tuple(b.round(2)))))
        u = M.get(k, (y0, y1))
        M[k] = (min(y0, u[0]), max(y1, u[1]))
    left = dict(M)
    lines = []
    while left:
        (a, b), (y0, y1) = left.popitem()
        c = [a, b]
        go = True
        while go:
            go = False
            for (p, q), (u0, u1) in list(left.items()):
                if abs(u0 - y0) > 0.8 or abs(u1 - y1) > 8:
                    continue
                for s, t in ((p, q), (q, p)):
                    if np.hypot(c[-1][0] - s[0], c[-1][1] - s[1]) < 0.03:
                        c.append(t)
                        left.pop((p, q))
                        go = True
                        break
                    if np.hypot(c[0][0] - s[0], c[0][1] - s[1]) < 0.03:
                        c.insert(0, t)
                        left.pop((p, q))
                        go = True
                        break
                if go:
                    y0 = min(y0, u0)
                    y1 = max(y1, u1)
                    break
        lines.append((y0, y1, c))
    o = []
    for y0, y1, c in lines:
        # Days's clock house front (its doorway, x 26.9-27.3 from 4.73, the walls beside it and over it) stands 0.2-1 out
        # from KH1's drawn front, before its pumpkin tapestry; KH1's own front collision is behind the tapestry, which
        # has none: jumps on the steps met Days's unseen, the tapestry seemed solid (2026-12-20, rounds 4 and 5)
        if all(26.1 < p[0] < 28.8 and -14.8 < p[1] < -7.3 for p in c) and (y1 < 5.3 or room == 0):
            continue
        if room:
            c = [tuple(R4(*p)) for p in c]
            y0 += 1.30078
            y1 += 1.30078  # (into the layout's units, as the drawing's)
        for P, t in camera_split(room, y0, y1, c):
            if t > y0 + 0.05:
                o.append("fence %.2f %.2f " % (y0, t) + " ".join("%.2f %.2f" % tuple(p) for p in P) + " seen")
            if t < y1 - 0.05:
                o.append("fence %.2f %.2f " % (t, y1) + " ".join("%.2f %.2f" % tuple(p) for p in P) + " bodies")
    if room == 0:
        o += ["# the rims of the square"] + rims()
    return (
        o
        + ["# the drawn walls' faces, for attacks and the camera"]
        + drawn_wall_faces(room)
        + (bank(G) if room and G else inner_banks(G) if G else [])
        + passes()
    )
