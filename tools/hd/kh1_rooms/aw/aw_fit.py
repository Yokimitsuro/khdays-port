"""aw_fit.py: the lines that fit KH1's aw00_02 (area 1) to Days's Bizarre Room (rooms 1 and 10; aw_fit_mini.py room 5),
in the drawing's settings (wd_aw#5 aw_02, wd_aw#31 aw_0204_1) and the collision's (wd_aw#4, wd_aw#30): all after their
line MARK, what is before it kept (written by hand: the map, its area, groups, objects).
All in the map's units (room = map * (1.436, 1.45, 1.469) + (0.27, 0, 0)). Below the rail the walls are KH1's,
cut at Days's rail (a warp closing KH1's extra 2.84 under it: its tiles and their pictures as they are), above it
drawn out to Days's ceiling; each object (doors, timbers that are not upright, furniture, pictures) is a
`move_part` (held) scaled whole at Days's size and place, the walls' holes warped onto them; flat surfaces drawn
out keep their pictures' size, tiled (`stretch_still ... like ... tile`). Measurements: docs/KH2_MAPS.md,
"Wonderland's Bizarre Room".
"""

from pathlib import Path

from lib import KEPT, MADE

MARK = "# -- the fit to Days's room (tools/hd/kh1_rooms/aw/aw_fit.py)"

FX, FY, FZ, TX = 1.436, 1.45, 1.469, 0.27

STRETCHES = [(10.45, 0.2431, 17.55, False)]  # above the rail alike to Days's ceiling (36.84), 1.014 of KH1's
# Under the rail KH1's rows of tiles (2.1 tall, the top one 2.2) are cut to Days's rail (5.6138) only where the paper
# is blank: a carrot (-c7104) fills its tile's middle (0.098..0.902 of its picture: 0.19..1.89 up a row), so the rows'
# meeting gaps lose 0.253 each, the third row's top 0.18, and the fourth row (behind KH1's rail) all; every motif whole
RAIL = 5.6138
BANDS = [(2.015, 2.268), (4.115, 4.368), (6.1198, 8.45)]
# wall textures whose pictures keep their size below the rail, where the walls are squeezed (tiled); not the pictures
# (rail -e7101, panels -c7103, windows, the doorway's frame)
STILL = [
    49,
    11,
    10,
    5,
    22,
    16,
    8,
    52,
    43,
    12,
    4,
    44,
    25,
]  # (not the carrots: their tiles go whole)  # (and the floor, the hearth's slate and edging)


# (wall, texture, a place in its most common mapping below the rail)
WALLPAPER = [
    ("x+", 8, (14.0, 3.5, 9.333)),
    ("x+", 49, (14.0, 3.5, -10.667)),
    ("x-", 49, (-14.0, 2.8, 9.333)),
    ("x-", 52, (-14.0, 3.5, 10.667)),
    ("z+", 49, (10.667, 3.5, 14.0)),
    ("z+", 52, (-11.333, 5.6, 14.0)),
    ("z-", 11, (-4.667, 2.8, -14.0)),
    ("z-", 49, (-12.667, 1.4, -14.0)),
]


def cut(y):
    """Where the cut takes a height of KH1's (after the stretches)."""
    return y - sum(min(max(y - a, 0.0), b - a) for a, b in BANDS)


def uncut(t):
    """A height of KH1's the cut takes to `t` (the lowest)."""
    out = t
    for a, b in BANDS:
        if t > cut(a) + 1e-6:
            out += b - a
    return out


def f(y):
    """A height of the map where the stretches and the cut take it."""
    for at, by, over, squeeze in STRETCHES:
        y = y + (-by if squeeze else by) * min(max((y - at) / over, 0.0), 1.0)
    return cut(y)


def scaled(s, top):
    """Knots of a y-warp (before the cut) that, with the cut, take a hole's heights to `s` times KH1's up to `top`."""
    knots = [(0.0, 0.0)]
    for a, b in BANDS:
        y = cut(a) / s
        if y < top - 1e-6:
            knots += [(y, a), (y + 0.001, b)]
    return knots + [(top, uncut(top * s))]


def mx(x):
    return (x - TX) / FX


def mz(z):
    return z / FZ


def my(y):
    return y / FY


def n(v):
    return f"{v:.4f}".rstrip("0").rstrip(".") if abs(v) > 1e-9 else "0"


MOVES = []  # (comment, box, from, to, scale xyz, tex, collision options or None, or (options, its own scale xyz))


def move(comment, box, frm, to, scale, tex, col=None):
    if not isinstance(scale, (tuple, list)):
        scale = (scale, scale, scale)
    MOVES.append((comment, box, frm, to, scale, tex, col))


def rigid(comment, box, frm, s, tex, to_xz=None, col=None):
    """A decoration with no Days counterpart: size s, where the stretches take its `from` height."""
    x, y, z = frm
    tx, tz = to_xz if to_xz else (x, z)
    move(comment, box, frm, (tx, f(y), tz), s, tex, col)


# -- west wall
# Days's chair00: two armchairs x -19.76..-16.89, 5.96 tall, z 3.81..8.39 and 8.39..12.97; KH1's 3.59 by 7.29 by 5.88
CH = (2.87 / 3.59, 5.96 / 7.29, 4.58 / 5.88)
# (their boxes meet half way between them: a face across the gap cut there, each half with its chair)
for i, (z0, z1, b0, b1, dz) in enumerate([(0.05, 4.05, 0.04, 4.1, mz(3.81)), (4.15, 8.15, 4.1, 8.16, mz(8.39))]):
    move(
        f"armchair {i + 1} (-107100, -117100) on Days's chair00",
        (-13.95, -0.05, b0, -11.4, 5.05, b1),
        (-13.925, 0, z0),
        (mx(-19.76), 0, dz),
        CH,
        [0, 1],
        "floors_stay stay x -14",
    )
