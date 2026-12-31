"""deck_parts.py: deck_fit.py's lines for the deck itself (heights, props, doors)."""

import numpy as np
from deck_fit import S, T, m, n, words

# KH1's decks on Days's, the room's units: the sea, the main deck, the foredeck, the middle and the stern ones, and what
# stands above the cabin left
DECKS = [(-7.83, -7.83), (0, -0.075), (2.39, 2.32), (6.25, 6.28), (12.78, 12.68), (19, 19), (60, 60)]
WARP = [
    "# KH1's decks at Days's heights (its collision: main -0.07, foredeck 2.32, middle 6.28, stern 12.68)",
    "stretch_warp y x -100 100 0 " + " ".join(words(a / S, b / S) for a, b in DECKS),
]


def part(name, lo, hi, a, b, scale, tex, col):
    """A thing in the box lo..hi moved from a to b (its corner) and sized about it, the room's units before the warp."""
    return [
        f"# {name}",
        f"move_part {words(m(lo), m(hi), m(a), m(b), 0)} scale {words(*scale)} joined"
        + ("" if col else " tex " + " ".join(map(str, tex))),
    ]


TABLE = (
    "the table and what lies on it, at Days's table",
    (-5.3, 12.72, 24.0),
    (-2.05, 14.5, 26.28),
    (-5.16, 12.78, 24.17),
    (-5.09, 12.78, 23.47),
    (0.987, 0.943, 0.912),
    [2, 15, 44, 49],
)
CHAIR = (
    "its chair, at Days's",
    (-4.2, 12.8, 26.3),
    (-3.2, 14.4, 27.2),
    (-4.15, 12.86, 26.35),
    (-4.09, 12.8, 25.38),
    (0.933, 0.94, 0.84),
    [23],
)


# KH1's crates stay (the user, 2026-12-19), but for those on a place of the game's: mission 903 starts one at 6.64 19.34
# (two of the middle deck's and the one on them, EV_PP 42's camera among them too) and has -8.71 10.14 examined (the main
# deck's two there)
OUT = [
    ((5.40, 6.24, 19.08), (7.01, 7.96, 20.60)),
    ((7.03, 6.24, 18.99), (8.56, 7.96, 20.43)),
    ((6.69, 7.96, 18.99), (8.34, 9.68, 20.58)),
    ((-10.02, 0, 9.74), (-8.46, 1.73, 11.31)),
    ((-10.05, 1.73, 9.79), (-8.59, 2.95, 11.25)),
]


