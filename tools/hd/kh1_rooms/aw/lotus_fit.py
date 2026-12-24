"""Wonderland's room 3 (aw_04, collision #9) on KH1's aw00_04: both settings files from one table of pieces.

Reads (../make.py makes it) KH1's map, groups efb5, as it is drawn unfitted (lotus.txt). Places below: KH1's in that old frame's room units (`F`), Days's in the room's own.
"""

import collections, os, struct
from pathlib import Path
import numpy as np

OLD = dict(s=(1.049,) * 3, t=(-11.64, 0, -0.83))
NEW = dict(s=(1.0353571, 1.1597744, 1.05675), t=(-12.026, 0, -0.785))
from lib import MADE, data


def toroom(p, f):
    p = np.asarray(p, float)
    s, t = f["s"], f["t"]
    return np.stack([s[2] * p[..., 2] + t[0], s[1] * p[..., 1] + t[1], -s[0] * p[..., 0] + t[2]], -1)


def tomap(q, f):
    q = np.asarray(q, float)
    s, t = f["s"], f["t"]
    return np.stack([-(q[..., 2] - t[2]) / s[0], (q[..., 1] - t[1]) / s[1], (q[..., 0] - t[0]) / s[2]], -1)


def read(path):
    out = []
    for line in open(path):
        w = line.split()
        if len(w) > 19 and w[3] == "1":
            out.append((int(w[1]), int(w[2]), toroom(np.array(w[5:20], float).reshape(3, 5)[:, :3], OLD)))
    return out


def comps(T, eps=3e-3):
    ids, par = {}, []

    def f(i):
        while par[i] != i:
            par[i] = par[par[i]]
            i = par[i]
        return i

    owner = []
    for t in T:
        k = []
        for p in t:
            q = tuple(np.round(p / eps).astype(int))
            if q not in ids:
                ids[q] = len(par)
                par.append(ids[q])
            k.append(ids[q])
        a = f(k[0])
        par[f(k[1])] = a
        par[f(k[2])] = a
        owner.append(k[0])
    G = collections.defaultdict(list)
    for i, o in enumerate(owner):
        G[f(o)].append(i)
    return list(G.values())


DUMP = read("lotus.txt")
used = np.zeros(len(DUMP), bool)
g = lambda v: f"{v:.4f}".rstrip("0").rstrip(".") if abs(v) > 5e-5 else "0"
draw, solid, kept_boxes = [], [], []


def box_words(a, b, pad=0.012):
    m = tomap(np.array([a, b], float), OLD)
    lo, hi = m.min(0) - pad, m.max(0) + pad
    return " ".join(g(v) for v in (*lo, *hi))


def part(
    note,
    loose,
    tex,
    src,
    dst,
    scale,
    knots=None,
    near=None,
    group=None,
    coll=True,
    gone=False,
    cbox=None,
    apart=(),
    pins=(),
    cpins=None,
    tall=None,
):
    """The joined pieces of `tex` wholly in `loose` (F: x0 y0 z0 x1 y1 z1; `near`: with a middle within near[2] of
    near[:2]) moved as one: F place `src` to the room's `dst`, sized `scale` (room x y z against F's sizes)."""
    I = [i for i, r in enumerate(DUMP) if r[0] in tex and not used[i]]
    T = [DUMP[i][2] for i in I]
    a, b = np.array(loose[:3]), np.array(loose[3:])
    mine, other = [], []
    for c in comps(T):
        v = np.concatenate([T[i] for i in c])
        lo, hi = v.min(0), v.max(0)
        mid = (lo + hi) / 2
        ok = (lo >= a - 1e-3).all() and (hi <= b + 1e-3).all() and (group is None or DUMP[I[c[0]]][1] == group)
        ok = ok and (near is None or np.hypot(mid[0] - near[0], mid[2] - near[1]) < near[2])
        (mine if ok else other).append((c, lo, hi))
    assert mine, note
    lo, hi = np.min([m[1] for m in mine], 0), np.max([m[2] for m in mine], 0)
    stray = [o for o in other if (o[1] >= lo - 0.01).all() and (o[2] <= hi + 0.01).all()]
    if stray:
        print("STRAY", note, [(len(o[0]), o[1].round(2), o[2].round(2), DUMP[I[o[0][0]]][:2]) for o in stray])
    for m in mine:
        for i in m[0]:
            used[I[i]] = True
    ms, md = tomap(src, OLD), tomap(dst, NEW)
    k = [
        scale[2] * OLD["s"][0] / NEW["s"][0],
        scale[1] * OLD["s"][1] / NEW["s"][1],
        scale[0] * OLD["s"][2] / NEW["s"][2],
    ]
    body = " ".join(g(v) for v in (*ms, *md)) + " 0 scale " + " ".join(g(v) for v in k)
    flat = body
    if tall:  # (the drawing's own height against the collision's, no knots with it)
        assert not knots
        body = (
            " ".join(g(v) for v in (*ms, *md))
            + " 0 scale "
            + " ".join(g(v) for v in (k[0], k[1] * tall / scale[1], k[2]))
        )
    for ax, pairs in (knots or {}).items():  # (room axis, places after the move -> where they go)
        i = {"x": 0, "y": 1, "z": 2}[ax]
        pts = []
        for p in pairs:
            q = [[0, 0, 0], [0, 0, 0]]
            q[0][i], q[1][i] = p
            m = tomap(np.array(q, float), NEW)
            j = {0: 2, 1: 1, 2: 0}[i]
            pts.append((m[0][j], m[1][j]))
        pts.sort()
        body += " knots " + "xyz"[{0: 2, 1: 1, 2: 0}[i]] + " " + " ".join(f"{g(p)} {g(q)}" for p, q in pts)
    # (room places x z after the move and its knots -> where they go; `cpins` the collision's own)
    pinned = lambda P: (
        " pins "
        + " ".join(
            g(v) for a, b in P for v in (*tomap((a[0], 0, a[1]), NEW)[[0, 2]], *tomap((b[0], 0, b[1]), NEW)[[0, 2]])
        )
        if P
        else ""
    )
    cbody = (flat if tall else body) + pinned(cpins if cpins is not None else pins)
    if not os.environ.get("NOPINS"):
        body += pinned(pins)
    ap = (
        " apart " + " ".join(f"{g(tomap((x, 0, z), OLD)[0])} {g(tomap((x, 0, z), OLD)[2])}" for x, z in apart)
        if apart
        else ""
    )
    tail = " gone" if gone else ""
    draw.append(f"# {note}\nmove_part {box_words(lo, hi)} {body} joined{tail} tex " + " ".join(map(str, sorted(tex))))
    if coll:
        c = cbox or (*lo, *hi)
        solid.append(f"# {note}\nmove_part {box_words(c[:3], c[3:], 0.03)} {cbody} joined{tail}{ap}")
    return lo, hi