# Days's box (x -15.43..-13.45, z 12.79..14.77, 1.42 tall) is KH1's lower crate (-87102, 1.74 tall): both crates and
# their books at its size (0.81), the lower on Days's box; before the desk, whose box holds them (its collision
# taken by the first). The upper crate is hidden (a top Days hasn't) and the stack's collision (one block
# to 2.4, among the desk's and an armchair's faces in KH1's own place) squashed to Days's box's top (1.42)
move(
    "the two crates and books on Days's box",
    (
        -11.8,
        -0.05,
        7.2,
        -9.65,
        2.55,
        9.25,
    ),  # (to 2.55: the stack's ledge top, 0x400, at 2.5)
    (-10.55, 0, 8.18),
    (mx(-14.44), 0, mz(13.78)),
    0.81,
    [24, 59],
    # (its collision's box to 2.43: the stack's top is 2.40, the desk's front edge and top from 2.45 run on over it,
    # and a box to the drawing's 2.55 took that piece of the desk's top with the crates, a hole in it; F12, 2026-12-16)
    ("floors_stay", (0.81, my(1.42) / 2.4, 0.81), (-11.8, -0.05, 7.2, -9.65, 2.43, 9.25)),
)
# Days's desk x -19.84..-12.36, 3.29 tall, z 12.92..20.54; KH1's (-1684e3, its top -a7105) 6 by 2.5 by 6
DESK = ((19.84 - 12.36) / FX / 6, 3.29 / FY / 2.5, (20.54 - 12.92) / FZ / 6)
move(
    "the desk on Days's desk",
    (-14.05, -0.05, 7.95, -7.95, 2.55, 14.05),
    (-14, 0, 14),
    (mx(-19.84), 0, mz(20.54)),
    DESK,
    [74, 38],
    # (KH1's south wall stands at z 13.8 below its rail, x -7.6 and east: its piece in the box stays too; the walk found
    # it moved with the desk, a gap at the wall)
    "floors_stay stay x -14 stay z 14 stay z 13.8",
)
# the two sconces on the west wall (-c7106, -a7103, z -5.9 and 8.8): not drawn (user, 2026-12-16; hide_faces below)
rigid(
    "the lion's head (-f7100, -d7101)",
    (-14.05, 14.45, -9.25, -12.1, 18.65, -4.7),
    (-14, 16.57, -6.99),
    1.0,
    [68, 56],
)
rigid(
    "the picture (-67101)",
    (-14.05, 12.0, -2.05, -13.5, 16.35, 4.05),
    (-14, 14.17, 1.0),
    1.0,
    [17],
)
rigid(
    "the hooks (-a7101)",
    (-14.05, 16.6, 6.0, -13.75, 17.0, 6.25),
    (-14, 16.8, 6.1),
    1.0,
    [34],
)
rigid(
    "the books in the corner (-d7104, -d7105)",
    (-14.05, 10.75, -13.85, -12.4, 13.35, -12.1),
    (-14, 10.8, -14),
    1.0,
    [59, 60],
)
rigid(
    "the shelf (-87100)",
    (-14.05, 10.35, 6.95, -13.75, 12.45, 8.2),
    (-14, 11.4, 7.6),
    1.0,
    [22],
)

# -- south wall
# Days's obj00 x -12.20..-8.73, y 5.00..7.46; KH1's rabbit (-a7104) 3.45 by 2.87: alike every way, their middles met
move(
    "the rabbit picture on Days's obj00",
    (-8.7, 3.95, 13.35, -6.2, 6.05, 13.85),
    (-7.425, 4.994, 13.8),
    (mx(-10.465), my(6.23), 13.8),
    0.926,
    [37],
)
# Days's obj01 x 7.11..12.88, y 9.19..14.14; KH1's carrot frame (-d7102) 6.31 by 5.66
move(
    "the carrot frame on Days's obj01",
    (4.2, 9.95, 13.3, 8.7, 13.95, 13.85),
    (6.431, 11.967, 13.8),
    (mx(9.995), my(11.665), 13.8),
    0.894,
    [57],
)
# Days's window01 x -3.70..8.21, y 16.24..24.32; KH1's (-d7100, -a7100; the -e7100 frame on it) 11.49 by 7.69: at
# UP 12.02 by 8.04
UP = (25.407 - 7.6138) / (28.0 - 10.45)  # above the rail: the windows held at it, their holes in walls drawn so
rigid(
    "the south window (and the frame on it), Days's window01's size",
    (-5.0, 14.25, 13.7, 5.1, 20.1, 14.05),
    (1.0, 17.35, 14.0),
    UP,
    [55, 33, 63, 16],
)
# the south door (its frame -17100, its leaf -87100, the bar behind it -67100) on Days's door01 (arch 7.13 tall, x
# -2.95..4.46): scaled whole to its height, its hole in the wall warped onto it
SD, SD_TO = my(7.13) / 7.8, mx(0.755)


SOUTH_FADE = (
    0.3  # (the paper beside the door's strip its height eased to the strip's over this, the carrot tiles' edges)
)


def south_x(x):
    return SD_TO + x * SD


move(
    "the south door at Days's door's height",
    (-4.05, -0.05, 13.6, 4.05, 7.85, 14.3),
    (0, 0, 14),
    (SD_TO, 0, 14),
    SD,
    [5, 22, 16],
)
# Days's tap00 x 18.21..20.30, y 10.41..12.35, z 17.92..19.52 (on the east wall, just over its rail); KH1's (-a7102,
# -d7103) at half, over KH1's rail as drawn (its top 10.433) as KH1's is, its wall plate 10.904..12.146 (at Days's
# height its foot was in the rail)
move(
    "the tap on Days's tap00",
    (10.6, 10.15, 10.8, 14.05, 13.3, 13.0),
    (14, 11.725, 11.9),
    (14, cut(10.433) + 0.5 * (11.725 - 10.433), mz(18.72)),
    0.5,
    [35, 58],
    "stay x 14",
)

# -- north wall: KH1's window (-87100, -d7100, -97101) 8.91 by 7.7 fills its stone panel, as the wall is drawn (Days's
# window00, 6.76 by 5.93, is smaller in a wall of another design)
# the doorway to gate03 (-47101, its passage's floor; KH1 x -11..-7, 4.0 tall, its opening x -10..-8, 3.1 up) as tall
# as Days's door01 (its frame x -14.11..-10.74 and 3.15 tall at the wall, the opening x -13.33..-11.49, 2.32..2.56
# up; its 4.72 by 3.48 the black panel 2.2 behind): opening 1.57 by 2.45, the gate's thorns (2.41 by 2.55) over it;
# on door01's middle, over the hole the north wall's warp puts within it (user, 2026-12-16: 0.82 was too big)
DW, DW_FROM, DW_TO = 3.15 / FY / 4.0, -9.0, mx(-12.42)
move(
    "the doorway on Days's door01",
    (-11.2, -0.05, -16.5, -6.8, 4.1, -13.6),
    (DW_FROM, 0, -14),
    (DW_TO, 0, -14),
    DW,
    [13, 4],
    "stay z -14",
)
# the giant door (-c7103, KH1 x -1.5..4.95, 8.5 tall) as tall as Days's wall under the rail, on Days's door's middle
# (room x 0..4.96): its whole strip from the timber left of it (KH1 x -4) to the bent timber right of it (5.0) so
# (the stone panel and the wall's wedge beside it with it, their pictures tiled)
GD, GD_FROM, GD_TO = RAIL / 8.5, 1.5, mx(2.48)
# the upright timbers under the rail (KH1's 1 wide by its 8.45 wall) as narrow as the wall is cut low (their pictures
# re-laid, not squeezed): each its edge on the door or fireplace beside it kept, the plain paper beside it growing
POST = RAIL / 8.45