# the crates left, each (bottom, top, its corners from above), for the collision: KH1 hulls each pile as one, the taken
# crates with it (PILES: where those hulls are)
LEFT = [
    (6.2, 7.96, [(7.1, 20.53), (8.57, 20.48), (8.62, 21.88), (7.15, 21.93)]),
    (6.2, 7.96, [(5.3, 20.62), (7.12, 20.65), (7.14, 22.04), (5.28, 22.01)]),
    (7.9, 9.68, [(6.46, 20.58), (8.8, 20.67), (8.7, 22.06), (6.37, 21.96)]),
    (-0.05, 1.73, [(-9.89, 11.45), (-8.4, 11.95), (-8.9, 13.43), (-10.39, 12.93)]),
    (-0.05, 1.73, [(-8.45, 12.02), (-6.2, 11.55), (-5.9, 13.1), (-8.2, 13.48)]),
    (-0.05, 1.73, [(-8.33, 10.02), (-6.79, 9.75), (-6.52, 11.3), (-8.06, 11.56)]),
    (1.68, 3.46, [(-9.66, 11.19), (-8.22, 11.79), (-8.82, 13.23), (-10.26, 12.63)]),
    (1.68, 3.17, [(-8.03, 11.41), (-6.78, 11.76), (-7.13, 13.01), (-8.38, 12.66)]),
    # the table (to the rail before it), its chair's seat and back, the basket and the box beside them
    (12.7, 13.69, [(-5.09, 23.3), (-2.12, 23.3), (-2.12, 25.32), (-5.09, 25.32)]),
    (12.7, 13.39, [(-4.07, 25.32), (-3.27, 25.32), (-3.27, 25.9), (-4.07, 25.9)]),
    (12.7, 14.28, [(-4.07, 25.9), (-3.27, 25.9), (-3.27, 26.08), (-4.07, 26.08)]),
    (12.7, 13.16, [(-5.1, 26.15), (-4.69, 26.15), (-4.69, 26.57), (-5.1, 26.57)]),
    (12.7, 13.56, [(-2.01, 23.88), (-0.95, 23.88), (-0.95, 24.76), (-2.01, 24.76)]),
    # gaps a body hung in: between the stern's chest and barrel, the main deck's box and gun, a box and the rail, the bell's posts
    (12.7, 13.56, [(6.9, 28.2), (7.85, 28.2), (7.85, 29.4), (6.9, 29.4)]),
    (-0.05, 0.78, [(9.7, 8.15), (10.75, 8.15), (10.75, 9.85), (9.7, 9.85)]),
    (6.2, 7.01, [(-9.5, 17.2), (-8.4, 17.2), (-8.4, 18.2), (-9.5, 18.2)]),
    (3.5, 4.41, [(-1.83, -3.18), (-1.15, -3.18), (-1.15, -2.44), (-1.83, -2.44)]),
]
# KH1's rope ladders, solid there; a body hung between them and the limit, and Days's stop no one
ROPES = [((0.45, 3.6, -5.6), (11.2, 25.325, -2.1)), ((0.45, 7.6, 15.2), (11.2, 28.752, 18.6))]
PILES = [
    ((4.8, 6.2, 18.8), (9.2, 11.6, 22.3)),
    ((-10.8, -0.05, 9.5), (-6, 5, 13.8)),
    ((-5.45, 12.72, 23.2), (-1.1, 14.6, 27.4)),
]


def hulls():
    out = [
        "# KH1's hulls about each pile of crates (the taken ones in it) and the table out; each thing left its own. The middle ones' edges may",
        "# be caught, as Days's crate's there (top 9.12)",
    ]
    for lo, hi in PILES:  # (its walls from the deck up, its tops from over it: the deck's own faces stay)
        for up, what in ((0, " walls"), (0.1, "")):
            a, b = m(lo), m(hi)
            out.append("drop " + words(a[0], a[2], b[0], b[2], a[1] + up, b[1]) + what)
    out.append("# its rope ladders stop no one, as Days's")
    for lo, hi in ROPES:
        for a, b in ((lo, hi), ((-hi[0], *lo[1:]), (-lo[0], *hi[1:]))):
            a, b = m(a), m(b)
            out.append("drop " + words(a[0], a[2], b[0], b[2], a[1], b[1]) + " ropes")
    out += [
        f"crate {words(lo / S, hi / S)} " + " ".join(words(x / S, (z - T[2]) / S) for x, z in line)
        for lo, hi, line in LEFT
    ]
    return out + ["catch 5 20 9 22.3 y 7.5 10"]


def crates(col):
    tex, out, g = (
        "" if col else " tex 14",
        [
            "# the crates standing on a place of the game's (mission 903's start at 6.64 19.34, what it has examined at",
            "# -8.71 10.14) out, the others KH1's",
        ],
        np.array([0.04, 0.04, 0.04]),
    )
    for lo, hi in OUT:
        out.append(f"move_part {words(m(lo - g), m(hi + g), m(lo), m(lo), 0)} joined gone{tex}")
    return out


