"""deck_fit.py: pp rooms 0 and 6's settings (the pirate ship's deck, KH1's pp00_02 area 8): Days's rocks of
map 4 about it in three dimensions, KH1's doors, wheel, table and chair on Days's places, its decks at Days's heights."""

from pathlib import Path
import numpy as np
from lib import MADE

S, T = 1.3, np.array([0, 0, 6.66])
SEA = -7.83  # KH1's sea, the room's units
TINT = ".55 .57 .64"  # Days's rocks as dark as KH1's night has its ship beside Days's (its planks about 0.4 as light)


def n(v):
    v = f"{v:.4f}".rstrip("0").rstrip(".")
    return "0" if v in ("-0", "") else v


def words(*vs):
    return " ".join(n(float(x)) for v in vs for x in np.atleast_1d(v))


def m(p):
    return (np.array(p, float) - T) / S  # the room's units to the map's


def turn(a):
    a = np.radians(a)
    return np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]])


# --- the rocks: map 4's (its room 5 model, pp_05) laid on map 0's by the rocks both have: x0 = z4 + 117.5, z0 = 30 - x4
R4, AT4 = turn(90), np.array([117.5, SEA - 0.17, 30])
P4, P0 = "mi/wd/wd_pp:11/mdl/pp_05", "mi/wd/wd_pp:3/mdl/pp_2"


def box4(lo, hi):
    """Map 4's box of one of map 0's (a little wider)."""
    q = [R4.T @ (np.array(c, float) - AT4) for c in (lo, hi)]
    return words(np.minimum(*q) - 0.6, np.maximum(*q) + 0.6)


def foot(shapes):
    """Days's blue sea painted along those rocks' pictures' lowest rows (rock00 and rock02, which tile, have none)."""
    return "" if shapes in ("rock00", "rock02") else "foot 0.125 "


def rock4(shapes, extra="", about=None, by=0):
    t = AT4 if about is None else turn(by) @ (AT4 - about) + about
    return f"game_shapes {P4} {n(1 / S)} {n((90 + by) % 360)} {words(m(t))} {extra}{' ' if extra else ''}{foot(shapes)}tint {TINT} shapes {shapes}"


# rocks with no back, which map 4 never shows: those map 0 has too are map 0's; the others turned about their middles
TURNED = [
    ("rock04", (-4, -8.2, 68), (20, 3.7, 92), (7.8, 0, 79.8), 75),
    ("rock05", (15, -8.2, 30), (22, 0.6, 50), (18.3, 0, 39.8), 90),
    ("rock05", (28, -8.2, -9), (39, -3.7, 4), (33.1, 0, -2.3), 185),
    ("rock05", (0, -8.2, 47), (11, 1.4, 60), (5.4, 0, 53.4), 105),
]
RIDGE = ((11, -8.2, 1.5), (109, 6.5, 51))
SPIKE = ((12, -8.2, -18), (24, 13.6, 2))
LOW = ((27, -8.2, -32.5), (40, -1.5, -13))