def door_x(x):
    return GD_TO + (x - GD_FROM) * GD


move(
    "the giant door at Days's wall's height",
    (-4.05, -0.05, -14.25, 5.05, 8.55, -13.6),
    (GD_FROM, 0, -14),
    (GD_TO, 0, -14),
    GD,
    [50],
)
# the north wall's knots below the rail (room x, KH1's -> Days's): the doorway's frame (KH1 x -11..-7) where its move
# takes it (its hole with it), the timber left of the giant door kept its width, the door's strip with it
# (the carrot tiles, x -14..-12 and 6..8, kept whole: the plain paper beside them, re-laid, takes the difference)
NORTH = (
    [(-19.83, -19.83), (-12 * FX + TX, -12 * FX + TX)]
    + [(x * FX + TX, (DW_TO + (x - DW_FROM) * DW) * FX + TX) for x in (-11.0, -7.0)]
    + [
        (-6.91, door_x(-4.0) * FX + TX - FX * POST),
        (-5.47, door_x(-4.0) * FX + TX),
        (7.45, door_x(5.0) * FX + TX),
    ]
)
_GROW = ((8.865 - door_x(5.0)) - 3.865) / 2  # the plain paper either side of the tile at 6..8 grows alike
NORTH += [
    (6 * FX + TX, (6 + _GROW - (5 - door_x(5.0))) * FX + TX),
    (8 * FX + TX, (8 + _GROW - (5 - door_x(5.0))) * FX + TX),
    (13, 13),
    (20.37, 20.37),
]


# the slanted and bent timbers below the rail held at one scale (their angle and width KH1's), each from its foot to
# the rail, its foot where the wall's warps take it; the upright ones are drawn out, their pictures tiled
move(
    "the bent timber right of the giant door, with it",
    (3.75, -0.05, -14.05, 6.05, 8.55, -13.75),
    (4.325, 0, -14),
    (door_x(4.325), 0, -14),
    GD,
    [22],
)
move(
    "the timber over the doorway",
    (-11.05, 3.95, -14.05, -9.95, 8.55, -13.75),
    (-10.4, 4.0, -14),
    (DW_TO + (-10.4 - DW_FROM) * DW, 4.0 * DW, -14),
    (RAIL - 4.0 * DW) / 4.5,
    [22],
)
DESK_TOP = 3.29 / FY
move(
    "the slanted timber over the desk",
    (-14.05, 2.45, 9.25, -13.75, 8.55, 10.7),
    (-14, 2.5, 10.11),
    (-14, DESK_TOP, 10.11),
    (RAIL - DESK_TOP) / 6.0,
    [16],
)
rigid(
    "the north window",
    (-2.15, 13.45, -14.06, 4.15, 18.85, -13.75),
    (1.0, 16.15, -14.0),
    UP,
    [22, 55, 28],
)

# -- east wall
# Days's renga00 x 15.61..20.36, z -9.25..4.99, 7.11 tall, its oven (renga01) z -9.25..-4.51, 4.43 tall; KH1's block
# x 13.89..20.37, z -11.75..5.88, 8.70 tall, its oven 5.80: x 0.733, z 0.808 from the back corner, the oven's top and
# the mantel each on Days's (y 0.764, 0.817)
FP_FROM, FP_TO = (14, 0, -8), (14, 0, mz(-9.25))
FP_X, FP_Z = (20.36 - 15.61) / (20.37 - 13.89), (4.99 + 9.25) / (5.88 + 11.75)
move(
    "the oven (-77100, its pots) on Days's renga01",
    (9.95, -0.05, -8.05, 14.05, 4.05, -3.95),
    FP_FROM,
    FP_TO,
    (FP_X, 4.43 / 5.80, FP_Z),
    [7, 9, 19, 22],
    "floors_stay stay x 14",
)
# the fireplace's slanted side over the oven (KH1's 3.6 at the oven's top to 6.0 at z -2.1): its foot on the oven's
# top, its head where the fireplace's move puts it (its own y scale between), or a wedge opens between them
OVEN_TOP = 3.6 * 4.43 / 5.80
move(
    "the fireplace's side on the oven's top",
    (9.99, 3.55, -4.05, 14.05, 6.05, -2.05),
    (14, 3.6, -8),
    (14, OVEN_TOP, mz(-9.25)),
    (FP_X, (6.0 * 7.11 / 8.70 - OVEN_TOP) / 2.4, FP_Z),
    [7],
    "stay x 14",
)
move(
    "the fireplace (-17102, -27101) on Days's renga00",
    (9.4, -0.05, -4.45, 14.05, 6.05, 4.05),
    FP_FROM,
    FP_TO,
    (FP_X, 7.11 / 8.70, FP_Z),
    [7, 9, 19, 22],
    "floors_stay stay x 14",
)
# the rings shelf (-97103, -97104, -17101), its left end as far from the chimney as KH1's
rigid(
    "the rings shelf",
    (12.55, 8.45, 1.95, 14.05, 13.6, 6.05),
    (14, 10.28, 4.0),
    1.0,
    [30, 31, 6, 29, 62],
    to_xz=(14, 1.783 + 0.428 + 1.54),
    col="stay x 14",
)
# the hood over the chimney (-97100: its front 27, sides 41, foot 23; x 5.99..14, z -6..6, y 21.4..26) whole, its
# stones KH1's (the chimney's warps bent it): on its column's top, as tall as the wall's hole for it (1.014 of KH1's;
# Days's breast, stone00, is 0.94 as deep), its back on the wall
HOOD_FOOT = f(21.4)
HOOD = (f(26.0) - HOOD_FOOT) / (26.0 - 21.4)
move(
    "the hood over the chimney",
    (5.9, 21.3, -6.1, 14.1, 26.1, 6.1),
    (14, 21.4, 0),
    (14, HOOD_FOOT, 0),
    HOOD,
    [27, 41, 23],
)
# the lamps hanging from the ceiling (-1684e0..e2) under Days's (36.84)
move(
    "the ceiling lamps under Days's ceiling",
    (-6.4, 24.25, -2.1, 1.95, 28.05, 1.95),
    (0, 28, 0),
    (0, my(36.84), 0),
    1.0,
    [71, 72, 73],
)