# the crow's nests at Days's heights (their floors 25.59, 33.23, 29.0 at 24.22, 31.72, 27.59: what lies and hangs in them
# there), each mast's own, what is above and below left
def nest(z0, z1, sail, yard, on, bottom, floor, to, top):
    """The mast between z0 and z1: above `sail` its yard's top to Days's, its nest (bottom, floor, the lamps' top) whole"""
    d = floor - to
    k = [(-20, -20), (sail, sail), (yard, on), (bottom, bottom - d), (top, top - d), (top + 1.5, top + 1.5), (70, 70)]
    z = words((z0 - T[2]) / S, (z1 - T[2]) / S)
    return f"stretch_warp y z {z} 0 " + " ".join(words(a / S, b / S) for a, b in k)


NESTS = [
    "# KH1's yards and crow's nests at the heights of Days's, each mast's own",
    nest(-7.9, -1.8, 21.3, 23.65, 23.42, 25.33, 25.59, 24.22, 27.45),
    nest(2.9, 8.9, 28.5, 31.5, 30.88, 32.97, 33.23, 31.72, 34.95),
    nest(12.9, 18.9, 24.6, 27.3, 26.79, 28.75, 29, 27.59, 30.6),
]
# what the heights move by a few hundredths: its pictures stay as laid (carried on, the fore nest's bow wore another board)
TILES = [
    "# The pictures stay as KH1 lays them on these (carried on over the new heights they met wrong)",
    "stretch_tile " + " ".join(f"{t}:none" for t in (10, 12, 13, 18, 21, 26, 28, 31, 36, 39, 42)),
]
# Scenes' cameras: EV_PP 20's stands among the starboard guns, which Days has none of
SHOTS = [
    "# the gun EV_PP 20's camera stands in (Days has none there) out of its shot",
    f"hide_shot {words(m((8, 0.8, 5.5)), m((10, 1.6, 6.6)), m((7.8, -0.1, 6.6)), m((11.4, 1.7, 8.4)))} tex 57 58",
]


def extra(room):
    doors = "mo_dr_9pp6a" + (" mo_dr_9pp7" if room == 6 else "")
    return [
        "# KH1's objects (docs/KH2_MAPS.md, \"KH1 objects\"), as pp09.ard's program 0 places them: the flags up the masts, the",
        "# wheel and the door under the stern deck, which Days has shut"
        + (", and the captain's cabin's, shut in this room:" if room == 6 else "."),
        *(
            ["# room 0 has it open, and its scenes hang it there themselves (mo/mo #47, pp_02door)."]
            if room == 6
            else [
                "# The captain's cabin's stands open in this room; its scenes hang a door in it themselves (mo/mo #47, pp_02door)."
            ]
        ),
        f"objects pp09 0 mo_hata_pp9a mo_hata_pp9b mo_hata_pp9c mo_kaji_pp9 {doors}",
        "# The flags wave as KH1 has them from their spawn (their motion 0, 220 frames over and over).",
        "kh1_play mo_hata_pp9a mo_hata_pp9b mo_hata_pp9c",
        *part(*TABLE, False),
        *part(*CHAIR, False),
        *crates(False),
        *WARP,
        *NESTS,
        *TILES,
        *SHOTS,
    ]


