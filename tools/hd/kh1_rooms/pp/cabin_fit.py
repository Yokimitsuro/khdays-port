"""cabin_fit.py: pp room 1's settings (the Captain's Cabin, KH1's pp00_01 area 6): the map at 17/12
its size on Days's floor, each thing in the cabin put on Days's place and size, the two cabins below drawn.

PARTS holds, for each thing, the box its KH1 triangles lie in and where Days has it, an axis at a time (both in the room's
units of the old frame, 1.4167, 0 -19.834 -35.29; Days's as its room model has them)."""

from pathlib import Path
import numpy as np
from lib import MADE

MODEL = "mi/wd/wd_pp#5/mdl/pp_1.kh2map.txt"
COL = "mi/wd/wd_pp#4/collision.kh2map.txt"
S = 1.4167
T0 = np.array([0, -19.834, -35.29])
T = np.array([0, -19.959, -35.29])
FLOOR = 0.065
F = (FLOOR, -0.06)  # KH1's floor on Days's
RUG = -0.045  # the carpet's height: KH1's lies 0.065 over the floor, Days's on it


# name: (comment, box lo, box hi, textures of the drawing, x (from, to) x2, y ..., z ..., collision too)
def same(a):
    return ((a, a), (a + 1, a + 1))


PARTS = [
    (
        "the carpet, as wide as Days's, laid on the floor",
        (-5.4, 0.1, -1.1),
        (5.4, 0.16, 6.8),
        [137],
        ((-5.31, -4.42), (5.31, 4.42)),
        ((0.13, RUG), (1.13, RUG + 1)),
        ((-1.02, 0.16), (6.77, 6.67)),
        "gone",
    ),
    (
        "the table",
        (-1.6, 0.09, 1.15),
        (1.6, 1.446, 3.4),
        [42, 115, 69],
        ((-1.56, -1.30), (1.56, 1.30)),
        ((0.13, RUG), (1.44, 1.03)),
        ((1.20, 2.10), (3.32, 3.89)),
        True,
    ),
    (
        "its shadow",
        (-1.7, 0.1, 1.1),
        (1.7, 0.17, 3.5),
        [110],
        ((-1.56, -1.30), (1.56, 1.30)),
        ((0.14, RUG + 0.012), (1.14, RUG + 1.012)),
        ((1.20, 2.10), (3.32, 3.89)),
        False,
    ),
    (
        "the map spread on it, which Days has in its scenes alone (their mi/ob/F3)",
        (-1.03, 1.4475, 1.87),
        (0.47, 1.64, 3.04),
        [94],
        same(0),
        same(0),
        same(0),
        "gone",
    ),
    (
        "the books",
        (-1.45, 1.435, 1.2),
        (-0.6, 2.1, 1.7),
        [96, 97, 98],
        ((-1.40, -1.13), (-0.63, -0.55)),
        ((1.44, 1.03), (2.08, 1.51)),
        ((1.22, 2.12), (1.68, 2.54)),
        True,
    ),
    (
        "the pens",
        (0.89, 1.435, 1.35),
        (1.235, 1.85, 1.72),
        [122, 124],
        ((0.95, 0.82), (1.23, 1.02)),
        ((1.44, 1.03), (1.82, 1.33)),
        ((1.42, 2.32), (1.71, 2.52)),
        True,
    ),
    (
        "the ink",
        (1.24, 1.41, 1.6),
        (1.5, 1.85, 1.9),
        [123],
        ((1.25, 1.05), (1.44, 1.20)),
        ((1.44, 1.03), (1.58, 1.16)),
        ((1.63, 2.51), (1.82, 2.66)),
        True,
    ),
    (
        "the piano",
        (-10.5, 0.04, 2.7),
        (-8.3, 2.2, 5.62),
        [46, 16, 93, 121],
        ((-10.47, -10.47), (-8.36, -8.56)),
        (F, (2.16, 1.72)),
        ((2.73, 3.29), (5.59, 5.88)),
        True,
    ),
    (
        "its shadow",
        (-10.65, 0.07, 2.5),
        (-8.3, 0.09, 5.8),
        [110],
        ((-10.47, -10.47), (-8.36, -8.56)),
        ((0.08, -0.045), (1.08, 0.955)),
        ((2.73, 3.29), (5.59, 5.88)),
        False,
    ),
    (
        "the sofa",
        (-10.995, 0.04, -5.36),
        (-8.93, 1.83, 1.71),
        [33, 48, 95],
        ((-10.99, -11.11), (-8.95, -9.13)),
        (F, (1.82, 1.41)),
        ((-5.34, -5.51), (1.70, 1.57)),
        True,
    ),
    (
        "the crates",
        (9.1, 0.04, 1.915),
        (10.77, 0.99, 3.1),
        [138],
        ((9.13, 9.39), (10.75, 10.93)),
        ((0.08, -0.04), (0.98, 0.80)),
        ((1.92, 1.91), (3.09, 3.03)),
        True,
    ),
    (
        "the bed's front",
        (8.2, 0.04, -5.3),
        (8.475, 1.35, 1.6),
        [47],
        ((8.21, 8.24), (8.47, 8.50)),
        (F, (1.34, 1.00)),
        ((-5.23, -5.53), (1.58, 1.54)),
        True,
    ),
    (
        "the mattress, its highest fold under Days's flat top (0.53): the scene's map lands on it",
        (8.44, 0.73, -4.03),
        (11.06, 0.835, 0.36),
        [22],
        ((8.45, 8.48), (11.05, 11.08)),
        ((0.74, 0.435), (0.83, 0.525)),
        ((-4.02, -4.39), (0.35, 0.41)),
        True,
    ),
    (
        "the pillow",
        (8.8, 0.755, -3.52),
        (10.68, 0.96, -2.5),
        [125],
        ((8.45, 8.48), (11.05, 11.08)),
        ((0.76, 0.46), (0.95, 0.69)),
        ((-4.02, -4.39), (0.35, 0.41)),
        True,
    ),
    (
        "the bed's head",
        (8.45, 0.6, -5.46),
        (11.08, 1.25, -4.0),
        [10],
        ((8.46, 8.49), (11.07, 11.10)),
        (F, (1.34, 1.00)),
        ((-5.45, -5.73), (-4.01, -4.38)),
        True,
    ),
    (
        "the bed's foot",
        (8.45, 0.35, 0.33),
        (11.08, 1.0, 1.76),
        [10],
        ((8.46, 8.49), (11.07, 11.10)),
        (F, (1.34, 1.00)),
        ((0.34, 0.40), (1.75, 1.70)),
        True,
    ),
    (
        "the bed's end",
        (8.46, 0.04, 1.66),
        (11.09, 1.47, 1.93),
        [11],
        ((8.47, 8.49), (11.08, 11.12)),
        (F, (1.46, 1.09)),
        ((1.67, 1.63), (1.92, 1.88)),
        True,
    ),
    (
        "the little table's cloth, the goblets and their shadow",
        (3.4, 0.04, -4.6),
        (4.66, 2.1, -3.26),
        [50, 129, 130, 111],
        ((3.58, 3.45), (4.50, 4.21)),
        (F, (1.02, 0.84)),
        ((-4.40, -4.13), (-3.43, -3.30)),
        True,
    ),
    (
        "the looking glass",
        (-8.4, 1.49, -7.35),
        (-8.31, 2.97, -6.44),
        [100],
        ((-8.38, -8.38), (-7.38, -7.38)),
        ((1.50, 1.30), (2.96, 2.71)),
        ((-7.33, -7.48), (-6.45, -6.61)),
        False,
    ),
    (
        "a lantern on its post",
        (-8.5, 1.84, 1.0),
        (-8.0, 3.22, 1.59),
        [135],
        ((-8.48, -8.47), (-8.07, -8.12)),
        ((2.39, 2.22), (3.20, 2.89)),
        ((1.10, 1.09), (1.56, 1.47)),
        True,
    ),
    (
        "the other",
        (8.0, 1.84, 1.0),
        (8.5, 3.22, 1.59),
        [135],
        ((8.07, 8.12), (8.48, 8.47)),
        ((2.39, 2.22), (3.20, 2.89)),
        ((1.10, 1.09), (1.56, 1.47)),
        True,
    ),
    (
        "the speaking pipe, down to the cabin below",
        (2.3, -5.7, -9.0),
        (3.7, 3.45, -6.5),
        [31],
        ((2.67, 2.59), (3.39, 3.23)),
        (F, (2.13, 1.67)),
        ((-8.04, -8.10), (-6.55, -6.89)),
        True,
    ),
]
LID = -0.035  # the lids' tops: Days's lie 0.06 over its floor, on it, not in it
LIDS = [  # KH1's lid (a group), its corners, its hand slot's, Days's corners
    (
        "the left trapdoor",
        14,
        (-5.198, 22.599),
        (-3.698, 24.099),
        (-4.619, 23.811),
        (-4.277, 23.912),
        (-7.25, -2.75),
        (-5.49, -0.99),
    ),
    (
        "the right trapdoor",
        12,
        (3.305, 19.878),
        (4.805, 21.378),
        (3.885, 21.090),
        (4.226, 21.191),
        (5.05, -6.61),
        (6.81, -4.86),
    ),
]