# the book painted on the desk's top (group 11, -b7106) with the desk
move(
    "the book painted on the desk",
    (-12.75, 2.45, 9.35, -11.0, 2.6, 10.85),
    (-14, 0, 14),
    (mx(-19.84), 0, mz(20.54)),
    ((19.84 - 12.36) / FX / 6, 3.29 / FY / 2.5, (20.54 - 12.92) / FZ / 6),
    [46],
)
# the little door's frame (-b7105, its passage's floor; outline KH1 x -1.5..1.4, 3.35 at its peak, front 0.6 before
# the wall) as Days's door00 (x -0.30..1.90, 2.6 tall, front at room z -19.90): 0.53 of KH1's across, its opening
# (KH1 x -1..1, the door's own width) on Days's door02 (x 0.05..1.54); as deep as door00 (0.67 before the wall), so
# the door on it at door02's depth (room z -20.18: the event's Doorknob, mi/ch/48.z e_doo_hb, stands on it) stands
# back in it as Days's (user, 2026-12-16: smaller and further in in Days). The giant door's hole round it is shut.
LD = 0.53
LD_X = mx((0.05 + 1.54) / 2)
LD_Z = mz(-20.18)
LD_DEPTH = (mz(-19.90) + 14) / 0.6
move(
    "the little door's frame on Days's door00",
    (-1.55, -0.05, -16.05, 1.45, 3.4, -13.35),
    (0, 0, -14),
    (LD_X, 0, -14),
    (LD, LD, LD_DEPTH),
    [45, 4],
)
# the plaque over the south door (-e7102; Days has none) on the door made Days's, as far over it as KH1's
move(
    "the plaque over the south door",
    (-1.95, 8.05, 13.25, -0.4, 10.95, 13.75),
    (-1.19, 8.09, 13.7),
    (mx(-0.35), my(7.41), 13.7),
    0.664,
    [65],
)


def room_knots(pairs):
    return " ".join(f"{n(mx(a))} {n(mx(b))}" for a, b in pairs)


def knots(pairs):
    return " ".join(f"{n(a)} {n(b)}" for a, b in pairs)


TIMBER = "22 16"  # KH1's timbers: -87100 (north, east), -67100 (south, west)


def top_warps(head, axis, timbers):
    """A narrowed timber's top (KH1's 8.5, over the walls' warps' 8.44) with it: its own faces whole (their corners
    across the top too, some a hair off its edges: left behind, each drew a sliver to KH1's place, F12 2026-12-16),
    the paper's and the stones' at its edges alone (the rail's foot between them is not to move)."""
    out = []
    for a, b in timbers:
        out.append(f"{head} y 8.44 8.52 {axis} {n(a - 0.02)} {n(b + 0.02)} tex {TIMBER}")
        out += [f"{head} y 8.44 8.52 {axis} {n(e - 0.015)} {n(e + 0.015)} tex not {TIMBER}" for e in (a, b)]
    return out


def door_warps(kind):
    """The walls' holes under the rail onto the objects held in them (before the cut, their heights KH1's, `scaled`
    so that the cut takes them to the objects' scale): the north wall's doorway (gate03) and giant door's strip, the
    south door; the carrot tiles beside them whole (the plain paper, re-laid, takes the widths); the drawing cut at the
    knots. Not the rail (8.45), so its foot stays straight."""
    cut_ = " cut" if kind == "drawing" else ""
    whole = [
        "# (the door's heights warped by whole triangles: the wall tiles beside its frame keep their rows, no faded strip)"
    ]
    whole = whole if kind == "drawing" else []
    # (the carrot tiles at -6..-4 and 4..6 kept whole beside the door: the plain paper at -7..-6 and 6..7 grows)
    # (its timbers at -8..-7 and 7..8 narrowed, their door sides kept; the carrot tile at 12..14 whole)
    south = [
        (-19.83, -19.83),
        (-8.0 * FX + TX, -9.75 - FX * POST),
        (-9.78, -9.75),
        (-6.0 * FX + TX, south_x(-6.0 + 2.0) * FX + TX - 2 * FX),
        (-4.0 * FX + TX, south_x(-4.0) * FX + TX),
        (4.0 * FX + TX, south_x(4.0) * FX + TX),
        (6.0 * FX + TX, (south_x(4.0) + 2.0) * FX + TX),
        (7.0 * FX + TX, 7.0 * FX + TX),
        (8.0 * FX + TX, (7.0 + POST) * FX + TX),
        (12.0 * FX + TX, 12.0 * FX + TX),
        (20.37, 20.37),
    ]
    low = "y -0.1 8.44"
    dw_x = f" x {n(DW_TO + (-11.2 - DW_FROM) * DW)} {n(DW_TO + (-6.85 - DW_FROM) * DW)}"
    # the timbers' tops (KH1's 8.5, over the warps' 8.44: the rail's foot is not to move) with them
    tops = top_warps(f"stretch_warp x z -16.5 -13.3 0.3 {room_knots(NORTH)}", "x", [(-5.0, -4.0)])
    tops += top_warps(f"stretch_warp x z 13.2 14.6 0.3 {room_knots(south)}", "x", [(-8.0, -7.0), (7.0, 8.0)])
    return tops + [
        f"stretch_warp x z -16.5 -13.3 0.3 {room_knots(NORTH)} {low}{cut_}",
        # the doorway's hole at its frame's scale, the wall over its frame back on the wall's by 4.6
        f"stretch_warp y z -14.2 -13.75 0 {knots(scaled(DW, 4.0) + [(4.6, 4.6)])} {low}{dw_x}{cut_}",
        # the giant door's strip as the door (its wall to KH1's rail, 8.45, on Days's)
        f"stretch_warp y z -14.3 -13.75 0 {knots(scaled(RAIL / 8.45, 8.45))} y -0.1 8.46"
        # (its edge a hair inside the strip: on the timber's own edge, rounding put some of its corners in, folding it)
        f" x {n(door_x(-4.0) + 0.003)} {n(door_x(5.0))}{cut_}",
        f"stretch_warp x z 13.2 14.6 0.3 {room_knots(south)} {low}{cut_}",
        # (faded out over a band past its edges, not cut at them: KH1's hole for the door touches them at the frame's
        # widest (x -+4, 3.0 up), which held at the wall's height left the hole wider than the frame there, open)
        *whole,
        f"stretch_warp y x {n(south_x(-4.0))} {n(south_x(4.0))} {n(SOUTH_FADE)} {knots(scaled(SD, 7.8))} y -0.1 7.81"
        f" z 13.2 14.6{' whole' if whole else ''}{cut_}",
    ]