# --- the ledges (their collision's top on Days's), each kept at its size and run on behind the wall it stands at
LEAF = {4, 5, 17, 28}
part(
    "north-west ledge",
    (-19.95, 5.3, -15.5, -13.5, 10.7, -10.8),
    LEAF,
    (-13.59, 7.72, -10.93),
    (-14.55, 8.18, -10.45),
    (1.12, 1.15, 1.07),
    {"y": [(2, 2), (8.18, 8.18), (11.5, 11.2)]},
)  # (as wide as runs it on into the crown: its round end stood out before a slot; F12, 2026-12-18)
part(
    "west ledge (gate 28)",
    (-20.0, 6.9, 1.3, -15.6, 10.1, 9.9),
    LEAF,
    (-15.67, 9.68, 5.61),
    (-17.1, 9.95, 4.67),
    (1, 0.75, 0.97),
    tall=1.01,
)  # (its drawn underside on its collision's, which a shadow glob hangs from: group 33)
part(
    "south-east ledge (gate 5)",
    (16.6, 6.0, 11.0, 22.0, 9.0, 13.95),
    LEAF,
    (16.73, 8.4, 11.09),
    (18.3, 8.73, 11.42),
    (1, 0.8, 0.98),
)
part(
    "bush",
    (-11.1, 5.2, -12.4, -6.5, 7.05, -7.6),
    LEAF,
    (-8.79, 6.67, -10.0),
    (-6.0, 7.29, -9.85),
    (0.8, 1.0, 1.0),
    {"y": [(5, 5), (7.29, 7.29), (7.75, 7.43)]},  # (its dome kept under the top, 7.48, of the pad it runs under)
    # (its back corner run in under the crown as Days's does: the floor showed between them)
    pins=[
        ((-6.9, -10.9), (-7.8, -11.4)),
        ((-6.3, -11.65), (-7.3, -12.3)),
        ((-7.3, -10.0), (-7.8, -10.2)),
        ((-5.8, -12.2), (-6.2, -12.4)),
        *(
            ((x, z), (x, z))
            for x, z in ((-4.75, -12.2), (-3.95, -11.1), (-3.95, -10.4), (-5.0, -9.2), (-6.0, -7.95), (-7.3, -8.2))
        ),
    ],
    cpins=(),
)
part(
    "the fruit on the trunk's ledge, none in Days",
    (-4.2, 8.3, 2.5, -3.35, 9.3, 3.45),
    {32},
    (0, 0, 0),
    (0, 0, 0),
    (1, 1, 1),
    group=5,
    gone=True,
)
part(
    "trunk's ledge",
    (-6.4, 6.0, 0.2, -1.1, 9.3, 5.7),
    LEAF,
    (-3.74, 8.41, 2.94),
    (-4.6, 8.5, 3.77),
    (0.89, 0.94, 0.955),
    group=5,
)
# --- the trunk, its doorway's sill on Days's (gate 29), and its branch between the two
part(
    "trunk",
    (-9.95, -0.1, -3.7, -4.5, 12.4, 2.05),
    {20},
    (-9.87, 0, -3.65),
    (-10.76, 0, -4.2),
    (1.183, 1, 1.0),
    {"y": [(0, 0), (7.28, 8.04), (10.07, 11.33), (12.27, 13.75), (12.59, 13.92)]},
    group=5,
    # its doorway 0.35 east onto Days's door, its corners kept
    pins=[
        ((-8.0, -3.6), (-7.65, -3.95)),
        *(
            ((x, z), (x, z))
            for x, z in (
                (-10.0, -3.0),
                (-10.55, -1.2),
                (-9.45, 0.75),
                (-7.2, 1.3),
                (-5.2, 0.2),
                (-4.7, -1.75),
                (-5.9, -3.5),
            )
        ),
    ],
)
part(
    "trunk's branch",
    (-6.0, 3.4, 0.4, -2.6, 6.9, 4.1),
    {20},
    (-5.95, 3.47, 0.47),
    (-6.33, 3.3, -0.05),
    (0.83, 1.15, 1.36),
    group=5,
)
# --- the lily pads: F stem, Days's stem and collision top, its hexagon's reach
PADS = [
    ((12.39, 8.66), (14.18, 10.70), 8.26, 4.09),
    ((8.23, 4.47), (10.36, 6.28), 7.69, 4.06),
    ((4.01, 4.41), (4.46, 5.27), 7.09, 3.5),
    ((-0.26, 6.66), (-0.3, 6.46), 6.49, 3.7),
    ((-0.12, 10.81), (-0.37, 11.13), 5.96, 3.6),
    ((4.05, -7.96), (5.40, -6.78), 6.25, 4.05),
    ((6.78, -13.19), (7.50, -12.68), 5.53, 3.65),
    ((14.25, -12.79), (15.31, -12.14), 6.54, 3.25),
    ((20.67, -14.34), (21.04, -14.63), 7.90, 3.94),
    ((-1.94, -5.87), (-1.21, -5.75), 6.97, 3.9),
    ((-5.85, -8.29), (-5.20, -7.18), 7.48, 3.3),
    ((-8.29, -6.18), (-7.92, -6.37), 8.25, 2.75),
    ((-12.65, -6.09), (-12.25, -6.92), 7.46, 3.6),
    ((-16.88, -8.13), (-17.20, -9.04), 6.75, 3.7),
    ((-7.19, -14.13), (-6.14, -14.13), 5.86, 3.5),
    ((-19.16, 2.45), (-19.80, 2.37), 5.14, 3.6),
    ((-8.56, 4.43), (-9.42, 4.47), 6.58, 3.75),
    ((-10.28, 12.97), (-10.60, 13.07), 5.50, 3.6),
]
GONE = [(12.56, 12.85), (-19.16, -12.61)]  # KH1's own, none in Days
PAD, STEM = {0, 27, 40}, {11}
I = [i for i, r in enumerate(DUMP) if r[0] in PAD]
pad_boxes = []
for c in comps([DUMP[i][2] for i in I]):
    v = np.concatenate([DUMP[I[i]][2] for i in c])
    pad_boxes.append((v.min(0), v.max(0)))
