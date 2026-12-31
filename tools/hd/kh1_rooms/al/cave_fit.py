"""cave_fit.py [plain]: al rooms 3 and 14's settings (the desert before the Cave of Wonders): KH1's al00_01 with its
sand put on Days's heights by a `stretch_ground` grid, its tiger risen, the tiger's head KH1's own object.

The grid is one least-squares fit: every half unit of the walkable plan meets Days's ground (its collision, its drawn
sand where that ends), the grid bends as little as it may, nothing under the head, faded out 8 units past the walks.
Reads (../make.py makes them) KH1's map with the settings `plain` writes, no grid (plain3.txt), Days's room
model (d3.txt) and collision (dcn8.txt). Prints what is left over."""

import sys
from pathlib import Path
import numpy as np, scipy.sparse as sp, scipy.sparse.linalg as spl
from lib import MADE

MODEL = "graphics/mi/wd/wd_al#9/mdl/al_01"
COL = "graphics/mi/wd/wd_al#8/collision"
T = np.array([-0.18, -1.38, 417.06])  # map_frame: no turn, KH1's size
X0, Z0, STEP, NX, NZ, BEND, FADE = -30.0, -34.0, 2.0, 31, 39, 0.4, 8.0
WALKS = [
    (-16.5, -5),
    (-15.5, -13.5),
    (-13.5, -16),
    (-10.5, -17.5),
    (-8, -17),
    (-6.6, -13.5),
    (-4.5, -10.5),
    (-3.4, -7.2),
    (0, -6.2),
    (3.4, -7.2),
    (4.5, -10.5),
    (6.6, -13.5),
    (8, -17),
    (10.5, -17.5),
    (13, -15),
    (15.2, -9),
    (15.2, -2),
    (14, 4),
    (14, 12),
    (8, 16.5),
    (6.5, 17.5),
    (6.5, 27),
    (-6.5, 27),
    (-6.5, 17.5),
    (-9.5, 16),
    (-13, 11.5),
    (-15.8, 4),
]
HEAD = [
    (-5.6, -11.5),
    (-3.2, -10.5),
    (-2.8, -8),
    (0, -7.2),
    (2.8, -8),
    (3.2, -10.5),
    (5.6, -11.5),
    (7.2, -16),
    (6, -21),
    (0, -23),
    (-6, -21),
    (-7.2, -16),
]

MODEL_TEXT = """# Agrabah's rooms 3 and 14 (mi/wd/wd_al #9, al_01: the desert before the Cave of Wonders; collision #8) drawn as
# KINGDOM HEARTS FINAL MIX's al00_01 (kh1_second), its PC model (the .bin's .mvbl) as the PC exe draws it
# (docs/KH2_MAPS.md, "KH1 rooms" and "The Cave of Wonders' desert"), placed by the collision settings' map_frame.
map kh1map/al00_01.bin
# KH1's area (as the collision settings'): the effects its .bin places for it start as it loads (docs/KH2_MAPS.md,
# "KH1 effects").
kh1_area 1
# The tiger risen: group 1 the dunes and rocks, 3 the sand about the head (2 is it bare, before the tiger rises), 5 the
# sand over the pit before it. al.wdt's area 1 loads 1, 2 and 5 (0x26); that 3 takes 2's place is read from the two
# mounds' shapes, not from a script. Left out: 4 the rocks shutting the way south, 6 the sand shutting the mouth, 7 the
# throat, behind the head's own.
groups 2a
# The tiger's head: KH1's object of the area, at KH1's own place and size, which are Days's head's within half a unit.
objects al02 0 mo_tiger_al02
"""
COL_TEXT = """# Agrabah's rooms 3 and 14 (mi/wd/wd_al: collision #8, room model #9 al_01), collide as KINGDOM HEARTS FINAL MIX's
# al00_01 (wd_al#9/mdl/al_01.kh2map.txt).
map kh1map/al00_01.bin
# al.wdt's area 1 (al00_01's event faces are of no area, sub_140191040).
kh1_area 1
# Days's room is al00_01's south piece at its size, not turned, the cave's mouth at the map's z -423 on Days's -6.
map_frame 1 1 1 0 0 0 -0.18 -1.38 417.06
# The risen tiger's: not the bare mound (200, drawn group 2), the rocks across the way south (202, group 4) or the sand
# in the mouth (204, group 6); the risen sand is 203, the head's own walls 205.
script_off 200 202 204
"""
GROUND_TEXT = """# KH1's sand and rocks put on Days's heights: x z from -29.82 -451.06 every 2, 31 a row
# (tools/hd/kh1_rooms/al/cave_fit.py; %s).
"""