def hearth_warps():
    """The hearth (-b7104, its edging -87103; x 7.8.., z -8.2..6.2) on Days's (floor02: x 12.02.., z -9.68..9.13), the
    floor round it following (the floor is cut about it); not the east wall (x 14), whose foot would lean, nor the
    timbers' feet (x 13.8) by it, which the east wall's warps take."""
    lo, hi = "y -0.1 0.25", " tex not 22"
    return [
        # (between the stove's sides, z -3.07 and 3.4, the slate where KH1 has it under the fireplace, which keeps KH1's
        # z: its dark rows in the firebox; widened past them alone. Before, its lit row showed past the jamb)
        f"stretch_warp z x 7.6 13.81 0 -14 -14 -8.2 {n(mz(-9.68))} -3.1 -3.1 3.45 3.45 6.2 {n(mz(9.13))} 14 14 {lo}{hi}",
        f"stretch_warp x z {n(mz(-9.68) - 0.1)} {n(mz(9.13) + 0.1)} 1.5 -14 -14 6 6 7.8 {n(mx(12.02))} 14 14 {lo}{hi}",
        # the slate's back edge (KH1's x 13.8, z -8..4: 0.2 short of the wall, KH1's wider stove over the gap), the
        # edging's ends and the floor's corners by them (on KH1's timbers' fronts, which moved) on the wall, under the
        # timbers' fronts where they stand (Days's narrower stove showed the strip: 2026-12-16)
        f"stretch_warp x z {n(mz(-9.68) - 0.1)} {n(mz(9.13) + 0.1)} 0 -14 -14 13.6 13.6 13.812 14 14 14 y -0.1 0.25"
        " tex 4 25 44",
    ]


def east_knots():
    """The east wall's z under the rail (chimney_warps): its stone panel as the fireplace, the timbers narrowed."""
    fp = lambda z: FP_TO[2] + (z - FP_FROM[2]) * FP_Z  # noqa: E731
    return [
        (-14, -14),
        (-10, -10),
        (-9, fp(-8) - POST),
        (-8, fp(-8)),
        (5.96, fp(5.96)),
        (6.96, fp(5.96) + POST),
        (11, 11),
        (12, 11 + POST),
        (14, 14),
    ]


def unwarp(v, pairs):
    """The value a warp's knots (from, to) take to `v`: a fence's, which the warps move as the map's faces."""
    for (a, ta), (b, tb) in zip(pairs, pairs[1:]):
        if ta <= v <= tb:
            return a + (v - ta) * (b - a) / (tb - ta) if tb > ta else a
    return v


def chimney_warps():
    """The chimney (-47100, x 9.983, z -2.1..2.0) on the fireplace's top: where the move takes its corners."""
    z0 = FP_TO[2] + (-2.1 - FP_FROM[2]) * FP_Z
    z1 = FP_TO[2] + (2.0 - FP_FROM[2]) * FP_Z
    x0 = 14 - (14 - 9.983) * FP_X
    lambda z: FP_TO[2] + (z - FP_FROM[2]) * FP_Z  # noqa: E731
    # under the rail the east wall follows the fireplace: its stone panel (-27100, z -8..5.96) as the fireplace, the
    # timbers (z -9..-8, 5.96..6.96, 11..12) narrowed (POST) beside it, the carrot tiles (z -14..-10) whole, the plain
    # paper (z -10..-9) and the stones past the timber (6.96..11), re-laid, taking the difference
    east = east_knots()
    return [
        f"stretch_warp z x 9.9 14.05 0 -14 -14 -5 -5 -2.1 {n(z0)} 2.0 {n(z1)} 5 5 14 14 y 8.44 30",
        f"stretch_warp z x 9.9 13.85 0 {knots(east)} y 0.5 8.44",
        # (not the floor, the hearth's slate and edging: the floor's corners at the wall where the hearth meets it are
        # the hearth's, which its warps take)
        f"stretch_warp z x 13.85 14.05 0 {knots(east)} y -0.1 8.44 tex not 4 25 44",
        # (the timbers' fronts, x 13.8, to their feet: the floor before them is not in it, nor the hearth's edging and
        # slate, whose corners there are on the timbers' own: the hearth's warps take them)
        f"stretch_warp z x 13.75 13.85 0 {knots(east)} y -0.1 0.5 tex 22",
        *top_warps(f"stretch_warp z x 13.75 14.05 0 {knots(east)}", "z", [(-9.0, -8.0), (5.96, 6.96), (11.0, 12.0)]),
        f"stretch_warp x z {n(z0 - 0.1)} {n(z1 + 0.1)} 0 -14 -14 9.983 {n(x0)} 14 14 y 0.5 30",
        # its hood under the rail (y 6..8.5) as its column, to the rail (scaled so that the cut takes it there)
        f"stretch_warp y z {n(z0 - 0.1)} {n(z1 + 0.1)} 0 5.9 {n(uncut(5.9 * RAIL / 8.45))} 8.45 {n(uncut(RAIL))}"
        f" y 5.9 8.46 x 9.4 14.1",
    ]


def wall_stays(box):
    """The collision options of a move with none of its own: a wall's plane its box lies on stays, a floor under it."""
    x0, y0, z0, x1, y1, z1 = box
    out = ["floors_stay"] if y0 < 0 else []
    out += ["stay x -14"] if x0 < -13.9 else ["stay x 14"] if x1 > 13.9 else []
    out += ["stay z -14"] if z0 < -13.9 else ["stay z 14"] if z1 > 13.9 else []
    return " ".join(out)


# the little door's frame's edges on Days's, once it is put and scaled (room 1; room 10's keeps the plain move)
FRAME = (
    "knots x -0.4294 -0.3988 -0.1644 -0.1431 0.8956 0.8769 1.1076 1.1367"
    " knots y 0.0000 0.0000 1.2720 1.2958 1.3780 1.4709 1.5105 1.4911 1.7755 1.7942"
)


