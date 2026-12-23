"""aw_fit_mini.py: room 1's fit (aw_fit.py) carried onto KH1's miniature for Days's room 5.

KH1's aw00_02 holds the room twice: at its size (x and z -14..14) and as a miniature a fifth of it 20 east (x 17.2..22.8,
z -2.8..2.8): 92% of the miniature's triangles are the room's at 0.2 x + (20, 0, 0) within 0.05 of the room's units (the
rest its own door to the big room). Days's room 5 is likewise room 1 at 0.294 (walls, armchairs, oven), so every line
of room 1's fit is put on the miniature by that map: places and boxes moved, lengths 0.2 of theirs, scales as they are.
Room 5's own Days heights that are not room 1's scaled: its desk (1.03, 3.50 at room 1's size against 3.28) and its box
(0.53: 1.79 against 1.42), for which the desk's and the crates' moves are scaled up. Lines naming room 1's own things
(`kh1_place` of its table and chair, `objects`, `name`, `keep`) are left to room 5's own settings; the little door is
aw03's.
"""

import aw_fit

S, DX = 0.2, 20.0
# room 5's heights over room 1's at the same place of the map (room 5's y frame 2.136 on the miniature, room 1's 1.45)
Y5 = 2.136 * S / 1.45
DESK = 1.0298 / Y5 / 3.275  # Days's room 5 desk (1.0298) against room 1's (3.275)
BOX = 0.5269 / Y5  # Days's room 5 box at room 1's size (1.79)
# the little door at Days's room 5 door02's depth (z -6.44 to -6.42; room 1's at 0.294 would stand 0.06 before it)
LD_Z5 = (-6.43 + 0.43) / 2.161


# aw03's leaf's keyhole plate (`-67ac0`, its own small model): from its place, in its scale's units, front at its z
PLATE5 = (0.25139, 0.13051, 0.35661, 0.28287)


def keyhole_shut(x, s):
    """aw03's plate hidden and shut with its leaf's planks laid on from round it, as room 1's (aw_fit.keyhole_shut)."""
    x0, y0, x1, y1 = x + PLATE5[0] * s, PLATE5[1] * s, x + PLATE5[2] * s, PLATE5[3] * s
    z = LD_Z5
    return [
        "# (aw03's black keyhole plate behind the Doorknob hidden, the hole through the leaf shut with its planks)",
        f"hide_faces {n(x0 - 0.002)} {n(y0 - 0.002)} {n(z - 0.004)} {n(x1 + 0.002)} {n(y1 + 0.002)} {n(z + 0.004)}",
        f"shut {n(x0)} {n(y0)} {n(z - 0.004)} {n(x1)} {n(y1)} {n(z + 0.004)}",
    ]


def p(axis, v):
    v = float(v)
    return S * v + (DX if axis == "x" else 0.0)


def n(v):
    return aw_fit.n(v)


def box(w, i):
    """Six numbers from w[i]: a box's corners."""
    return [n(p(a, w[i + k])) for k, a in enumerate("xyzxyz")]


def point(w, i):
    return [n(p(a, w[i + k])) for k, a in enumerate("xyz")]


def options(w, i):
    """`stay x v`, `floors_stay` ..., `tex` numbers: a stay's place moved."""
    out = []
    while i < len(w):
        if w[i] == "floors_stay":  # (room 1's 0.25 of the box's bottom, the miniature's fifth of it)
            out += ["floors_stay", n(0.25 * S)]
            i += 1
        elif w[i] == "stay" and i + 2 < len(w):
            out += ["stay", w[i + 1], n(p(w[i + 1], w[i + 2]))]
            i += 3
        else:
            out.append(w[i])
            i += 1
    return out