S = [i for i, r in enumerate(DUMP) if r[0] in STEM]
stems = []
for c in comps([DUMP[S[i]][2] for i in range(len(S))]):
    v = np.concatenate([DUMP[S[i]][2] for i in c])
    stems.append((v.min(0), v.max(0)))


def pad_of(x, z):
    sb = min(stems, key=lambda b: np.hypot((b[0] + b[1])[0] / 2 - x, (b[0] + b[1])[2] / 2 - z))
    pb = min(
        (b for b in pad_boxes if b[0][0] < x < b[1][0] and b[0][2] < z < b[1][2]),
        key=lambda b: np.hypot((b[0] + b[1])[0] / 2 - x, (b[0] + b[1])[2] / 2 - z),
    )
    return sb, pb


# KH1's own collision faces, for the tops and for which face is whose
def kh1_faces():
    d = Path(data("aw/aw00_04.bin")).read_bytes()
    for k in range(12):
        off, _ = struct.unpack_from("<II", d, 0x10 + 8 * k)
        if struct.unpack_from("<I", d, off)[0] == 0x48:
            break
    h = struct.unpack_from("<18I", d, off)
    V = np.frombuffer(d, "<f4", h[3] // 12 * 3, off + h[2]).reshape(-1, 3)
    for f in range(h[7] // 20):
        p = off + h[6] + 20 * f
        c = struct.unpack_from("<4h", d, p)
        yield (
            d[p + 10],
            d[p + 11],
            struct.unpack_from("<I", d, p + 16)[0],
            toroom(np.array([V[i] for i in c if i >= 0]) * [0.01, -0.01, -0.01], OLD),
        )


FACES = list(kh1_faces())
tops = [(v, fl) for tr, gr, fl, v in FACES if fl in (0x1C1400, 0x1C1000)]
pins, order = [], []
for (x, z), (dx, dz), top, reach in PADS:
    sb, pb = pad_of(x, z)
    mine = [v for v, _ in tops if (v.min(0) >= pb[0] - 0.02).all() and (v.max(0) <= pb[1] + 0.02).all()]
    t = np.concatenate(mine)
    near = t[np.argsort(np.hypot(t[:, 0] - x, t[:, 2] - z))[:4]]
    at = float(np.median(near[:, 1]))
    r = np.hypot(t[:, 0] - x, t[:, 2] - z).max()
    order.append([x, z, dx, dz, top, 0.909 * reach / r, at, sb, pb, r])
    pins.append((x, z, dx, dz))
for x, z, dx, dz, top, s, at, sb, pb, r in order:
    knots = None
    if pb[0][2] < -15.3 and dz + s * (pb[0][2] - z) > -15.35:  # (cut off at the north wall: the cut edge kept past it)
        edge = dz + s * (pb[0][2] - z)
        knots = {"z": [(edge, -15.4), (dz, dz), (dz + 9, dz + 9)]}
    longer = 1.1 if (dx, dz) == (-5.20, -7.18) else 1  # (to the trunk as Days's: else a body is caught between the two)
    part(
        f"lily pad ({dx} {dz}), top {top}, {s:.2f} its size",
        (*(pb[0] - 0.02), *(pb[1] + 0.02)),
        PAD,
        (x, at, z),
        (dx, top, dz),
        (s, s, s * longer),
        knots,
        near=((pb[0] + pb[1])[0] / 2, (pb[0] + pb[1])[2] / 2, 0.1),
    )
    h = sb[1][1]
    newh = top - s * (at - h)
    part(
        "its stem",
        (*(sb[0] - 0.02), *(sb[1] + 0.02)),
        STEM,
        (x, 0, z),
        (dx, 0, dz),
        (s, newh / h, s),
        near=((sb[0] + sb[1])[0] / 2, (sb[0] + sb[1])[2] / 2, 0.1),
        coll=False,
    )
for x, z in GONE:
    sb, pb = pad_of(x, z)
    part(
        "KH1's own lily pad, none in Days",
        (*(pb[0] - 0.02), *(pb[1] + 0.02)),
        PAD,
        (x, 0, z),
        (x, 0, z),
        (1, 1, 1),
        near=((pb[0] + pb[1])[0] / 2, (pb[0] + pb[1])[2] / 2, 0.1),
        gone=True,
    )
    part(
        "its stem",
        (*(sb[0] - 0.02), *(sb[1] + 0.02)),
        STEM,
        (x, 0, z),
        (x, 0, z),
        (1, 1, 1),
        near=((sb[0] + sb[1])[0] / 2, (sb[0] + sb[1])[2] / 2, 0.1),
        gone=True,
        coll=False,
    )
part(
    "its tuft and shade", (-20.5, -0.1, -13.95, -17.8, 3.2, -11.3), {37, 15}, (0, 0, 0), (0, 0, 0), (1, 1, 1), gone=True
)
# --- the mushrooms (cap, ring and stem): F middle, size, top; Days's
MUSH = {9, 10, 12, 18, 29}
for (x, z), w, t, (dx, dz), dw, dt in [
    ((-18.84, 10.88), 1.36, 1.72, (-19.15, 12.33), 2.1, 2.06),
    ((-18.97, 6.57), 2.33, 2.93, (-18.86, 8.05), 2.72, 3.76),
    ((-14.58, 12.83), 2.39, 3.1, (-14.95, 12.02), 2.74, 3.76),
    ((-4.28, -12.28), 1.28, 1.68, (-3.12, -10.97), 2.05, 2.04),
    ((-3.65, -14.52), 2.37, 3.1, (-2.47, -13.48), 2.72, 3.75),
]:
    part(
        f"mushroom ({dx} {dz})",
        (x - w / 2 - 0.1, -0.01, z - w / 2 - 0.1, x + w / 2 + 0.1, t + 0.05, z + w / 2 + 0.1),
        MUSH,
        (x, 0, z),
        (dx, 0, dz),
        (dw / w, dt / t, dw / w),
    )
    pins.append((x, z, dx, dz))
for x, z, w, t in ((10.14, 12.6, 1.28, 1.7), (12.28, 10.75, 2.75, 3.5), (-10.48, -13.96, 3.1, 0.75)):
    part(
        "KH1's own mushroom, none in Days",
        (x - w / 2 - 0.1, -0.01, z - w / 2 - 0.1, x + w / 2 + 0.1, t, z + w / 2 + 0.1),
        MUSH,
        (x, 0, z),
        (x, 0, z),
        (1, 1, 1),
        gone=True,
    )
# --- the trees' crowns
CROWN = {4, 5, 6, 17, 20, 28}
# their collision's outlines (where the sizes below put KH1's leaves at the pads' heights, y 7 to 10) bent onto Days's leaves
NW = [
    ((-8.2, -4.3), (-8.75, -4.7)),
    ((-9.5, -4.05), (-9.7, -4.7)),
    ((-10.6, -4.3), (-10.5, -4.65)),
    ((-12.0, -3.55), (-12.3, -3.75)),
    ((-14.2, -4.0), (-13.9, -4.5)),
    ((-15.5, -5.3), (-15.2, -5.4)),
    ((-15.9, -6.7), (-15.25, -6.8)),
    ((-15.7, -8.1), (-15.25, -8.3)),
    ((-16.3, -9.6), (-15.7, -9.7)),
    ((-16.3, -11.2), (-16.4, -11.2)),
    ((-7.5, -5.7), (-8.0, -5.8)),
    ((-7.45, -7.4), (-8.1, -7.6)),
    ((-8.2, -9.05), (-7.7, -8.9)),
    ((-7.05, -9.8), (-7.0, -9.9)),
    ((-6.8, -10.9), (-6.7, -10.9)),
    ((-7.2, -12.1), (-7.0, -12.1)),
    ((-8.4, -6.8), (-8.95, -6.9)),
    ((-9.3, -4.75), (-9.6, -5.15)),
    ((-14.4, -6.3), (-14.0, -6.3)),
    *(
        ((x, z), (x, z))
        for x, z in ((-6.7, -13.9), (-7.1, -15.28), (-8.4, -15.28), (-15.4, -15.28), (-16.5, -15.28), (-10.5, -8.3))
    ),
]
SE = [
    ((-1.1, 12.7), (-1.75, 12.7)),
    ((-0.3, 11.0), (-1.8, 10.8)),
    ((1.15, 9.85), (-1.25, 9.3)),
    ((0.6, 8.3), (-1.15, 8.0)),
    ((1.05, 6.4), (-0.45, 6.2)),
    ((2.5, 5.1), (0.4, 4.9)),
    ((3.4, 3.4), (2.9, 3.1)),
    ((5.6, 2.85), (5.4, 2.8)),
    ((7.5, 2.9), (7.6, 3.3)),
    ((9.0, 2.3), (9.3, 3.0)),
    ((11.2, 2.4), (11.5, 2.8)),
    ((13.5, 3.1), (12.8, 3.6)),
    ((14.4, 3.9), (13.3, 4.7)),
    ((14.7, 4.9), (13.8, 5.7)),
    ((14.95, 8.0), (14.85, 8.2)),
    ((14.2, 10.6), (14.5, 10.6)),
    ((13.9, 13.3), (14.3, 13.3)),
    ((2.2, 6.8), (1.3, 6.6)),
    ((1.7, 9.9), (0.2, 9.6)),
    ((4.3, 10.5), (3.6, 10.4)),
    ((1.1, 13.71), (0.5, 13.71)),
    ((3.0, 13.5), (2.7, 13.5)),
    ((-2.1, 13.71), (-2.1, 13.71)),
    ((14.8, 13.71), (14.9, 13.71)),
    *(((x, z), (x, z)) for x, z in ((8.0, 6.2), (11.8, 5.2), (12.5, 10.0), (8.0, 13.71))),
]
# what is drawn, on to 0.2 short of Days's invisible walls (lotus/outline.py): its own leaves stop up to 2 before them, and
# a body was stopped in front of nothing (F12, 2026-12-18); about the trunk's door as Days's leaves, clear of it
NW_DRAWN = [
    ((-8.2, -4.3), (-8.75, -4.7)),
    ((-9.5, -4.05), (-9.7, -4.6)),
    ((-11.13, -4.01), (-11.1, -3.85)),
    ((-12.53, -3.62), (-12.53, -3.6)),
    ((-14.2, -4.04), (-13.93, -4.5)),
    ((-15.47, -5.32), (-15.33, -5.45)),
    ((-15.83, -6.92), (-15.65, -7.0)),
    ((-15.87, -8.57), (-15.97, -8.56)),
    ((-16.19, -10.09), (-16.3, -10.12)),
    ((-16.35, -11.53), (-16.6, -11.6)),
    ((-7.5, -5.7), (-7.95, -5.8)),
    ((-7.51, -7.11), (-7.65, -7.2)),
    ((-7.65, -9.0), (-7.0, -8.9)),
    ((-6.6, -10.0), (-6.68, -10.0)),
    ((-6.55, -11.3), (-6.65, -11.4)),
    ((-6.4, -13.2), (-6.6, -13.2)),
    ((-8.4, -6.8), (-8.7, -6.9)),
    ((-9.3, -4.75), (-9.6, -5.15)),
    ((-14.4, -6.3), (-14.2, -6.3)),
    ((-15.1, -12.75), (-16.45, -12.9)),
    ((-15.3, -14.0), (-16.4, -14.0)),
    ((-15.5, -15.28), (-16.3, -15.28)),
    ((-14.4, -12.9), (-15.4, -12.9)),
    *(((x, z), (x, z)) for x, z in ((-7.1, -15.28), (-8.4, -15.28), (-10.5, -8.3))),
]
SE_DRAWN = [
    ((-1.1, 12.7), (-1.95, 12.7)),
    ((-0.53, 11.52), (-1.92, 11.87)),
    ((1.15, 9.82), (-1.86, 9.97)),
    ((0.78, 8.76), (-1.4, 8.52)),
    ((0.8, 7.56), (-0.95, 7.06)),
    ((1.13, 6.39), (-0.49, 5.6)),
    ((2.01, 5.6), (-0.04, 4.15)),
    ((2.65, 4.84), (0.6, 2.85)),
    ((3.1, 3.99), (1.99, 2.6)),
    ((3.97, 3.22), (3.56, 2.51)),
    ((5.28, 2.84), (5.14, 2.41)),
    ((6.77, 2.83), (6.71, 2.32)),
    ((8.24, 2.58), (8.28, 2.4)),
    ((11.2, 2.4), (11.15, 2.9)),
    ((13.5, 3.1), (13.3, 3.65)),
    ((14.4, 3.9), (13.85, 4.3)),
    ((14.7, 4.9), (14.2, 5.3)),
    ((14.95, 8.0), (14.8, 8.0)),
    ((14.2, 10.6), (14.4, 10.6)),
    ((13.9, 13.3), (14.2, 13.3)),
    ((2.2, 6.8), (0.7, 6.3)),
    ((1.7, 9.9), (-0.9, 9.9)),
    ((4.3, 10.5), (3.4, 10.4)),
    ((1.1, 13.71), (0.2, 13.71)),
    ((3.0, 13.5), (2.5, 13.5)),
    ((-2.1, 13.71), (-2.1, 13.71)),
    ((14.8, 13.71), (14.9, 13.71)),
    *(((x, z), (x, z)) for x, z in ((8.0, 6.2), (11.8, 5.2), (12.5, 10.0), (8.0, 13.71))),
]
part(
    "north-west tree",
    (-16.8, 4.3, -16.2, -6.6, 12.7, -3.0),
    CROWN,
    (-16.32, 5.14, -15.52),
    (-16.75, 5.5, -15.29),
    (1.115, 1.1302, 0.963),
    pins=NW_DRAWN,
    cpins=NW,
)
part(
    "south-east tree",
    (-2.95, 4.5, 1.5, 12.0, 12.7, 14.4),
    CROWN,
    (-2.72, 4.66, 13.86),
    (-2.1, 4.684, 13.72),
    (1.2, 1.1645, 0.965),
    pins=SE_DRAWN,
    cpins=SE,
)
# --- the rock, the stump's picture, the lake and its flat pads
part("rock", (17.5, -0.1, 1.1, 21.1, 2.4, 4.4), {23, 15}, (18.92, 0, 2.42), (17.9, 0, 3.77), (0.7, 1.02, 0.72), group=4)
part(
    "stump",
    (16.6, -0.1, -12.4, 22, 1, -5.9),
    {16},
    (21.93, 0, -9.155),
    (21.8, 0, -8.045),
    (0.975, 1.075, 0.888),
    coll=False,
)
L = [r for r in DUMP if r[0] == 31]
lv = np.concatenate([r[2] for r in L])
print("lake", lv.min(0).round(2), lv.max(0).round(2))
part(
    "lake",
    (*(lv.min(0) - 0.05), *(lv.max(0) + 0.05)),
    {31},
    (lv[:, 0].max(), 0, lv[:, 2].max()),
    (21.8, 0, 13.72),
    (7.03 / np.ptp(lv[:, 0]), 1, 8.69 / np.ptp(lv[:, 2])),
    coll=False,
)
part("flat pad", (13.2, -0.1, 9.2, 17.0, 0.1, 12.8), {3}, (15.12, 0, 11.01), (16.2, 0, 11.2), (1, 1, 1), coll=False)
part("flat pad", (14.1, -0.1, 6.8, 17.3, 0.1, 10.1), {3}, (15.68, 0, 8.46), (16.6, 0, 9.0), (0.95, 1, 0.95), coll=False)
# --- the doorways' pictures and the leaves beside them; the south one none of Days's
DOOR = {36, 39}
part(
    "west doorway (gate 7)",
    (-20.1, -0.1, -2.0, -19.9, 3.3, 0.4),
    DOOR,
    (-20.03, 0, -0.83),
    (-20.48, 0, -1.975),
    (1, 1.1056, 1.0),
    coll=False,
)
part(
    "west ledge's doorway (gate 28)",
    (-20.1, 9.3, 6.4, -19.9, 12.65, 8.7),
    DOOR,
    (-20.03, 9.41, 7.56),
    (-20.48, 9.9, 7.2),
    (1, 1.1, 0.95),
    coll=False,
)
part(
    "east doorway (gate 6)",
    (21.8, -0.1, -6.2, 22.0, 3.3, -3.8),
    DOOR,
    (21.93, 0, -5.02),
    (21.79, 0, -4.26),
    (1, 1.1056, 1.0),
    coll=False,
)
part(
    "south-east ledge's doorway (gate 5)",
    (18.5, 8.3, 13.8, 20.95, 11.6, 13.95),
    DOOR,
    (20.88, 8.39, 13.86),
    (21.75, 8.68, 13.71),
    (0.92, 1.1, 1),
    coll=False,
)
part(
    "north-east pad's doorway (gate 22)",
    (18.9, 7.2, -15.6, 21.6, 10.6, -15.4),
    DOOR,
    (21.55, 7.32, -15.52),
    (21.76, 7.78, -15.28),
    (0.84, 1.1, 1),
    coll=False,
)
part(
    "the south doorway, none in Days",
    (2.0, -0.1, 13.8, 4.3, 3.3, 13.95),
    DOOR,
    (0, 0, 0),
    (0, 0, 0),
    (1, 1, 1),
    gone=True,
    coll=False,
)
# --- the buds' stalks: Days places its flowers (mo#22 to #24, drawn as KH1's with a stalk)
for x, z in (
    (-19.2, -14.53),
    (-19.2, -10.96),
    (-4.06, 13.3),
    (4.27, -14.65),
    (6.78, -7.51),
    (7.11, 5.8),
    (10.86, 4.14),
):
    part(
        "a bud's stalk, the bud Days's own",
        (x - 0.6, -0.1, z - 0.6, x + 0.6, 2.4, z + 0.6),
        {13, 14},
        (0, 0, 0),
        (0, 0, 0),
        (1, 1, 1),
        gone=True,
    )

# --- what is flat or on the walls stays as framed; the reeds, ferns and shades between are bent onto Days's by pins
FLAT = "1 2 7 19 21 22 24 25 26 30"
draw.append(
    f"# the floor, the ceiling and the walls' pictures: as framed\nmove_part -60 -60 -60 60 60 60 0 0 0 0 0 0 0 tex {FLAT}"
)
solid.append("# the floor, the ceiling: as framed\nmove_part -60 -0.1 -60 60 0.05 60 0 0 0 0 0 0 0 joined")
# reeds: KH1's curtain (the new frame's room units) to Days's
REEDS = [
    ((-6.84, -15.28), (-5.0, -15.28)),
    ((-6.11, -11.14), (-5.1, -11.9)),
    ((-5.74, -7.89), (-4.6, -8.2)),
    ((-4.97, -6.43), (-4.2, -6.85)),
    ((-1.17, -5.63), (-0.1, -5.85)),
    ((-2.15, -4.52), (-1.2, -4.75)),
    ((-6.19, -3.57), (-6.7, -4.15)),
    ((-12.02, -4.86), (-12.3, -6.05)),
    ((-17.0, -7.25), (-16.8, -7.4)),
    ((-20.48, -7.81), (-20.48, -8.6)),
    ((-2.81, 13.71), (-2.05, 13.71)),
    ((-2.12, 9.57), (-1.4, 9.4)),
    ((-1.64, 7.52), (-1.0, 7.1)),
    ((0.38, 3.36), (0.0, 4.4)),
    ((3.28, 1.55), (2.25, 3.1)),
    ((6.96, 3.32), (6.0, 4.1)),
    ((11.25, 5.34), (12.4, 5.75)),
    ((12.97, 7.77), (14.4, 8.3)),
    ((13.61, 11.64), (15.1, 11.5)),
    ((13.91, 13.71), (15.3, 13.71)),
    ((7.28, -15.28), (9.45, -15.28)),
    ((7.07, -11.2), (8.85, -12.0)),
    ((6.17, -7.74), (8.3, -8.5)),
    ((4.93, -7.0), (5.6, -5.9)),
    ((2.01, -8.03), (3.8, -6.7)),
    ((5.21, -8.99), (6.5, -9.0)),
    ((5.59, -11.5), (6.6, -11.9)),
    ((5.79, -15.28), (6.6, -15.28)),
    ((-14.09, 2.1), (-12.25, 2.95)),
    ((-11.73, 1.25), (-11.0, 1.6)),
    ((-9.92, 1.57), (-9.7, 0.6)),
    ((-7.92, 2.95), (-8.55, 2.0)),
    ((-6.14, 6.99), (-8.75, 7.2)),
    ((-9.25, 4.95), (-10.1, 5.2)),
    ((-9.45, 13.71), (-8.75, 13.71)),
    ((-11.97, 11.75), (-10.7, 12.5)),
    ((-13.1, 12.4), (-11.35, 12.95)),
    ((-14.09, 13.71), (-12.05, 13.71)),
]
PLAN = (-20.48, -15.28, 21.79, 13.71)
P = [(*toroom(tomap((x, 0, z), OLD), NEW)[[0, 2]], dx, dz) for x, z, dx, dz in pins] + [(*a, *b) for a, b in REEDS]
P += [(x, z, x, z) for x in (PLAN[0], PLAN[2]) for z in (PLAN[1], PLAN[3])] + [
    (1.0, 0, 1.0, 0),
    (14.5, -0.5, 14.5, -0.5),
    (-15.5, 8, -15.5, 8),
    (0.5, -11.5, 0.5, -11.5),
    (12.5, -14.5, 12.8, -14.6),
]
P = np.array(P)
plate = lambda r2: np.where(r2 > 1e-18, 0.5 * r2 * np.log(np.maximum(r2, 1e-18)), 0)


def bend(P, q):  # (kh1 plan -> moved, as days_collision_build's MapWarp::bent, in map units: the same shape)
    n = len(P)
    A = np.zeros((n + 3, n + 3))
    d = P[:, None, :2] - P[None, :, :2]
    A[:n, :n] = plate((d**2).sum(-1))
    A[:n, n] = A[n, :n] = 1
    A[:n, n + 1 :] = P[:, :2]
    A[n + 1 :, :n] = P[:, :2].T
    w = np.linalg.solve(A, np.concatenate([P[:, 2:] - P[:, :2], np.zeros((3, 2))]))
    d = q[:, None] - P[None, :, :2]
    by = plate((d**2).sum(-1)) @ w[:n] + w[n] + q @ w[n + 1 :]
    by[:, 0] *= np.clip(np.minimum(q[:, 0] - PLAN[0], PLAN[2] - q[:, 0]), 0, 1)
    by[:, 1] *= np.clip(np.minimum(q[:, 1] - PLAN[1], PLAN[3] - q[:, 1]), 0, 1)
    return q + by


X, Z = np.meshgrid(np.arange(PLAN[0] + 0.05, PLAN[2], 0.2), np.arange(PLAN[1] + 0.05, PLAN[3], 0.2))
q = np.stack([X.ravel(), Z.ravel()], 1)
jx, jz = (bend(P, q + [0.01, 0]) - bend(P, q)) / 0.01, (bend(P, q + [0, 0.01]) - bend(P, q)) / 0.01
det = jx[:, 0] * jz[:, 1] - jx[:, 1] * jz[:, 0]
print(
    "bend area factor",
    det.min().round(2),
    det.max().round(2),
    "under .25 at",
    q[det < 0.25][::12].round(1).tolist()[:14],
)
pm = lambda x, z: tomap(np.array((x, 0, z), float), NEW)[[0, 2]]
c0, c1 = pm(PLAN[0], PLAN[1]), pm(PLAN[2], PLAN[3])
lo, hi = np.minimum(c0, c1), np.maximum(c0, c1)
words = " ".join(g(v) for p in P for v in (*pm(p[0], p[1]), *pm(p[2], p[3])))
PINS = f"# the reeds, ferns and shades on Days's\nstretch_pins {g(lo[0])} {g(lo[1])} {g(hi[0])} {g(hi[1])} 0.95 {words}"

# --- Days's walls (its collision #9, read from its faces), the camera's too as in Days. Heights the room's.
BODIES = [
    (-0.5, 6.6, [(-20.35, -8.47), (-6.73, -4.23)]),
    (-0.5, 6.24, [(-6.73, -4.15), (-1.19, -4.71), (0.0, -5.84), (-0.87, -6.79)]),
    (-0.5, 7.29, [(-0.87, -6.79), (-4.02, -6.92), (-4.58, -12.14), (-7.91, -11.91)]),
    (
        -0.5,
        5.86,
        [(-7.78, -9.68), (-3.5, -12.6), (-3.5, -15.95)],
    ),  # (Days's at -3.06: here under KH1's round pad's rim)
    # the trunk, straight up as Days's: KH1's draws in over the pads, a shoulder to be caught on
    (-0.5, 14.24, [(-9.26, -4.15), (-10.82, -1.52), (-10.53, 1.26), (-6.11, 1.48), (-4.42, -1.44), (-5.98, -4.24)]),
]
# the trunk's corners with its ledge: too narrow to stand in or fall through, none in Days (its pad and branch fill them)
CORNERS = [
    (6.4, 14.24, [(-8.3, 1.35), (-6.75, 2.75), (-4.5, 1.35), (-5.35, 0.15)]),
    (5.9, 14.24, [(-5.98, -4.2), (-4.0, -4.1), (-5.3, -3.0)]),
]
BODIES += [
    (
        -0.5,
        5.26,
        [
            (5.27, -15.75),
            (6.68, -14.38),
            (6.56, -9.01),
            (3.79, -7.28),
            (3.85, -6.29),
            (5.62, -5.86),
            (8.39, -8.46),
            (9.49, -15.37),
        ],
    ),
    (
        -0.5,
        6.21,
        [
            (-9.7, 0.22),
            (-12.28, 3.0),
            (-10.63, 3.71),
            (-9.66, 6.66),
            (-8.88, 7.23),
            (-8.28, 5.36),
            (-8.64, 1.88),
            (-7.62, 0.82),
        ],
    ),
    (-0.5, 5.25, [(-12.42, 13.77), (-10.6, 12.52), (-8.68, 13.77)]),
    (-0.5, 7.65, [(18.17, -15.13), (22.17, -13.02)]),
    (-0.5, 4.81, [(-20.35, 1.18), (-19.04, 2.35), (-20.35, 3.66)]),
    (0, 5.63, [(14.47, -12.71), (16.14, -12.71), (15.3, -11.6), (14.47, -12.71)]),
    (-0.5, 5.81, [(-2.07, 13.72), (-1.03, 7.07)]),
    (-0.5, 6.57, [(-1.03, 7.07), (-0.02, 4.38)]),
    (-0.5, 7.85, [(-0.02, 4.38), (2.25, 3.1)]),
    (-0.5, 8.36, [(2.25, 3.1), (12.42, 5.78), (14.87, 9.0), (15.3, 13.77)]),
    (
        5.25,
        15.61,
        [(-2.18, 13.77), (-2.06, 9.94), (0.27, 2.5), (9.89, 1.93), (13.89, 3.64), (15.25, 7.63), (14.8, 13.77)],
    ),
    (6.5, 15.61, [(-16.56, -15.82), (-16.82, -11.66), (-15.51, -5.33), (-12.58, -3.38), (-8.11, -4.12)]),
    (5.25, 15.61, [(-8.11, -4.12), (-6.47, -9.85), (-6.37, -15.37)]),
]
# the outer walls, the camera's too, open where Days's gates stand (its own faces kept: their names)
OUTER = [
    (-0.5, 15.6, [(19.92, -14.9), (-20.14, -14.9), (-20.14, -3.42)]),
    (3.51, 15.6, [(-20.14, -3.42), (-20.14, -0.7)]),
    (-0.5, 15.6, [(-20.14, -0.7), (-20.14, 6.36)]),
    (-0.5, 9.39, [(-20.14, 6.36), (-20.14, 8.18)]),
    (-0.5, 15.6, [(-20.14, 8.18), (-20.14, 13.33), (19.92, 13.33)]),
    (-0.5, 8.36, [(19.92, 13.33), (21.43, 13.33)]),
    (-0.5, 15.6, [(21.43, 13.33), (21.43, -3.04)]),
    (3.59, 15.6, [(21.43, -3.04), (21.43, -5.52)]),
    (-0.5, 15.6, [(21.43, -5.52), (21.43, -14.9)]),
    # a step behind each open doorway, shut off
    (-0.5, 3.6, [(-20.14, -3.42), (-20.95, -3.42), (-20.95, -0.7), (-20.14, -0.7)]),
    (9.39, 15.6, [(-20.14, 6.36), (-20.95, 6.36), (-20.95, 8.18), (-20.14, 8.18)]),
    (-0.5, 3.6, [(21.43, -5.52), (22.2, -5.52), (22.2, -3.04), (21.43, -3.04)]),
    (-0.5, 15.6, [(19.92, -14.9), (19.92, -15.65), (21.43, -15.65), (21.43, -14.9)]),
    (8.36, 15.6, [(19.92, 13.33), (19.92, 14.1), (21.43, 14.1), (21.43, 13.33)]),
]

# the drawn walls and trunk (KH1's collision stands off them, Days's walls above stop no attack): a hit's, a glob's
DRAWN = [
    (-0.5, 13.9, [(-20.48, 13.71), (-20.48, -15.28), (21.79, -15.28), (21.79, 13.71), (-20.48, 13.71)]),
    (
        6.3,
        13.5,
        [
            (-9.0, -3.85),
            (-10.0, -3.0),
            (-10.6, -1.15),
            (-9.45, 0.77),
            (-7.2, 1.3),
            (-5.23, 0.22),
            (-4.7, -1.75),
            (-5.88, -3.5),
            (-6.8, -3.95),
        ],
    ),
]


def fence(y0, y1, line, tail=""):
    return (
        f"fence {g(y0 / NEW['s'][1])} {g(y1 / NEW['s'][1])} "
        + " ".join(f"{g(a)} {g(b)}" for a, b in (pm(*p) for p in line))
        + tail
    )


PLACES = """# Mission 253's shadow globs (Ov294_TickEnemyAi: the drawn face 1.125 straight up, else the nearest within 1.125, the
# first four met): on the trunk, the middle of its narrow face there, and, for the one standing on
# its pad, clear of the reeds' top under it; the one under the west ledge where Days has it
place -7.8 8 1.7 %s
place -0.933 6.969 -6.402 6.1979 5.9491 11.3489
""" % " ".join(g(v) for v in tomap((-8.46, 8.0, 1.7), NEW))
KEEPS = {f"gate{n}": "-21 -16 22.5 14.6" for n in ("05", "06", "07", "22", "28", "29")}
DROPS = []
for x0, z0, x1, z1 in ((-90, -90, -19.925, 90), (21.8, -90, 90, 90), (-90, -90, 90, -15.4), (-90, 13.745, 90, 90)):
    a, b = tomap((x0, 0, z0), OLD), tomap((x1, 0, z1), OLD)
    DROPS.append("drop " + " ".join(g(v) for v in (min(a[0], b[0]), min(a[2], b[2]), max(a[0], b[0]), max(a[2], b[2]))))
a, b = (
    tomap((17.4, 0.02, 1.0), OLD),
    tomap((21.2, 3, 4.5), OLD),
)  # (the rock: Days's own box kept, KH1's shell slid into at Days's size)
DROPS.append(
    "drop "
    + " ".join(g(v) for v in (min(a[0], b[0]), min(a[2], b[2]), max(a[0], b[0]), max(a[2], b[2]), a[1], b[1]))
    + " bodies"
)
DROPS.append(
    "drop -90 -90 90 90 camera_walls 4"
)  # (the camera's: Days's own, below; KH1's stood out past them: a body against one had the camera at its neck)
DROPS.append("drop -90 -90 90 90 unseen")  # (KH1's invisible walls: Days's own, below, in their place)
out = Path(MADE, "graphics/mi/wd")
(out / "wd_aw#10/mdl").mkdir(parents=True, exist_ok=True)
(out / "wd_aw#9").mkdir(parents=True, exist_ok=True)
FRAME = "map_frame " + " ".join(map(str, NEW["s"])) + " 90 0 0 " + " ".join(map(str, NEW["t"]))
HEAD = Path(__file__).with_name("lotus_head.txt").read_text().split("=====\n")
(out / "wd_aw#10/mdl/aw_04.kh2map.txt").write_text(
    HEAD[0] + "map kh1map/aw00_04.bin\nkh1_area 4\ngroups efb5\n" + "\n".join(draw) + "\n" + PINS + "\n", newline="\n"
)
(out / "wd_aw#9/collision.kh2map.txt").write_text(
    HEAD[1]
    + "map kh1map/aw00_04.bin\nkh1_area 4\n"
    + FRAME
    + "\nscript_off 225 226 227 231 232\n"
    + "\n".join(DROPS)
    + "\n"
    + "\n".join(solid)
    + "\n"
    + PINS
    + "\n# Days's doorways: its own walls there, opened and shut with its gates\n"
    + "\n".join(f"keep {n} {b}" for n, b in KEEPS.items())
    + "\nkeep walls 16.9 2.8 18.9 4.7\nkeep nocatch 16.9 2.8 18.9 4.7\n# Days's outer walls\n"
    + "\n".join(fence(*f) for f in OUTER)
    + "\n# the places Days shuts off behind the reeds and in the crowns\n"
    + "\n".join(fence(*f) for f in BODIES)
    + "\n"
    + "\n".join(fence(*f, " bodies") for f in CORNERS)
    + "\n# the drawn walls and the trunk, for what hits them and the globs on them\n"
    + "\n".join(fence(*f, " attacks") for f in DRAWN)
    + "\n"
    + PLACES,
    newline="\n",
)
print("left unmoved:", collections.Counter(r[0] for r, u in zip(DUMP, used) if not u))