# Days shuts the whole ship in by tall walls at its rails; KH1 lets one fly about it. One side's half of it (x z), along
# the inside of KH1's rails (0.05 behind them, and behind Days's gate at 10.475), from the bow to the stern
RAIL = [
    (0, -18),
    (2.46, -18),
    (2.46, -18.9),
    (4.55, -18.9),
    (5.0, -18.4),
    (5.92, -17.25),
    (7.05, -15.75),
    (7.92, -14.25),
    (8.45, -12.75),
    (8.95, -11.25),
    (9.36, -9.5),
    (9.75, -7.25),
    (10.15, -5),
    (10.45, -3),
    (10.6, -1),
    (10.64, 1),
    (10.64, 10.3),
    (10.1, 12),
    (9.6, 13.3),
    (9.5, 14),
    (9.35, 16),
    (9.25, 17.6),
    (9.1, 18.4),
    (8.95, 20.2),
    (8.85, 20.5),
    (7.95, 22.4),
    (7.95, 32),
    (7.2, 33.4),
    (5.5, 34.6),
    (3.7, 35.4),
    (0, 35.5),
]
# KH1's collision has no wall behind the crates: the drawn ones, on both sides of the two decks
BACKS = [
    (6, 9.64, [(3.6, 22.02), (5.2, 21.97), (9.4, 21.95)]),
    (9.4, 12.68, [(3.6, 22.54), (5.29, 22.54), (7.82, 22.33), (9.4, 22.2)]),
    (6, 12.4, [(-9.6, 21.85), (-7.9, 21.75)]),
    (-0.5, 6, [(-11, 13.45), (-6, 13.55)]),
    (-0.5, 6, [(9.4, 13.45), (10.9, 13.45)]),
]
# the bowsprit: KH1's hull about it is wider than it is drawn and leaves slots a body falls in; out, and a slope laid on the
# log as drawn (its crown 0.24 at -15.5, 2.93 at -19), as Days's wedge there is one (x 0.85 each way), to the limit
BOW = ((-2.9, -1, -24), (2.9, 4.7, -14.4))
LOG = (-0.2, [(-0.55, -0.1, -15.06), (0.55, -0.1, -15.06), (0.55, 2.95, -19.03), (-0.55, 2.95, -19.03)])


def fences():
    f = lambda lo, hi, line, who: (
        f"fence {n(lo / S)} {n(hi / S)} " + " ".join(words(x / S, (z - T[2]) / S) for x, z in line) + who
    )
    whole = RAIL + [(-x, z) for x, z in RAIL[-2:0:-1]] + RAIL[:1]
    return [
        "# the ship shut in at its rails, as Days has it (KH1 flies out over the sea)",
        f(-8, 60, whole, " bodies"),
        "# the bowsprit a slope as drawn, as Days's, in place of KH1's hull about it (wider, with slots a body falls in)",
        "drop " + words(m(BOW[0])[0], m(BOW[0])[2], m(BOW[1])[0], m(BOW[1])[2], m(BOW[0])[1], m(BOW[1])[1]),
        f"wedge {n(LOG[0] / S)} " + " ".join(words(x / S, y / S, (z - T[2]) / S) for x, y, z in LOG[1]),
        "# and KH1's walls behind its crates, which its collision has not got (its leaning board there, which a body "
        "stood on and fell through, a straight wall)",
        "drop "
        + words(m((5, 9.5, 21.85))[[0, 2]], m((8, 13, 22.65))[[0, 2]], m((5, 9.5, 21.85))[1], m((8, 13, 22.65))[1])
        + " walls",
        *(f(*b, "") for b in BACKS),
    ]


def collision():
    old = (__import__("pathlib").Path(__file__).parent / "deck_collision_head.txt").read_text(encoding="utf-8")
    return old.rstrip("\n") + "\n" + "\n".join(hulls() + fences() + WARP + NESTS) + "\n"


def door():
    return """# The captain's cabin's door on the pirate ship's deck (mi/wd rooms 0 and 6), a scene's own object in Days (mo/mo #47,
# pp_02door: one leaf hung on its node `door`, which EV_PP 42 turns open and EV_PP 14 leaves shut) drawn as KINGDOM
# HEARTS FINAL MIX's skull door (pp09's mo_dr_9pp7) on that hinge, as KH1's doorway is wide (docs/KH2_MAPS.md, "The
# pirate ship's deck"); its model's units are the room's. Written by tools/hd/kh1_rooms/pp/deck_fit.py.
map kh1map/pp00_02.bin
objects pp09 0 mo_dr_9pp7
prop_object mo_dr_9pp7
prop_shape door
kh1_place mo_dr_9pp7 -2.582 6.28 22.65 0 scale 1.3 1.296 0.8
"""