def adjusted(kind, room, comment, line):
    """What a move's settings got once the room was seen in game: rooms 1 and 5 all of it, room 10 the shelf's."""
    after = []
    if room != 10 and kind == "drawing" and line.endswith(" tex 17"):
        line += " 39"  # (the picture's wire)
    if room == 5 and kind == "collision" and "little door's frame" in comment:
        comment += ", knotted as drawn (its outline and depth Days's)"
    if room == 1 and "little door's frame" in comment:
        line = line.replace(" tex", f" {FRAME} tex").replace(" floors_stay", f" {FRAME} floors_stay")
        comment = (
            "the little door's frame on Days's door00, each edge then on Days's (room -0.3027 0.0645 1.5293 1.9023 across,"
            " 1.8789\n# 2.1328 2.1621 2.6016 up; its depth already Days's; Days's room 1 model)"
            if kind == "drawing"
            else "the little door's frame on Days's door00, knotted as drawn (its outline and depth Days's)"
        )
    if kind == "drawing" and "rings shelf" in comment:
        after = [
            "# the ledge's front behind the shelf (KH1's dips where its shelf hides it; the shelf moved down, a black"
            " sliver showed beside it) laid flat as the front beside it",
            "hide_faces 13.775 8.45 1.75 13.875 9.05 6.05 tex 64",
            "shut 13.795 8.5 1.7805 13.805 9.0 6.0",
        ]
    return [f"# {comment}", line, *after]


# room 1's switchable walls, and what room 10 has instead
SWITCHED = [
    "keep col_btl -1.4 -2.4 0.5 -1.2",
    "# Days's switchable walls (`col_wall<nn>`, which the game turns on and off): the armchair a mission puts",
    "# against the west wall (aw_chair, mo#129, drawn as KH1's armchair by its own settings) and the grate in",
    "# the fireplace's mouth (nohit), Days's own kept; KH1's grate (nohit, always on, before the fireplace's",
    "# move, the map's units) left out, so that the fireplace opens when Days opens it",
    "keep col_wall00 -19.95 -2.7 -16.8 2.8",
    "keep col_wall01 15.5 -1.1 15.6 1.45",
]
NO_GRATE = [
    "# KH1's grate in the fireplace's mouth (nohit, always on, before the fireplace's move, the map's units) left out:",
    "# Days's room 10 has none there (room 1's is its switchable col_wall01), nor room 1's armchair (col_wall00)",
]
LAMPS = [
    "# the ceiling lamps' flames: the second .dpx's at their places (the .bin's entry 8, keys 4 5), which KH1's",
    "# script lights; entry 6's there is their glass. Not the sconces' (docs/KH2_MAPS.md, \"KH1 effects\")",
    "kh1_script_effect 4 5",
]
# room 1's place for a shadow glob
PLACES = [
    "# Mission 253's shadow glob of group 21 (Ov294_TickEnemyAi: the drawn face 1.125 straight up, else the nearest"
    " within 1.125, the first four met): 0.5 nearer the east wall, 0.9 further out than Days's",
    "place 18.7 6.5 -7 13.1825 4.4828 -4.7651",
]


def first_door():
    """The little door as it was first put (room 10's; room 5's, which aw_fit_mini.py takes further)."""
    return [
        "# the little door on its frame",
        f"kh1_place _door_aw02event {n(LD_X - LD)} 0 {n(LD_Z)} 0 scale {LD}",
        *keyhole_shut(LD_X, LD_Z, LD),
        "# the giant door's hole for it (KH1 x -1..1, 2.43 up at its shoulders, 2.88 at its peak) shut with the",
        "# door's planks a hair behind its front, past its edges (seen aslant through the gap; the frame, Days's size,",
        "# covers less of it than KH1's did)",
        "shut -1.15 0 -14.01 1.15 3.0 -13.99 offset -0.03",
    ]


LITTLE_DOOR = [
    "# the little door on its frame, as Days's door02 (room x 0.0547 to 1.5391, 2.1797 tall, its front at z -20.1836)",
    "kh1_place _door_aw02event -0.1499 0 -13.7397 0 scale 0.5169 0.5275 0.53",
    "# (the black keyhole plate behind the Doorknob hidden, the hole through the leaf shut with its planks)",
    "hide_faces 0.4948 0.3392 -13.7497 0.7766 0.7507 -13.7297",
    "shut 0.4997 0.3441 -13.7497 0.7718 0.7458 -13.7297",
    "# the giant door's hole for it (KH1 x -1..1, 2.427 up at its shoulders, 2.877 at its peak: its corners, the map's",
    "# places before the door's move_part) shut in the door's front plane with its planks, each edge's triangle laid as",
    "# the door's face there (seamless; the old cover 0.03 behind showed as a dark gap above the frame, Days's size)",
    "shut -1.15 0 -14.01 1.15 3.0 -13.99 poly -1 0 1 0 1.0239 2.427 0 2.877 -1.0239 2.427",
]