def mini(line, last_comment):
    w = line.split()
    if not w or w[0].startswith("#"):
        return line
    k = w[0]
    if "black keyhole" in last_comment:
        return None  # room 1's door's; aw03's own after its door
    if k == "move_part":
        out = ["move_part", *box(w, 1), *point(w, 7), *point(w, 10), w[13]]
        if "little door, drawn at Days's door02's depth" in last_comment:
            out[12] = n(LD_Z5)  # (the wall closing its hole on the door: at the door's depth)
        i = 14
        if i < len(w) and w[i] == "scale":
            sx, sy, sz = (float(v) for v in w[i + 1 : i + 4])
            if "the desk on Days's desk" in last_comment:
                sy *= DESK
            if "the two crates" in last_comment:
                # (KH1's lower crate, rim 1.2, drawn; the collision the stack, 2.4, squashed: both to Days's box)
                sy = BOX / ((1.2 if "tex" in w else 2.4) * 1.45)
            out += ["scale", n(sx), n(sy), n(sz)]
            i += 4
        return " ".join(out + options(w, i))
    if k in (
        "kh1_effect_off",
        "kh1_script_effect",
    ):  # (the small room's places, area 2: keys 12, 13 its sconces' as 2, 3)
        return " ".join([k] + [str({2: 12, 3: 13, 4: 14, 5: 15}[int(v)]) for v in w[1:]])
    if k == "copy":
        out = ["copy", w[1], *box(w, 2), *point(w, 8), *point(w, 11), w[14]]
        return " ".join(out + w[15:])
    if k in ("hide_faces", "stretch_still", "repaint", "shut"):
        out = [k, *box(w, 1)]
        rest = w[7:]
        if k == "stretch_still" and rest and rest[0] == "like":
            out += ["like", *point(rest, 1)]
            rest = rest[4:]
            if rest and rest[0] == "tile":
                out += ["tile", n(float(rest[1]) * S), n(float(rest[2]) * S)]
                rest = rest[3:]
        return " ".join(out + rest)
    if k == "stretch":  # `stretch [axis] <at> <by> [over <length> [squeeze]]`
        axis = w[1] if w[1] in ("x", "y", "z") else "y"
        i = 2 if w[1] in ("x", "y", "z") else 1
        out = ["stretch", axis, n(p(axis, w[i])), n(float(w[i + 1]) * S)]
        rest = w[i + 2 :]
        if rest and rest[0] == "over":
            out += ["over", n(float(rest[1]) * S)]
            rest = rest[2:]
        return " ".join(out + rest)
    if k in (
        "stretch_warp",
        "stretch_rise",
    ):  # axis across lo hi falloff, knots on axis (a rise's: a height), [y lo hi] [x|z lo hi] [cut]
        axis, across = w[1], w[2]
        out = [
            k,
            axis,
            across,
            n(p(across, w[3])),
            n(p(across, w[4])),
            n(float(w[5]) * S),
        ]
        i = 6
        while i + 1 < len(w) and w[i] not in ("x", "y", "z", "whole", "cut"):
            out += [n(p(axis, w[i])), n(float(w[i + 1]) * S) if k == "stretch_rise" else n(p(axis, w[i + 1]))]
            i += 2
        while i < len(w):
            if w[i] in ("x", "y", "z"):
                out += [w[i], n(p(w[i], w[i + 1])), n(p(w[i], w[i + 2]))]
                i += 3
            else:
                out.append(w[i])
                i += 1
        return " ".join(out)
    if k == "fence":  # y0 y1 then x z pairs
        out = ["fence", n(p("y", w[1])), n(p("y", w[2]))]
        for i in range(3, len(w), 2):
            out += [n(p("x", w[i])), n(p("z", w[i + 1]))]
        return " ".join(out)
    if k == "kh1_place" and w[1] == "_door_aw02event":
        # (the leaf is drawn by the models whose node swings it, #29 and mi/ob/52.z, at this place in the room's units:
        # x 2.111 x - 42.67, z 2.161 z - 0.43, scale 0.53 x the frame; its keyhole lines with it)
        x, scale = float(point(w, 2)[0]), float(w[w.index("scale") + 1])
        place = " ".join(["kh1_place", "_door_aw03event", *point(w, 2)[:2], n(LD_Z5), *w[5:]])
        return "\n".join("# (in #29's settings) " + line for line in [place, *keyhole_shut(x, scale)])
    return None  # room 1's own