def n(v):
    return (
        f"{v:.4f}".rstrip("0").rstrip(".").replace("-0", "0") if abs(v) < 5e-5 else f"{v:.4f}".rstrip("0").rstrip(".")
    )


def old(p):
    return (np.array(p, float) - T0) / S


def new(p):
    return (np.array(p, float) - T) / S


def words(*vs):
    return " ".join(n(x) for v in vs for x in np.atleast_1d(v))


def moved(lo, hi, axes):
    a = [np.array([ax[k][j] for ax in axes], float) for k in (0, 1) for j in (0, 1)]  # from0 to0 from1 to1
    return words(old(lo), old(hi), old(a[0]), new(a[1]), 0) + " scale " + words((a[3] - a[1]) / (a[2] - a[0]))


def lines(col):
    out = []
    for name, lo, hi, tex, x, y, z, hit in PARTS:
        if col and not hit:
            continue
        out.append(f"# {name}")
        if hit == "gone" and (col or x == same(0)):
            out.append(
                f"move_part {words(old(lo), old(hi), 0, 0, 0, 0, 0, 0, 0)} joined gone"
                + ("" if col else " tex " + " ".join(map(str, tex)))
            )
            continue
        out.append(f"move_part {moved(lo, hi, (x, y, z))} joined" + ("" if col else " tex " + " ".join(map(str, tex))))
    return out


