"""urn_fit.py [plain]: al room 4's two settings (the Cave of Wonders' chamber of urns): KH1's al00_07 at
Days's drawn size, its ground laid on Days's.

A grid of heights (`stretch_ground`, `y` low alone) puts the ground and what stands on it near Days's, the beams and tops
left; then the sand, the stone and the mound are laid on Days's collision ground itself (`lay_ground`), drawing
and collision alike. Reads (../make.py makes them) Days's collision (dcn10.txt) and KH1's map as the settings `plain`
writes draw it, neither done yet (plain4.txt)."""

import sys
import numpy as np, scipy.sparse as sp, scipy.sparse.linalg as spl
import cave_fit as cf

MODEL = "graphics/mi/wd/wd_al#11/mdl/al_07a"
COL = "graphics/mi/wd/wd_al#10/collision"
F = np.array([1.15, 1.1, 1.15])
T = np.array([0.0, -65.7, 0.0])  # map_frame
GROUND = (12, 20, 21, 31)  # sand, the mound's two, the ring's stone
X0, Z0, STEP, NX, NZ, BEND = -20.0, -20.0, 2.0, 21, 22, 0.25  # (map units)
SINK = 0.07  # how far under the sand the feet of walls and pillars end (the room's units)
FEET = (8, 11, 15, 22, 24, 25)
LOW = (57.5, 59.772)  # what the grid moves: up to the room's 0.05, the feet of walls, pillars and statues

MODEL_TEXT = """# Agrabah's room 4 (mi/wd/wd_al #11, al_07a: the Cave of Wonders' chamber of urns; collision #10) drawn as KINGDOM
# HEARTS FINAL MIX's al00_07 (kh1_second), its PC model (the .bin's .mvbl) as the PC exe draws it (docs/KH2_MAPS.md,
# "KH1 rooms" and "The Cave of Wonders' chamber"), placed by the collision settings' map_frame. Written by
# tools/hd/kh1_rooms/al/urn_fit.py.
map kh1map/al00_07.bin
# al.wdt's area 16 (record +4: 0x1fa; sub_14017D580), the chamber before its boss, whose effects light its torches: 1 the
# cavern under it, 3 the floor with its mound, 5 the cover over the great door's keyhole (Days's door has none), 6 the
# blocks, 7. Left out: 4 the wall shutting the passage north, open in Days, and 8 the water (Days's is bare stone; the
# maintainer, 2026-12-18). Area 17's (the chamber after,
# its floor fallen in) was used until 2026-12-18 with 3 added: its pit's edge (2) fought the floor's and the keyhole
# stood open.
kh1_area 16
groups eb
# The south door, KH1's object of the area: Days has it shut too.
objects al17 0 mo_door_al17
"""
COL_TEXT = """# Agrabah's room 4 (mi/wd/wd_al: collision #10, room model #11 al_07a), collides as KINGDOM HEARTS FINAL MIX's al00_07
# (wd_al#11/mdl/al_07a.kh2map.txt). Written by tools/hd/kh1_rooms/al/urn_fit.py.
map kh1map/al00_07.bin
kh1_area 16
# Days's drawn room seen from above: the octagon's walls 22.2 from the middle (the map's 18.95: 21.8), the blocks' faces
# 12.6 (11.1: 12.77), their sides and both passages 3.45 (3.0), the pillars north 25.7 to 27 (22.5 to 23.55: 25.9 to
# 27.1), the stairs' foot 27.4 (24.1: 27.7). Heights: the beam 9.1 (68.0), the blocks' tops 3.59 (63.0: 3.6).
map_frame 1.15 1.1 1.15 0 0 0 0 -65.7 0
# Not the state's: the wall shutting the north passage (215, 217), the one across the south passage's mouth (216), the
# pit in the floor's place (225) and the cavern's two boxes (221, 222). 157 is the south door's, at Days's exit wall.
script_off 215 216 217 221 222 225
# KH1's lintel over the north alcove's mouth, where nothing is drawn (its opening goes on up to 12.9): not the camera's
drop -3.2 -19.2 3.4 -18.8 67.9 71.1 camera
"""
SHAPE = """# The great door, 1.3 nearer (Days's landing is that much shorter), and the passage south as long as Days's, its
# door at Days's 35.2; their floor and walls (10, 15) keep their picture's size.
stretch z -27.9 -1.1 over 2 squeeze
stretch z 24.5 3.5
stretch_tile 10 15:s
# The north block on Days's height (0.15 lower), its two steps where Days's slope is (room z -23.1 to -23.8: figures
# stand on the landing from there), and the south stairs and passage (0.34 to 0.10 lower).
stretch_warp z x -3.1 3.1 0 -22.4 -22.4 -21 -20.6 -20.5 -20.15 -19 -18.95 -11 -11 y 61.2 61.95
stretch_rise z x -3.1 3.1 0 -20.6 0 -20.15 -0.136 0 -0.136 y 61.2 61.95
stretch_rise z x -4 4 2 16.5 0 18 -0.36 18.8 -0.36 19 -0.32 22.6 -0.091 60 -0.091 y 58.5 60.85
"""


def ground():  # Days's floor under its walls and blocks: a fan a face
    out = []
    for l in open("dcn10.txt"):
        if l.startswith("ground"):
            v = np.array(l.split("#")[0].split()[2:], float).reshape(-1, 3)
            if v[:, 1].max() < 1.5 and v[:, 2].max() < 22.4:
                out += [v[[0, i, i + 1]] for i in range(1, len(v) - 1)]
    return np.array(out)