def lines(kind, room=1):
    out = [MARK]
    if kind == "collision":  # (before the giant door's part, whose box holds it)
        out += [
            "# the wall closing the giant door's hole for the little door (KH1 x -1..1, 2.44 tall, at the wall) on the",
            "# little door, drawn at Days's door02's depth: its opening's width, up to its arch",
            "move_part -1.1 -0.05 -14.02 1.1 2.5 -13.98 0 0 -14 "
            + " ".join(n(v) for v in (LD_X, 0, LD_Z))
            + f" 0 scale {LD} {n(1.616 / 2.44)} 1",
        ]
    for comment, box, frm, to, s, tex, col in MOVES:
        if kind == "collision" and col is None:  # (as the drawing: its wall's plane and its floor left where they are)
            col = wall_stays(box)
        if isinstance(col, tuple):  # (the collision at its own size: a stack Days has lower; and its own box)
            col, cs, *cb = col
            s = cs if kind == "collision" else s
            box = cb[0] if cb and kind == "collision" else box
        line = "move_part " + " ".join(n(v) for v in (*box, *frm, *to, 0)) + " scale " + " ".join(n(v) for v in s)
        if kind == "drawing":
            line += " tex " + " ".join(str(t) for t in tex)
        elif col:
            line += " " + col
        out += adjusted(kind, room, comment, line)
    out.append("# the walls' bands on Days's (rail, beams, ceiling)")
    out += [
        f"stretch y {at:.4f} {by:.4f} over {over:.4f}" + (" squeeze" if sq else "") for at, by, over, sq in STRETCHES
    ]
    if kind == "drawing":
        # each wall's wallpapers laid as one picture (KH1 maps them tile by tile, the top row denser: shortened, their
        # patterns broke at the tiles' edges); `like` a place in the most common mapping
        for wall, tex, at in WALLPAPER:
            a, v = (
                (2, -14.0) if wall == "z-" else (2, 14.0) if wall == "z+" else (0, -14.0) if wall == "x-" else (0, 14.0)
            )
            box = [-14.3, -0.1, -14.3, 14.3, 10.3, 14.3]
            box[a], box[a + 3] = v - 0.05, v + 0.05
            out.append(
                "stretch_still "
                + " ".join(n(b) for b in box)
                + " like "
                + " ".join(n(c) for c in at)
                + (" tile 4 4.2" if tex in (8, 11) else " tile 2 2.1")
                + f" tex {tex}"
            )
        # the hearth's slate (KH1 x 7.8..14, z -8.2..6.2) laid as one picture: its back edge carried to the wall has
        # no KH1 slate under it to take its picture from (each corner's own: drawn out, skewed; 2026-12-16)
        out.append("stretch_still 7.5 -0.1 -8.3 14.05 0.1 6.3 like 11 0 0 tex 44")
        # the floor's checks likewise (the floor about the hearth follows it onto Days's: its corners' own pictures
        # drew a few of its squares out, up to 7%)
        out.append("stretch_still -14.3 -0.1 -14.3 14.3 0.1 14.3 like 0 0 -10 tex 4")
        # below the rail (squeezed 0.66) the pictures kept; above it (drawn out 1.4%) they go with the wall, unseamed
        out.append("stretch_still -14.3 -0.1 -14.3 14.3 10.3 14.3 tex " + " ".join(str(t) for t in STILL))
        # the oven's top corner under the fireplace's slanted side (KH1 10, 3.6, -4) is the oven's, the slope's foot
        # and the fireplace's face beside it with it: two of their triangles the fireplace's move took held it at the
        # fireplace's height (Days's renga00, over renga01's), a wedge open up the slope's edge
        ox, oz = 14 - (14 - 10) * FP_X, FP_TO[2] + (-4 - FP_FROM[2]) * FP_Z
        fy = 3.6 * 7.11 / 8.70
        out.append(
            f"stretch_rise z x {n(ox - 0.005)} {n(ox + 0.005)} 0 {n(oz - 0.01)} {n(OVEN_TOP - fy)}"
            f" {n(oz + 0.01)} {n(OVEN_TOP - fy)} y {n(fy - 0.005)} {n(fy + 0.005)} z {n(oz - 0.01)} {n(oz + 0.01)}"
        )
        out.append("# the chimney (narrowed by its warps) its stones' size all the way up")
        out.append("stretch_still 9.5 10.3 -2.6 14.3 21.45 2.6 tex 12")  # (its column, not the hood over it)
        out.append("# the hood's foot closed over its column (narrowed below it): its plate's strip before the column")
        out.append(
            "# (sloping 21.4 to 21.6) turned about into KH1's opening for it, its low edge on the opening's front"
        )
        out.append(
            "# rim, just under, where the hood's move puts it (a copy is drawn where it is put), drawn out to the"
        )
        out.append("# wall's band (x 13.8: short of it, the column's top showed through by the wall)")
        plate_x = (13.81 - (14 - 4.02 * HOOD)) / (9.98 - 6.45)
        out.append(
            f"copy kh1map/aw00_02.bin 6.45 21.3 -2.15 9.99 21.65 2.15 9.98 21.4 0 {n(14 - 4.02 * HOOD)}"
            f" {n(HOOD_FOOT - 0.02)} 0 180 scale {n(plate_x)} {n(HOOD)} {n(HOOD)} cut tex 23"
        )
        out.append(
            "# the piece of a carrot tile over the south door's shoulder (KH1 x 2..4, its top row) the door's hole"
        )
        out.append("# would squeeze: plain paper, as the wall about it")
        out.append("repaint 1.9 6.25 13.9 4.05 8.55 14.1 51 49")
    out.append("# the chimney on the fireplace's top, its hood under the rail as its column (x 0.73, z 0.81, y 0.66)")
    out += chimney_warps() + hearth_warps()
    if kind == "drawing":
        # KH1's floor has no square under its desk (x -14..-10, z 10..14): its edges on the desk's at Days's size
        dx, dz = -14 + 4 * DESK[0], 14 - 4 * DESK[2]
        out.append("# the floor's hole under the desk (KH1 x -14..-10, z 10..14) as small as the desk drawn on Days's")
        out.append(f"stretch_warp x z 9.99 14.05 0 -14 -14 -10 {n(dx)} -8 -8 y -0.1 0.02")
        out.append(f"stretch_warp z x -14.05 -9.99 0 8 8 10 {n(dz)} 14 14 y -0.1 0.02")
    out.append("# the doors on Days's widths and heights")
    out += door_warps(kind)
    out.append("# KH1's walls cut to Days's rail in the paper's blank bands (BANDS), all above moved down")
    out.append(
        f"stretch_warp y x -30 30 0 {knots([(0, 0)] + [(k, cut(k)) for band in BANDS for k in band])}"
        + (" cut" if kind == "drawing" else "")
    )
    if kind == "collision":  # the clock's (script group 208) on Days's, as kh1_place puts the clock (the drawing's)
        out += [
            "# the clock's collision (script group 208) where the drawing's kh1_place puts KH1's clock: up to its top",
            "# (7.75), not the sconce over it (from 8.5); the wall behind it (the doorway it hid, shut by group 207) stays",
            "move_part -14.02 -0.05 -5.3 -12.25 8.3 -1.7 -14 0 -3.5 -14 0 -5.504 0 scale 0.835 0.835 0.835 floors_stay stay x -14",
        ]
    if kind == "collision":  # the west wall where KH1's has none: its doorway behind the clock (shut in the drawing by
        # its copied tiles) and the wall behind its bed (group 7, not shown); a walk found both open
        out += [
            "# the west wall's plane closed where KH1's collision has none: its doorway (room z -6.3 to -4.0, shut",
            *(
                [
                    "# in the drawing) and behind its bed (not shown): room z -6.6 to 3.7",
                    f"fence -0.1 {n(my(27.31))} -14 {n(mz(-6.6))} -14 {n(mz(3.7))}",
                ]
                if room == 10
                else [
                    "# in the drawing) and behind its bed (not shown): room z -6.6 to 3.7, on KH1's own wall faces beside it (map x",
                    "# -13.8, 0.2 before the drawn wall: KH1's hull; on the drawn wall the player walked 0.29 further in there)",
                    f"fence -0.1 {n(my(27.31))} -13.8 {n(mz(-6.6))} -13.8 {n(mz(3.7))}",
                ]
            ),
            "# the ledge between armchair 2 and the desk (KH1's 1.9, Days's 1.84 to z 13.74) runs on under the desk's",
            "# top to z 14.03, over the desk's hollow (no floor past z 14.7): closed along its back, as Days's wall",
            f"fence -0.1 {n(my(3.2))} {n(mx(-19.9))} {n(mz(14.03))} {n(mx(-16.37))} {n(mz(14.03))}",
            "# armchair 2's south arm (Days's chair00 to z 12.97, its arm 1.78 tall): KH1's crates stood against its",
            "# front and the desk's front wall along its side, so KH1 has no faces there; Days's box stands away under",
            "# the desk: its front and side closed to the arm's top (F12, 2026-12-16)",
            f"fence -0.1 {n(my(1.78))} {n(mx(-16.89))} {n(mz(12.03))} {n(mx(-16.89))} {n(mz(12.97))}"
            f" {n(mx(-19.84))} {n(mz(12.97))}",
            "# the fireplace's moved side leans out over the oven's north-west corner, its slope under it: a notch a",
            "# body stepping off the oven hangs in; closed upright along the slope's foot (x 16.16, as Days's post)",
            "# (a fence is warped and cut as the map's faces: given where those take it to the room's)",
            f"fence {n(uncut(my(3.9)))} {n(uncut(my(5.7)))} {n(mx(16.16))} {n(unwarp(mz(-4.62), east_knots()))}"
            f" {n(mx(16.16))} {n(unwarp(mz(-3.95), east_knots()))}",
        ]
    if kind == "collision":  # the table and chair's own collision where the drawing places them (no Days faces kept)
        out += [
            "# the table and chair (KH1's pieces, items 3 and 0): their own collision, as the drawing places them",
            "objects aw02 0 item0 item3",
            "kh1_place item3 -0.9645 0 0.0272 0 scale 0.694",
            "kh1_place item0 0.458 0 2.942 0 scale 0.694",
            "# Days's names: the chair's back (its sloped front, top and back, room y 1.87 to 4.36) slides you off",
            f"name slide {n(mx(0.0))} {n(mz(4.8))} {n(mx(1.85))} {n(mz(5.75))} y {n(my(1.86))} {n(my(4.4))}",
            "# the bottles' own ground (col_btl at 4.01: Days's, on KH1's bottles drawn at Days's size on the table;",
            "# its script's link to room 5): KH1's bottles have none in the room's collision",
            *(["keep nocatch -1.4 -2.4 0.5 -1.2", *NO_GRATE] if room == 10 else SWITCHED),
            f"drop {n(mx(13.8))} {n(mz(-1.6))} {n(mx(13.95))} {n(mz(1.45))} -0.1 {n(my(2.7))}",
            "# and KH1's camera hull about its grate (a box in the fireplace's mouth, x 9.48 to 9.99, to 1.81): the",
            "# camera met it in the open fireplace, a snap (F12, 2026-12-16); the hull's fireplace front about it stays",
            "drop 9.45 -1.1 10.0 1.0 -0.6 1.85 camera",
        ]
    # Days's box by the desk (top 1.42) is KH1's lower crate at its size (0.81: rim 1.41); KH1's upper crate on it (and
    # its books) stood to 2.8, a top Days hasn't: not drawn (the collision squashed: the crates' move)
    if kind == "drawing":  # (KH1's units: hide_faces is before the moves; the upper crate from its rim, 1.2, up)
        out += [
            "# KH1's upper crate and its books (on Days's box KH1's lower crate alone: Days's box's height)",
            "hide_faces -11.7 1.21 7.35 -9.75 2.5 9.35 tex 24 59",
        ]
        out += [f"hide_faces -11.7 1.19 7.35 -9.75 2.5 9.35 {d} tex 24" for d in ("1 0 0", "-1 0 0", "0 0 1", "0 0 -1")]
        out += ["hide_faces -11.7 1.19 7.35 -9.75 1.21 9.35 0 -1 0 tex 24"]
    if kind == "drawing":  # (user, 2026-12-16: not drawn)
        out += [
            "# the two sconces on the west wall (-c7106, -a7103)",
            "hide_faces -14.05 8.5 -4.65 -11.7 10.85 -3.4 tex 53 36",
            "hide_faces -14.05 8.5 5.35 -11.7 10.85 6.65 tex 53 36",
            "# and their flames (the .bin's effect places, keys 2 and 3)",
            "kh1_effect_off 2 3",
            *(LAMPS if room != 10 else []),
            "# the rabbit's head over the south door (-e7102; Days's lamp there)",
            "hide_faces -1.95 8.0 13.25 -0.4 10.95 13.75 tex 65",
        ]
    if kind == "drawing":  # the little door itself (its middle 1 to the side of its place) with its frame
        out += LITTLE_DOOR if room == 1 else first_door()
    if kind == "collision" and room == 1:
        out += PLACES
    return out