def lid_lines():
    """The lids at Days's size and place, KH1's larger holes floored round them with the planks beside (`shut ... frame`)."""
    out, y = [], 14.05
    for name, _, a, b, sa, sb, da, db in LIDS:
        a, b, sa, sb = (np.array(v) for v in (a, b, sa, sb))
        p, q = new((da[0], LID, da[1])), new((db[0], LID, db[1]))
        p, q = p[[0, 2]], q[[0, 2]]
        k = (q - p) / (b - a)
        m = 0.02
        out.append(f"# {name}, and the floor about it")
        out.append(
            f"move_part {words((a[0] - 0.01, y - 0.06, a[1] - 0.01), (b[0] + 0.01, y + 0.01, b[1] + 0.01), (a[0], y, a[1]), (p[0], new((0, LID, 0))[1], p[1]), 0)} scale {words(k[0], 1, k[1])} joined tex 3"
        )
        out.append(f"shut {words((a[0], y - 0.001, a[1]), (b[0], y + 0.001, b[1]))} frame {words(p + m, q - m)}")
    return out


def placed(name, at, lo, hi, x, y, z):
    """A KH1 object standing at `at` (the map's), its box's sides put on Days's (knots)."""
    out = f"kh1_place {name} {words(at)} 0"
    for i, (c, ax) in enumerate(zip("xyz", (x, y, z))):
        out += f" knots {c} {n(old((ax[0][0],) * 3)[i])} {n(new((ax[0][1],) * 3)[i])} {n(old((ax[1][0],) * 3)[i])} {n(new((ax[1][1],) * 3)[i])}"
    return out