def heights(tris, xs, zs, up=1e9):
    """The highest surface under `up` over a grid, and each point's triangle and its shares in it."""
    H = np.full((len(zs), len(xs)), np.nan)
    at = {}
    for k, (a, b, c) in enumerate(tris):
        d = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2])
        if abs(d) < 1e-9:
            continue
        lo, hi = np.min((a, b, c), 0) - 1e-6, np.max((a, b, c), 0) + 1e-6
        for j in range(*np.searchsorted(zs, [lo[2], hi[2]])):
            for i in range(*np.searchsorted(xs, [lo[0], hi[0]])):
                u = ((b[2] - c[2]) * (xs[i] - c[0]) + (c[0] - b[0]) * (zs[j] - c[2])) / d
                v = ((c[2] - a[2]) * (xs[i] - c[0]) + (a[0] - c[0]) * (zs[j] - c[2])) / d
                if min(u, v, 1 - u - v) < -1e-6:
                    continue
                y = u * a[1] + v * b[1] + (1 - u - v) * c[1]
                if y < up and not y <= H[j, i]:
                    H[j, i] = y
                    at[j, i] = (k, (u, v, 1 - u - v))
    return H, at


def outside(poly, pts):
    """How far each of pts (n, 2) lies outside the polygon (0 inside)."""
    P = np.array(poly, float)
    D = np.full(len(pts), 1e9)
    ins = np.zeros(len(pts), bool)
    for a, b in zip(P, np.roll(P, -1, 0)):
        e = b - a
        t = np.clip(((pts - a) @ e) / (e @ e), 0, 1)
        D = np.minimum(D, np.linalg.norm(pts - a - t[:, None] * e, axis=1))
        if a[1] != b[1]:
            ins ^= ((a[1] > pts[:, 1]) != (b[1] > pts[:, 1])) & (
                pts[:, 0] < (b[0] - a[0]) * (pts[:, 1] - a[1]) / (b[1] - a[1]) + a[0]
            )
    D[ins] = 0
    return D


def shares(x, z):
    u = min(max((x - X0) / STEP, 0), NX - 1 - 1e-9)
    v = min(max((z - Z0) / STEP, 0), NZ - 1 - 1e-9)
    i, j = int(u), int(v)
    s, t = u - i, v - j
    return (
        (j * NX + i, (1 - s) * (1 - t)),
        (j * NX + i + 1, s * (1 - t)),
        ((j + 1) * NX + i, (1 - s) * t),
        ((j + 1) * NX + i + 1, s * t),
    )


def write(name, text):
    p = Path(MADE, name + ".kh2map.txt")
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(text, encoding="utf-8", newline="\n")