# the leaf's keyhole plate (KH1's black panel, a keyhole cut through it and a box through the leaf behind): in the
# door's own units its middle x 0 and foot y 0, measured from the placed leaf (`-5ab40`, front at its place's z)
PLATE = (0.25677, 0.65237, 0.78320, 1.41403)


def keyhole_shut(x, z, s):
    """The plate hidden and its rectangle shut with the leaf's planks laid on from round it (the picture has them)."""
    x0, y0, x1, y1 = x + PLATE[0] * s, PLATE[1] * s, x + PLATE[2] * s, PLATE[3] * s
    return [
        "# (the black keyhole plate behind the Doorknob hidden, the hole through the leaf shut with its planks)",
        f"hide_faces {n(x0 - 0.005)} {n(y0 - 0.005)} {n(z - 0.01)} {n(x1 + 0.005)} {n(y1 + 0.005)} {n(z + 0.01)}",
        f"shut {n(x0)} {n(y0)} {n(z - 0.01)} {n(x1)} {n(y1)} {n(z + 0.01)}",
    ]


def refit(name, made):
    """A room's settings with the lines after its mark made again."""
    name = f"graphics/mi/wd/{name}.kh2map.txt"
    head = Path(KEPT, name).read_text(encoding="utf-8").split("# -- ")[0]
    out = Path(MADE, name)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(head + "\n".join(made) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    refit("wd_aw#5/mdl/aw_02", lines("drawing"))
    refit("wd_aw#4/collision", lines("collision"))
    refit("wd_aw#31/mdl/aw_0204_1", lines("drawing", 10))
    refit("wd_aw#30/collision", lines("collision", 10))