MODEL_TEXT = """# Neverland's room 1 (mi/wd/wd_pp #5, pp_1: the captain's cabin; collision #4) drawn as KINGDOM HEARTS FINAL MIX's
# pp00_01 (kh1_third), its PC model (the .bin's .mvbl) as the PC exe draws it (docs/KH2_MAPS.md, "KH1 rooms" and "The
# Captain's Cabin"), placed by the collision settings' map_frame. Written by tools/hd/kh1_rooms/pp/cabin_fit.py.
map kh1map/pp00_01.bin
# KH1's area (as the collision settings'): the effects its .bin places for it start as it loads (docs/KH2_MAPS.md,
# "KH1 effects").
kh1_area 6
# pp.wdt's area 6 shows 0x340 (its record +4; sub_14017D580): the cabin (group 6) and the two below (8, and 9 with the
# speaking pipe up into this one), seen through its trapdoors, which Days has shut: their lids (12 and 14), whose hand
# slots are holes, and the little table by the right one (16) drawn too.
groups 15340
# The area's own things (pp07.ard): the chair, the piano's stool, the door and the closed door of the cabin below. Not
# the ladder up from it (mo_ldr_7pp6b), whose head stands 0.48 over the floor, through the shut lid, nor the chest on the
# bed (mo_pp_tbox09: Days has none); the two lids (item0) are groups 12 and 14 again.
objects pp07 0 mo_chair_pp7a mo_chair_pp7b mo_dr_7pp9 mo_dr_6pp6b
# EV_PP 44's first camera stands outside the south windows (2.85 16.25 30.70, the map's units), past Days's wall:
# KH1's is left out of that shot
hide_shot 2.7 16 30.5 3 16.5 30.9 -6.4 14 29.3 6.4 18.1 30.4 tex 10 15 32 37 44 45 52 68 92 120
"""
COL_TEXT = """# Neverland's room 1 (mi/wd/wd_pp: collision #4, room model #5 pp_1: the captain's cabin) collides as KINGDOM HEARTS
# FINAL MIX's pp00_01 (kh1_third), the Captain's Cabin of its ship's rooms.
# Written by tools/hd/kh1_rooms/pp/cabin_fit.py.
map kh1map/pp00_01.bin
# The cabin is pp.wdt's area 6: its event faces of group 7 are on (sub_140191040).
kh1_area 6
"""
COL_END = """# Area 6 has the right trapdoor open (no ground on its lid: flags bits 0-2); both lids are drawn shut, so Days's own
# level floor is kept, and the ladder's top under it left out.
keep grounds -11.7 -9.4 11.7 8 y -0.3 0.15
drop 3.3 21.2 4.8 21.5 8.9 14.5
# What KH1's collision lacks, as Days's own: the chair at the table and the piano's stool, their sloping tops, then their
# sides (walls for bodies alone: Days's are not the camera's, part `nocam`).
keep grounds -0.6 3.7 0.6 5.4 y 1 2.2
keep grounds -8.3 4 -7.3 5 y 0.8 1.3
@FENCES
# KH1's invisible ramps before the north wall and over the piano, which held the camera off what is drawn behind them
drop 2.15 18.9 6.1 20 13.9 15.5 camera
drop -7.6 26.6 -5.8 29.2 14.9 17 camera
# The door's sill, 0.14 high and 0.08 before Days's exit (gate 3), left out: it kept everyone from the exit.
drop -3.75 19.15 -2.15 19.25 13.9 14.2
# Days's cabin is the Captain's Cabin 17/12 its size, unturned, its floor (14.05) at Days's -0.06, its beams and ceiling
# then at Days's (4.54, 5.5): the door at x -5.23..-3.10, z -8.25 (Days's gate 3: -5.32..-3.13, -8.19), the posts at x
# 7.9, z -5.4 and 1.74 (Days's 7.9, -5.5, 1.7), the front wall at 6.93 (Days's 7.17).
map_frame 1.4167 1.4167 1.4167 0 0 0 0 -19.959 -35.29
"""


def fence(y0, y1, *line):
    """A wall for bodies along the room's x z places."""
    return (
        f"fence {n(new((0, y0, 0))[1])} {n(new((0, y1, 0))[1])} "
        + " ".join(f"{n(new((x, 0, z))[0])} {n(new((x, 0, z))[2])}" for x, z in line)
        + " bodies"
    )


SEAT = [
    3.86,
    4.15,
    4.45,
    4.75,
    5.04,
    5.33,
]  # the chair's sides, each stretch as high as its sloping top there (1.06 to 2.13)
FENCES = [
    fence(
        -0.1,
        round(1.06 + (z0 - 3.86) * 0.732 + 0.08, 2),
        *([(-0.484, z1), (-0.484, z0)] if side else [(0.484, z0), (0.484, z1)]),
    )
    for side in (0, 1)
    for z0, z1 in zip(SEAT, SEAT[1:])
]
FENCES += [
    fence(-0.1, 2.13, (0.484, 5.33), (-0.484, 5.33)),
    fence(-0.1, 0.83, (-8.21, 4.11), (-7.4, 4.11), (-7.4, 4.89), (-8.21, 4.89), (-8.21, 4.11)),
]
OBJECTS = [
    (
        "the chair at the table",
        "mo_chair_pp7a",
        ((-0.62, -0.49), (0.62, 0.49)),
        ((0.13, RUG), (3.03, 2.38)),
        ((4.02, 4.41), (5.23, 5.40)),
    ),
    (
        "the piano's stool",
        "mo_chair_pp7b",
        ((-8.03, -8.12), (-7.40, -7.51)),
        ((0.07, -0.06), (0.77, 0.51)),
        ((3.70, 4.19), (4.30, 4.81)),
    ),
]
AT = {"mo_chair_pp7a": (0, 14.315, 28.157), "mo_chair_pp7b": (-5.444, 14.302, 27.734)}


if __name__ == "__main__":
    model = (
        MODEL_TEXT
        + "".join(f"# {c}\n{placed(o, AT[o], None, None, x, y, z)}\n" for c, o, x, y, z in OBJECTS)
        + "\n".join(lines(False) + lid_lines())
        + "\n"
    )
    col = COL_TEXT + "\n".join(lines(True)) + "\n" + COL_END.replace("@FENCES", "\n".join(FENCES))
    for f, text in ((MODEL, model), (COL, col)):
        p = Path(MADE, "graphics", f)
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(text, encoding="utf-8", newline="\n")