FRAME = (
    "knots x 19.9141 19.9214 19.9671 19.9725 20.1791 20.1762 20.2215 20.2283 knots y 0.0000 0.0000 0.2544 0.2585"
    " 0.2756 0.2935 0.3021 0.2976 0.3551 0.3580 knots z -3.1022 -3.1074 -2.8000 -2.8000 -2.7093 -2.7353"
)
# (room 1's comment there): room 5's own, and its line where the map of room 1's is not enough
OWN = {
    "# the book painted on the desk": [
        "# the book painted on the desk, on its top (0.484; it lay 0.029 under it, room 1's 0.009 over its own)"
    ],
    "# the little door's frame on Days's door00": [
        "# the little door's frame on Days's door00, each edge then on Days's (room -0.616 -0.508 -0.078 0.032 across,"
        " 0.5522 0.627",
        "# 0.6357 0.7646 up, its front 0.138 before the wall at -6.341, its passage back -7.145; Days's room 5 model)",
    ],
}
HOLE = [
    "# the giant door's hole for it (KH1 x -1..1) left open: the exit the rabbit runs through. Days's frame (door00)",
    "# stands 0.037 left of it and is smaller, so the hole outside the frame's opening is covered on the door's front",
    "# (z -2.8) with its own planks, its corners on the hole's edge laid as the door's there (the map's places, before",
    "# the door's move_part: 20.3 + (x - 20.3078) / 0.6604, y / 0.6604): the strip right of the",
    "# frame, and the band over its roof in two at the roof's peak (the frame hides where they run behind it)",
    "shut 19.7 0 -2.802 20.3 0.7 -2.798 poly 20.1051 0.0000 20.2001 0.0000 20.2051 0.4850 20.1051 0.5289",
    "shut 19.7 0 -2.802 20.3 0.7 -2.798 poly 19.7950 0.4850 19.9446 0.5506 19.9446 0.4575 19.7950 0.3901",
    "shut 19.7 0 -2.802 20.3 0.7 -2.798 poly 19.9446 0.5506 20.0000 0.5750 20.1051 0.5289 20.1051 0.3852 19.9446 0.4575",
]
WEST = [
    "# in the drawing) and behind its bed (not shown): room z -6.6 to 3.7, on KH1's own wall faces beside it (map x",
    "# 17.24, room x -6.276, 0.04 before the drawn wall: KH1's hull, room 1's at 0.2 of its size; on the drawn wall",
    "# the player walked 0.085 further in there)",
]


def lines(kind):
    out, last = [], ""
    for line in aw_fit.lines(kind, 5):
        if line.startswith("#"):
            last = line
            if line.startswith("# the giant door's hole for it"):
                return out + HOLE
            own = next((v for k, v in OWN.items() if kind == "drawing" and line.startswith(k)), None)
            if line.startswith("# in the drawing) and behind its bed"):
                own = WEST
            if line.startswith("# -13.8, 0.2 before"):
                own = []
            line = line.replace("keys 4 5)", "keys 14 15)")
            out += [line] if own is None else own
            continue
        m = mini(line, last)
        if m is None:
            out.append("# (room 1's own, left to room 5's settings) " + line)
            continue
        if "little door's frame" in last:
            m = m.replace(" tex", f" {FRAME} tex").replace(" floors_stay", f" {FRAME} floors_stay")
        if kind == "drawing" and "book painted on the desk" in last:
            m = m.replace(" 17.1992 0 2.7965 ", " 17.1992 0.0305 2.7965 ")
        out.append(m)
    return out


if __name__ == "__main__":
    mark = "# -- room 1's fit (aw_fit.py) on the miniature (aw_fit_mini.py): x 0.2 x + 20, y and z 0.2 of room 1's"
    for name, kind in (("wd_aw#16/mdl/aw_02a", "drawing"), ("wd_aw#15/collision", "collision")):
        aw_fit.refit(name, [mark, *lines(kind)])