def main():
    if sys.argv[1:] == ["plain"]:
        write(MODEL, MODEL_TEXT)
        write(COL, COL_TEXT)
        return
    rows = [l.split() for l in open("plain3.txt")]  # (KH1's sand as it stands, unfitted)
    K = (
        np.array(
            [
                np.array(w[5:20], float).reshape(3, 5)[:, :3]
                for w in rows
                if len(w) > 20 and w[3] == "1" and "-17100" in w[0]
            ]
        )
        + T
    )
    K = K[np.abs(K[:, :, 0]).min(1) < 32]
    sand = np.array(
        [np.array(w[5:20], float).reshape(3, 5)[:, :3] for w in map(str.split, open("d3.txt")) if w[0] == "mi/al3#sand"]
    )
    days = np.array(
        [
            v[[0, i, i + 1]]
            for l in open("dcn8.txt")
            if l.startswith("ground")
            for v in [np.array(l.split("#")[0].split()[2:], float).reshape(-1, 3)]
            for i in range(1, len(v) - 1)
        ]
    )
    xs, zs = np.arange(-17, 17.1, 0.5), np.arange(-18, 28.1, 0.5)
    hs, _ = heights(sand, xs, zs, 14)
    hd, _ = heights(days, xs, zs, 1.9)
    hd = np.where(np.isnan(hd) | (abs(hd - hs) > 0.5), hs, hd)
    hk, at = heights(K, xs, zs)
    P = np.array([(x, z) for z in zs for x in xs])
    walked = ((outside(WALKS, P) == 0) & (outside(HEAD, P) > 0)).reshape(hd.shape)
    r, c, v, want = [], [], [], []

    def meet(items, value, weight):
        for k, s in items:
            r.append(len(want))
            c.append(k)
            v.append(s * weight)
        want.append(value * weight)

    for (j, i), (k, bc) in at.items():
        if walked[j, i] and not np.isnan(hd[j, i]):
            meet([(g, s * q) for q, p in zip(bc, K[k]) for g, s in shares(p[0], p[2])], hd[j, i] - hk[j, i], 1)
    Q = np.array([(X0 + STEP * i, Z0 + STEP * j) for j in range(NZ) for i in range(NX)])
    far = outside(WALKS, Q)
    head = outside(HEAD, Q) == 0
    for k in range(NX * NZ):
        j, i = divmod(k, NX)
        edge = i in (0, NX - 1) or j in (0, NZ - 1)
        still = 20.0 if edge else 6.0 * head[k] + (6.0 if far[k] > FADE else 0.6 * (far[k] / FADE) ** 2)
        if still > 0:
            meet([(k, 1.0)], 0, still)
        if 0 < i < NX - 1:
            meet([(k - 1, 1), (k, -2), (k + 1, 1)], 0, BEND)
        if 0 < j < NZ - 1:
            meet([(k - NX, 1), (k, -2), (k + NX, 1)], 0, BEND)
        if i < NX - 1 and j < NZ - 1:
            meet([(k, 1), (k + 1, -1), (k + NX, -1), (k + NX + 1, 1)], 0, BEND * 1.4)
        if i < NX - 1:
            meet([(k, -1), (k + 1, 1)], 0, BEND * 0.1)
        if j < NZ - 1:
            meet([(k, -1), (k + NX, 1)], 0, BEND * 0.1)
    A = sp.csr_matrix((v, (r, c)), shape=(len(want), NX * NZ))
    G = spl.spsolve((A.T @ A + 1e-9 * sp.eye(NX * NZ)).tocsc(), A.T @ np.array(want))
    G = np.where(abs(G) < 0.005, 0, G).round(2)
    put = K.copy()
    for t in put.reshape(-1, 3):
        if X0 <= t[0] <= -X0 and Z0 <= t[2] <= Z0 + STEP * (NZ - 1):
            t[1] += sum(G[k] * s for k, s in shares(t[0], t[2]))
    e = lambda h: np.abs((h - hd)[walked & ~np.isnan(h - hd)])
    a, b = e(hk), e(heights(put, xs, zs)[0])
    said = f"KH1's own heights there half within {np.median(a):.2f}, most within {np.percentile(a, 95):.2f}; now {np.median(b):.2f} and {np.percentile(b, 95):.2f}"
    print(said)
    g = lambda q: "0" if abs(q) < 0.005 else f"{q:.2f}".rstrip("0").rstrip(".").replace("0.", ".", 1)
    line = (
        GROUND_TEXT % said
        + f"stretch_ground {X0 - T[0]:g} {Z0 - T[2]:.2f} {STEP:g} {NX} "
        + " ".join(g(q) for q in G)
        + "\n"
    )
    write(MODEL, MODEL_TEXT + line)
    write(COL, COL_TEXT + line)


if __name__ == "__main__":
    main()