def drawn(of=GROUND):  # the ground's triangles (or others') as the plain settings draw them, the room's units
    rows = [l.split() for l in open("plain4.txt")]
    return (
        np.array(
            [
                np.array(w[5:20], float).reshape(3, 5)[:, :3]
                for w in rows
                if len(w) > 20 and w[3] == "1" and int(w[1]) in of and "#cut" in w[0]
            ]
        )
        * F
        + T
    )


def shares(x, z):
    u, v = (x - X0) / STEP, (z - Z0) / STEP
    if not (0 <= u <= NX - 1 and 0 <= v <= NZ - 1):
        return ()
    i, j = min(int(u), NX - 2), min(int(v), NZ - 2)
    s, t = u - i, v - j
    return (
        (j * NX + i, (1 - s) * (1 - t)),
        (j * NX + i + 1, s * (1 - t)),
        ((j + 1) * NX + i, (1 - s) * t),
        ((j + 1) * NX + i + 1, s * t),
    )


def grid():
    D, K = ground(), drawn()
    xs = np.arange(-21.5, 21.6, 0.5)
    hd, _ = cf.heights(D, xs, xs)
    hk, at = cf.heights(K, xs, xs, 1.0)
    r, c, v, want = [], [], [], []

    def meet(items, value, weight):
        for k, s in items:
            r.append(len(want))
            c.append(k)
            v.append(s * weight)
        want.append(value * weight)

    for (j, i), (k, bc) in at.items():
        if not np.isnan(hd[j, i]):
            meet(
                [(g, s * q) for q, p in zip(bc, K[k]) for g, s in shares(p[0] / F[0], p[2] / F[2])],
                (hd[j, i] - hk[j, i]) / F[1],
                1,
            )
    feet = {tuple(p.round(3)) for t in drawn(FEET) for p in t}  # round the room, low: each under the sand
    under = []
    for x, y, z in feet:
        if (
            max(abs(x), abs(z)) / 21.8 < 0.9
            and (abs(x) + abs(z)) / 35.6 < 0.9
            or not -1.2 < y < 0.05
            or abs(z) > 21.9
            and abs(x) < 4.7
        ):
            continue
        sand = min(cf.heights(D, np.array([x * q]), np.array([z * q]), 1.2)[0][0, 0] for q in (1.0, 0.985))
        if not np.isnan(sand):
            meet(shares(x / F[0], z / F[2]), (sand - SINK - y) / F[1], 3)
            under.append((shares(x / F[0], z / F[2]), (sand - 0.03 - y) / F[1]))
    for k in range(NX * NZ):
        j, i = divmod(k, NX)
        meet([(k, 1.0)], 0, 0.01)
        if 0 < i < NX - 1:
            meet([(k - 1, 1), (k, -2), (k + 1, 1)], 0, BEND)
        if 0 < j < NZ - 1:
            meet([(k - NX, 1), (k, -2), (k + NX, 1)], 0, BEND)
    A = sp.csr_matrix((v, (r, c)), shape=(len(want), NX * NZ))
    G = spl.spsolve((A.T @ A).tocsc(), A.T @ np.array(want)).round(2)
    for k in range(NX * NZ):
        j, i = divmod(k, NX)
        x = abs(X0 + STEP * i)
        if x <= 4 and Z0 + STEP * j > 17:
            G[k] = 0  # the south stairs: `stretch_rise`'s
    for _ in range(40):  # what the bending left over the sand, under it
        for at, up in under:
            free = [
                (k, q) for k, q in at if not (abs(X0 + STEP * (k % NX)) <= 4 and Z0 + STEP * (k // NX) > 17) and q > 0
            ]
            past = sum(G[k] * q for k, q in at) - up
            if past > 0 and free:
                for k, q in free:
                    G[k] -= past * q / sum(w * w for _, w in free)
    G = G.round(2)
    g = lambda q: "0" if abs(q) < 0.005 else f"{q:.2f}".rstrip("0").rstrip(".").replace("0.", ".", 1)
    return (
        f"# KH1's floor and the feet of what stands on it put near Days's heights: x z from {X0:g} {Z0:g} every {STEP:g}, {NX} a row, what is\n"
        f"# up to the room's 0.05 alone; the feet of the walls and pillars round it just under the sand (not the south stairs: above).\nstretch_ground y {LOW[0]} {LOW[1]} {X0:g} {Z0:g} {STEP:g} {NX} "
        + " ".join(g(q) for q in G)
        + "\n"
    )


def lay():
    g = lambda q: f"{q:.3f}".rstrip("0").rstrip(".") if abs(q) > 5e-4 else "0"
    walk = [
        (-22.6, -7.9),
        (-22.6, -13),
        (-13, -22.6),
        (13, -22.6),
        (22.6, -13),
        (22.6, 13),
        (13, 22.6),
        (-13, 22.6),
        (-22.6, 13),
    ]
    faces = [(f - T) / F for f in ground()]
    return (
        "# The sand, the ring's stone and the mound cut along the creases of Days's ground and put on it, as drawn and stood on.\n"
        f"lay_ground 0.8 0 tex {' '.join(map(str, GROUND))} walk "
        + " ".join(f"{g(x / F[0])} {g(z / F[2])}" for x, z in walk)
        + "\n"
        + "".join("lay_ground_face " + "  ".join(" ".join(g(q) for q in p) for p in f) + "\n" for f in faces)
    )


def texts():
    low = grid() + lay()
    return MODEL_TEXT + SHAPE + low, COL_TEXT + SHAPE.replace("stretch_tile 10 15:s\n", "").replace(
        """their floor and walls (10, 15) keep their picture's size""", "as drawn"
    ) + low


if __name__ == "__main__":
    for name, text in zip((MODEL, COL), (MODEL_TEXT + SHAPE, COL_TEXT) if sys.argv[1:] == ["plain"] else texts()):
        cf.write(name, text)