def rocks():
    b = [box4(lo, hi) for _, lo, hi, _, _ in TURNED]
    out = [
        "# Days's rocks about the ship: those of its map 4 (wd_pp #11, pp_05), where they are whole, in the places its own",
        '# pictures of them have here (docs/KH2_MAPS.md, "The pirate ship\'s deck"): found by the rocks both maps have,',
        "# x = z4 + 117.5, z = 30 - x4 in Days's units. Their feet without the blue of Days's sea (`foot`),",
        "# in the rocks Birth by Sleep's Neverland has (pp01: its rocks' tops, layered cliffs and columns), as light as Days's are",
        "wear rock00 bbsmap/pp01/pp_cl00.dds 2 2",
        "wear rock02 bbsmap/pp01/pp_cl00.dds",
        "wear 05rock01 bbsmap/pp01/pp_ro10.dds",
        "wear 05rock05 bbsmap/pp01/pp_ro10.dds",
        "wear 05rock03 bbsmap/pp01/pp_ro11.dds 1 2 joined",
        "wear 05rock03_2 bbsmap/pp01/pp_ro11.dds",
        "wear 05rock04 bbsmap/pp01/pp_ro11.dds",
        "wear rock01 bbsmap/pp01/pp_ro10.dds",
        "# and, as there, the tops' rock broken unevenly over the cliffs' edges",
        "edge bbsmap/pp01/pp_cl02m.dds 2.6 4.85 rock00 rock02",
        "waves 56 9.5 1.15 5 8.2 2.75 rock01 rock02 rock03 rock03_2 rock04 rock05",
        rock4("rock00"),
        rock4("rock03 rock03_2"),
        rock4("rock02", "but " + box4(*SPIKE)),
        rock4("rock01", f"but {box4(*RIDGE)} but {box4(*LOW)}"),
        "# the ridge to the ship",
        rock4("rock01", "box " + box4(*RIDGE)),
        rock4("rock04", "but " + b[0]),
        rock4("rock05", " ".join("but " + x for x in b[1:])),
        "# four with no faces towards the ship, turned about their middles to show it those they have",
    ]
    for (s, lo, hi, c, by), x in zip(TURNED, b):
        out.append(rock4(s, "box " + x, np.array(c, float), by))
    at = words(m((0, -0.3, 0)))
    out += [
        "# two more open ones, which this map has itself",
        f"game_shapes {P0} {n(1 / S)} 0 {at} tint {TINT} shapes rock02",
        f"game_shapes {P0} {n(1 / S)} 0 {at} box 25 -9 -30 39 0 -9 foot 0.125 tint {TINT} shapes rock01",
        "# and the far ones, flat pictures in Days, made solid: in those cliffs, the cards' few texels too big",
        f"game_shapes {P0} {n(1 / S)} 0 {at} solid skin bbsmap/pp01/pp_ro10.dds 12 tint {TINT} shapes rock_a04",
        "# The seven left open where map 4 or this one never shows them, shut",
        "seal_shapes",
        "# All of them end at the sea (texture 52) and stand upside down in it, black under its whole surface as KH1's ship does",
        "reflect 52 0.1 0",
    ]
    return out


HEAD = {
    0: """# Neverland's room 0 (mi/wd/wd_pp #3, pp_2: the pirate ship's deck; collision #2) drawn as KINGDOM HEARTS FINAL MIX's
# pp00_02 (kh1_third), its PC model (the .bin's .mvbl) as the PC exe draws it (docs/KH2_MAPS.md, "KH1 rooms" and "The
# pirate ship's deck"), placed by the collision settings' map_frame. Written by tools/hd/kh1_rooms/pp/deck_fit.py.
""",
    6: """# Neverland's room 6 (mi/wd/wd_pp #16, pp_02_dp: the pirate ship's deck, its upper door shut; collision #2) drawn as
# KINGDOM HEARTS FINAL MIX's pp00_02 (kh1_third), its PC model (the .bin's .mvbl) as the PC exe draws it
# (docs/KH2_MAPS.md, "KH1 rooms" and "The pirate ship's deck"), placed by the collision settings' map_frame. Written by
# tools/hd/kh1_rooms/pp/deck_fit.py.
""",
}
BODY = """map kh1map/pp00_02.bin
# KH1's area (as the collision settings'): the effects its .bin places for it start as it loads (docs/KH2_MAPS.md,
# "KH1 effects").
kh1_area 8
# The groups pp.wdt's area 8 shows (its record +4: 0x1f; sub_14017D580): 0 to 4, the ship and the sea about it.
groups 1f
"""


def model(room, extra):
    return HEAD[room] + BODY + "\n".join(extra + rocks()) + "\n"


if __name__ == "__main__":
    from deck_parts import extra, collision, door  # the decks, props and doors

    for rel, text in (
        ("mi/wd/wd_pp#3/mdl/pp_2.kh2map.txt", model(0, extra(0))),
        ("mi/wd/wd_pp#16/mdl/pp_02_dp.kh2map.txt", model(6, extra(6))),
        ("mi/wd/wd_pp#2/collision.kh2map.txt", collision()),
        ("mo/mo#47/mdl/pp_02door.kh2map.txt", door()),
    ):
        p = Path(MADE, "graphics", rel)
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(text, encoding="utf-8", newline="\n")
