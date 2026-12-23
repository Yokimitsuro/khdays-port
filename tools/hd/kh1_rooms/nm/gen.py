"""gen.py [layout | drawing | all]: writes the two rooms' settings from the fit: the layout they share (room 0's units), each room's
frame, what they draw, their collision; the first two are the passes make.py dumps for the next."""

import sys
import numpy as np
import os
from nm_fit import KP, Put, comp, mesh
from lib import MADE
from heights import days_ground, levels, lift, up_at
from collections import defaultdict
from things import things

f3 = lambda v: ("%.3f" % v).rstrip("0").rstrip(".") if abs(v) > 5e-4 else "0"


def wrap(head, groups, width=118):
    o = []
    l = head
    for g in groups:
        if len(l) + 1 + len(g) > width and l != head:
            o.append(l)
            l = head
        l += " " + g
    if l != head:
        o.append(l)
    return o


def mesh_lines(K, T, F, L):
    o = wrap(
        "stretch_mesh",
        ["%s %s %s %s %s" % (f3(k[0]), f3(k[1]), f3(t[0]), f3(l[-1][1]), f3(t[1])) for k, t, l in zip(K, T, L)],
    )
    o += wrap("stretch_mesh_faces", ["%d %d %d" % tuple(f) for f in F])
    lv = [(i, l) for i, l in enumerate(L) if len(l) > 1]
    o += wrap(
        "stretch_mesh_levels",
        ["%d %d " % (i, len(l)) + " ".join("%s %s" % (f3(a), f3(b)) for a, b in l) for i, l in lv],
    )
    return o


def build():
    K, T, F = mesh()
    put = Put(K, T, F)
    G0 = days_ground()
    L, have = levels(K, T, put, G0)
    return K, T, F, put, G0, L


HEAD = """map kh1map/nm00_01.bin
kh1_area 0
"""


def corner_of(i):  # a corner of the piece no other piece has near
    p = KP[comp == i].reshape(-1, 3)
    o = KP[comp != i].reshape(-1, 3)
    best = None
    for c in np.unique(p.round(3), axis=0)[:60]:
        d = np.min(np.abs(o - c).sum(1))
        if best is None or d > best[0]:
            best = (d, c)
        if d > 0.2:
            break
    return best[1]


def piece_lines(put, L, no=()):
    o = []
    for name, t, frm, to, turn, s in things(put):
        if name in no:
            continue
        y = to[1]
        if y is None:
            y = lift(put, L, (name, t, frm, to, turn, s))
        h = "move_pieces %s %s %s %s %s %s %s" % (
            *map(f3, frm),
            f3(to[0]),
            f3(y),
            f3(to[2]),
            f3(-turn),
        )  # (the port turns the other way: from +z to +x)
        if s != (1, 1, 1):
            h += " scale %s %s %s" % tuple(map(f3, s))
        o += ["# " + name] + wrap(h + " at", ["%s %s %s" % tuple(map(f3, corner_of(i))) for i in t])
    return o


def ground_lines(G0):
    return wrap("lay_ground_face", []) or [
        "lay_ground_face " + " ".join("%s %s %s" % tuple(map(f3, c)) for c in t) for t in G0
    ]


def face_lines(faces):
    o = []
    for t, fs in sorted(faces.items()):
        for f in fs:
            o.append(
                "add_face %d " % t
                + "  ".join(" ".join(map(f3, v[:3])) + " " + " ".join("%.3g" % c for c in v[3:]) for v in f)
            )
    return o


HIDE = [
    "# KH1's one bent piece, its ground, grass and walls, and the spikes on them: made new (tools/hd/kh1_rooms/nm/anew.py)",
    "hide_faces -99 -99 -99 99 99 99 tex 29",
]
DISC = (3.03, -2.93)  # the square's middle, its fountain
SQUARE = [
    (-22.6, -24.75),
    (-15.4, -23.65),
    (-8.2, -22.6),
    (-5.8, -23.6),
    (-4.1, -24.7),
    (-1.4, -26.6),
    (9.4, -27.4),
    (16.4, -26.9),
    (25.05, -24.2),
    (25.6, -21.5),
    (33, -20.5),
    (37, -11),
    (37, -7),
    (32.5, 2.2),
    (29.5, 7.3),
    (19.54, 11.22),
    (14.9, 17.4),
    (12.6, 18.2),
    (5.7, 19.6),
    (-3.1, 21.4),
    (-16.7, 24),
    (-21, 17),
    (-25, 10),
    (-29.5, 2.4),
    (-29, -9),
    (-28.6, -15.1),
    (-26.3, -18.5),
]
PATH = [
    (12.6, 18.2),
    (14.9, 17.4),
    (19.54, 11.22),
    (29.5, 7.3),
    (32.5, 2.2),
    (37, -7),
    (50, -16),
    (67, -16),
    (76, 8),
    (30, 30),
    (10, 30),
]


def path_line():  # the middle of the path's two walls, its bend by the town gate rounded
    a, b, c = map(np.array, ((12.0, 14.6), (31.0, 14.0), (70.0, -5.0)))
    u = (a - b) / np.linalg.norm(a - b)
    v = (c - b) / np.linalg.norm(c - b)
    p, q = b + u * 9, b + v * 9
    return [a] + [(1 - f) ** 2 * p + 2 * f * (1 - f) * b + f * f * q for f in np.linspace(0, 1, 13)] + [c]


# the tops of Days's low walls, KH1's edge stones along them, the bank on their left hand (seen from above, z down)
EDGES = [
    [(20.13, -8.79), (13.09, -19.51), (2.11, -19.74), (-7.29, -11.99)],
    [(-13.54, -6.19), (-9.72, -1.94), (-8.2, 4.66), (-1.43, 9.43), (7.31, 9.43)],
    [(13.49, -5.48), (9.06, -11.22), (6.06, -11.87), (2.94, -12.54), (-3.38, -7.77)],
]


def paving():
    import court

    R = lambda p, r, n=16: " ".join(
        "%s %s" % (f3(p[0] + r * np.cos(a)), f3(p[1] + r * np.sin(a))) for a in np.arange(n) * 2 * np.pi / n
    )
    return [
        "pave_disc %s %s %s %s 43 22 19 15 in %s"
        % (f3(court.TC[0]), f3(court.TC[1]), court.TURN, court.S, R(court.TC, 19)),
        "pave_disc %s %s 20 6.6 43 22 19 15 in %s" % (*map(f3, DISC), R(DISC, 18)),
        *[
            "pave_edge 3.2 .5 1 3 30 8 line %s in %s"
            % tuple(" ".join("%s %s" % tuple(map(f3, p)) for p in q) for q in (l, SQUARE))
            for l in EDGES
        ],
        "pave_path 4.5 4 8 line "
        + " ".join("%s %s" % tuple(map(f3, p)) for p in path_line())
        + " in "
        + " ".join("%s %s" % tuple(map(f3, p)) for p in PATH),
        "pave_rings %s %s 4.5 4 8 30 in %s" % (*map(f3, DISC), " ".join("%s %s" % tuple(map(f3, p)) for p in SQUARE)),
    ]


def place(name, to, turn, s=(1, 1, 1), tile=False):
    return (
        "kh1_place %s %s %s %s %s" % (name, *map(f3, to), f3(turn))
        + (" scale %s %s %s" % tuple(map(f3, s)) if s != (1, 1, 1) else "")
        + (" tile" if tile else "")
    )


def dplus(n, x, y, z):
    d = {"arch": (11.55, -11.8), "tall": (9.6, -30.4), "east": (16.75, -21.9), "guill": (7.3, -21.25)}[n]
    return (x + d[0], y, z + d[1])


BLOCKS = [
    place("item1", (28.41, 5.076, -42.0), 1, (1.83, 1, 2.05), True),
    place("item2", (28.37, 4.076, -40.2), 1, (1.83, 1, 2.05), True),
    place("item1:2", (28.33, 3.077, -38.5), 1, (1.78, 1, 2.05), True),
    place("item2:2", (28.37, 2.22, -36.62), 1, (1.86, 1, 2.05), True),
    place("item3", (10.753, 5.71, -37.55), 0, (1, 1, 1.26), True),
    place("item4", (11.165, 4.71, -36.59), 0, (1, 1, 1.5), True),
    place("item5", (11.59, 3.71, -35.49), 0, (1, 1, 1.49), True),
    place("item6", (12.0, 2.71, -34.25), 0, (1, 1, 1.70), True),
]


def object_lines(put, L):
    from things import things, apply

    d = {t[0]: t for t in things(put)}
    lamp, spider, switch = (
        apply(np.array(p), *d["pumpkin stand"][2:])
        for p in ([22.638, 3.077, 28.151], [22.591, 3.295, 28.179], [23.244, 0.433, 28.145])
    )
    return (
        [
            "objects nm01 0 item1 item1:2 item2 item2:2 item3 item4 item5 item6 mo_dr_1nm2 mo_dr_1nm3 mo_dr_1nm_wm mo_dr_1nmj mo_dr_1nmj_gate mo_bell_jack mo_bkr_statue1 mo_bkr_statue2 mo_bkr_statue3 mo_glamp_pump mo_glamp_spider mo_glamp_switch mo_nm1_clock_l mo_nm1_clock_s mo_nm1_gear mo_nm1_giro"
        ]
        + BLOCKS
        + [
            # (the door in the doorway between anew's walls `door w` and `door e`, as KH1 sets it in its own: its hinge 0.018 along and
            # 0.067 before the opening's front edge, its leaf along the opening's line, KH1's 1.52 wide opening 1.3 times as wide)
            place("mo_dr_1nm2", (-5.730, 2.629 + up_at(put, L, -9.6, 1.0, 2.6), -23.582), -5.36, (1.3, 1, 1.3)),
            place(
                "mo_dr_1nm3", (28.43, 5.472, -43.93), 0, (1.5, 1.22, 1.2)
            ),  # (the pillars' spread and height: hinges on their faces)
            place("mo_dr_1nm_wm", dplus("arch", 4.093, 5.25, 25.369), 0),
            place("mo_dr_1nmj", dplus("tall", -0.575, 7.031, -9.378), 0),
            place("mo_dr_1nmj_gate", (13.675, 2.42, -27.42), 0, (1.551, 1.04, 1.551)),
            "# (its leaves held open, as Days's stand: KH1's own opening, its last frame)",
            "kh1_pose mo_dr_1nmj_gate 1 119",
            place("mo_bell_jack", dplus("tall", -0.717, 8.051, -9.199), 0),
            place("mo_glamp_pump", tuple(lamp), 37.5),
            place("mo_glamp_spider", tuple(spider), 37.5),
            place("mo_glamp_switch", tuple(switch), 37.5),
            *[
                place(n, p, -15.805)
                for n, p in (
                    ("mo_bkr_statue1", (66.055, 1.355, 1.624)),
                    ("mo_bkr_statue2", (52.825, 1.375, -0.773)),
                    ("mo_bkr_statue3", (46.274, 1.355, 9.648)),
                )
            ],  # (statues.py)
            place("mo_nm1_clock_l", dplus("east", 10.319, 11.184, 10.383), 0),
            place("mo_nm1_clock_s", dplus("east", 10.299, 11.188, 10.377), 0),
            place("mo_nm1_gear", dplus("arch", 7.029, 9.833, 22.426), 0),
            place("mo_nm1_giro", dplus("guill", 1.217, 6.067, 5.984), 0),
        ]
    )


SHARE = "graphics/mi/wd/"
GATE = [
    "# the graveyard gate's pillars, no way onto their tops, and its open leaves",
    "fence -.28 50 10.85 -29.4 12.3 -29.4 12.32 -27.8 12.32 -26.45 10.85 -26.45 10.85 -29.4 bodies",
    "fence -.28 50 15.0 -28.5 16.6 -28.5 16.6 -27.1 15.0 -27.1 15.0 -28.5 bodies",
    "fence -.28 8.1 12.32 -27.0 12.32 -28.75 bodies",
    "fence -.28 8.1 15.0 -27.1 15.0 -28.75 bodies",
    "# the hut by the well (KH1's stood with its back on the arch's wall, so KH1 gives it none there; Days's cone held a body",
    "# 0.4 into its east side, and none behind it: the user, 2026-12-21): its drawn walls' outline, from its base up, bodies alone",
    "fence 1.67 6.84 22.87 1.93 23.67 -0.29 24.52 -0.93 25.49 -0.29 26.08 0.75 26.19 2.00 25.23 2.82 24.07 3.13 22.93 2.90 22.87 1.93 bodies",
    "# (its walls, the gate's pillars and the pumpkin fence, which KH1 has stop attacks, for those too)",
    "fence 1.3 6.84 22.87 1.93 23.67 -0.29 24.52 -0.93 25.49 -0.29 26.08 0.75 26.19 2.00 25.23 2.82 24.07 3.13 22.93 2.90 22.87 1.93 attacks",
    "fence 1.6 7.6 10.85 -29.4 12.3 -29.4 12.32 -27.8 12.32 -26.45 10.85 -26.45 10.85 -29.4 attacks",
    "fence 1.6 7.6 15.0 -28.5 16.6 -28.5 16.6 -27.1 15.0 -27.1 15.0 -28.5 attacks",
    "# house b's (west of the square) nook between its low inner wall and high outer one: Days caps it at 6.83 (a ceiling a",
    "# `keep` can't take: it names a slot); the inner wall carried up in its place, so no jump from the nook onto its top",
    "fence 6.83 50 -26.89 1.06 -19.87 -1.44 bodies",
    "# the pumpkin fence on the terrace behind the guillotine, bodies alone (the camera passes): along its drawn panels'",
    "# middle (Days's thin walls there stood up to 0.3 off them, and a body walked into the fence from behind)",
    __import__("fence10").collision(),
    "# the terrace's front ledge before the fence, closed from the low ground to 50 on its drawn face, bodies alone (the",
    "# user's choice, 2026-12-21): Days's floor pass holds a body 0.56 out over a kept floor's edge (Mover_ResolveFloor's",
    "# ring of casts), so it stood in the air past the drawn ledge and dropped; the strip between is then too narrow to enter.",
    "# Past the fence's end (x 9.24) the court is open to the edge and a body steps off it: the face alone, to the ledge's",
    "# top (a wall 0.6 out over it held a body at the edge, unseen: the user's F12, 2026-12-21)",
    "fence -1 50 -7.291 -11.994 2.111 -19.738 9.240 -19.589 bodies",
    "fence -1 2.35 9.240 -19.589 13.088 -19.508 bodies",
]
# (Days's ledge face from the fountain's steps to the court's east corner: x -7.30 -> 2.11 -> 13.09, -24900's faces)
# KH1's own steps, which were of its ground (drawn anew, so hidden): by the fountain, its four (a 2 x 2 square turned as
# Days's ramp there is) sized to the ramp's 2.96 x 2.96 and 1.1 rise; the clock house's ten, moved with the house
KH1_STEPS = [
    "# KH1's steps by the fountain, on Days's ramp there (its collision); the clock house's, moved with it",
    "copy kh1map/nm00_01.bin -2.6 -0.05 9.3 0.05 0.85 11.85 -2.5 0.005 11.313 5.414 -0.2 -9.004 0 scale 1.48 1.375 1.48 tex 3",
    "copy kh1map/nm00_01.bin 9.9 1.3 9.3 15.0 3.55 12.35 0 0 0 16.75 0 -21.9 0 tex 3",
]


def step_faces():
    """KH1's own collision of the clock house's steps (treads, risers, cheeks; not its ground's ramp under them, which the
    body's pass skips), moved as KH1_STEPS's copy is: Days walls its ramp there off, so the steps had no floor of their own"""
    from colown import raw_collision

    C, fl, gr, tr = raw_collision()
    a, b = C.min(1), C.max(1)
    m = (
        (a[:, 0] > 9.9)
        & (b[:, 0] < 15.0)
        & (a[:, 2] > 9.3)
        & (b[:, 2] < 12.35)
        & (a[:, 1] > 1.8)
        & (b[:, 1] < 3.6)
        & ((fl & 0x100000) == 0)
    )
    f4 = lambda v: ("%.4f" % v).rstrip("0").rstrip(".")
    # (their sides shut from the ground to just under each tread: Days's ground runs on under them, and a body came in
    # from the side under the high end; no higher, as KH1 draws no wall over its south side and its north cheek
    # stops at 3.40: flat to 3.9 they stopped a jump off the steps unseen, 2026-12-20)
    N = [
        (26.95, -9.72),
        (27.73, -9.72),
        (28.23, -9.70),
        (28.75, -9.77),
        (29.25, -9.89),
        (29.74, -9.90),
        (30.24, -10.0),
        (31.0, -10.02),
    ]
    S = [
        (26.95, -12.35),
        (27.54, -12.35),
        (28.02, -12.12),
        (28.51, -11.94),
        (29.01, -11.76),
        (29.50, -11.58),
        (30.0, -11.46),
        (30.49, -11.21),
        (31.0, -11.13),
    ]
    X = [27.21, 27.73, 28.23, 28.75, 29.25, 29.74, 30.24, 30.74, 31.0]
    Y = [1.91, 2.11, 2.31, 2.51, 2.71, 2.91, 3.11, 3.31]
    at = lambda E, x: np.interp(x, [p[0] for p in E], [p[1] for p in E])
    sides = [
        "fence 1.5 %.2f %.2f %.2f %.2f %.2f bodies" % (Y[i] - 0.02, X[i], at(E, X[i]), X[i + 1], at(E, X[i + 1]))
        for E in (N, S)
        for i in range(len(Y))
    ]
    # and under each tread's front edge up to just below it, as risers.py shuts Days's raised floors: no way in under
    T = [
        (27.21, 1.91, -12.35, -9.72),
        (27.73, 2.11, -12.12, -9.72),
        (28.23, 2.31, -11.94, -9.70),
        (28.75, 2.51, -11.76, -9.77),
        (29.25, 2.71, -11.58, -9.89),
        (29.74, 2.91, -11.46, -9.90),
        (30.24, 3.11, -11.21, -10.0),
        (30.74, 3.31, -11.13, -10.02),
    ]
    sides += ["fence 1.5 %.2f %.2f %.2f %.2f %.2f bodies" % (y - 0.02, x, z0, x, z1) for x, y, z0, z1 in T]
    # (KH1 gives its treads to the camera alone, its bodies walking a ramp under them; Days's ramp there ends low,
    # so the treads are made to hold bodies)
    sides += ["solid 26.6 1.4 -12.7 31.2 3.6 -9.5"]
    # (and KH1's unseen rails along both edges, 3.1 to 7.5, from 0.7 before its porch: a jump on the steps met them)
    sides += ["drop 26.95 -12.4 31.2 -9.6 3.0 7.6 unseen"]
    return (
        ["# the clock house's steps: KH1's own collision, moved with their drawing (KH1_STEPS)"]
        + sides
        + wrap(
            "move_faces 0 0 0 16.75 0 -21.9 0 at",
            ["%s %s %s" % tuple(map(f4, c)) for c in np.unique(C[m].mean(1).round(4), axis=0)],
        )
    )


# KH1's fog (its place key 1, element number 10): its record's place, the square's end, the stretches put at the south houses,
# its sheets 1.3-8.6 out from it hung on that and cut by the houses, the terrace and the clock house; started where
# the stretches put its middle (KH1's 0.55 0 4.95 to 7.96 -0.13 -16.42, DUMP_PUT), 1.3 times as large (the plan spreads
# KH1's square 1.7 times, its heights kept), drawn over the walls as the user asked (2026-12-20)
FOG = "kh1_effect_place 1 10 7.243 -0.130 -22.851 size 1.3 over\n"


def write(path, text):
    p = os.path.join(MADE, path)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "w", newline="\n").write(text)


def layout(M):
    write(
        SHARE + "nm00_01_layout.txt",
        "# nm00_01 (KINGDOM HEARTS FINAL MIX's Guillotine Square) bent to the plan of Days's Halloween Town rooms 0 and 4, in\n"
        "# room 0's units (docs/KH2_MAP_ROOMS.md, \"Halloween Town rooms 0 and 4\"). Both rooms' drawing and collision take it.\n"
        + "\n".join(M)
        + "\n",
    )


def settings(M, lay, draw, col):
    """lay, col: what each room has of its own, by room"""
    layout(M)
    write(
        SHARE + "nm00_01_drawing.txt",
        "# What both rooms draw of nm00_01 beside its plan: its pictures' sizes, paving, steps, moved pieces, objects\n# KH1's second sky, a plain grey dome over the red one: nm01.ard turns it off (syscall 508)\nhide_sky 2\n"
        + FOG
        + "\n".join(draw)
        + "\n",
    )
    if col:
        write(
            SHARE + "nm00_01_collision.txt",
            "# Both rooms' collision beside the plan: KH1's walls of what the drawing moves, its blocks' own\n"
            + "\n".join(col["both"])
            + "\n",
        )
    for r, f, m, c in (
        (0, "map_frame 1 1 1 0 0 0 0 0 0\n", "wd_nm#3/mdl/nm_01_1", "wd_nm#2"),
        (4, "map_frame 1 1 1 %s\n" % ROOM4, "wd_nm#13/mdl/nm_00", "wd_nm#12"),
    ):
        write(
            SHARE + m + ".kh2map.txt",
            NOTE[r]
            + HEAD
            + "groups 7\n"
            + f
            + SHOT.get(r, "")
            + "include mi/wd/nm00_01_layout.txt\ninclude mi/wd/nm00_01_drawing.txt\n# its ground at the heights of the room's\n"
            + "\n".join(lay[r])
            + "\n",
        )
        if col:
            write(
                SHARE + c + "/collision.kh2map.txt",
                NOTE[r]
                + HEAD
                + f
                + "include mi/wd/nm00_01_layout.txt\ninclude mi/wd/nm00_01_collision.txt\n"
                + "\n".join(col[r])
                + "\n",
            )


ROOM4 = "344.19491 0 0 -75.87146 -1.30078 -11.59758"
# EV_NM 80 and 93: the camera swoops to the town gate's head, where Days's gate has no ledge before it (six triangles)
RISE = "# in a cutscene drawn %s lower: people are placed on the floor Days draws, that much under the one it walks them on\nshot_rise y -300 -300 -300 300 300 300 -%s -%s\n"
SHOT = {
    4: RISE % ((0.074,) * 3),
    0: RISE % ((0.05,) * 3)
    + "# EV_NM 80 and 93 look down on the square from the town gate's head, past a ledge of its pillar Days's has not\nhide_shot 14.4 7.3 7.5 19 9.2 9.3 5.4 7.05 19.65 8.95 9.3 22.1 tex 2\n",
}
NOTE = {
    0: "# Halloween Town room 0 (Guillotine Square) as KINGDOM HEARTS FINAL MIX's nm00_01, in the room's own units\n",
    4: "# Halloween Town room 4 (the entrance: the court and its path) as KINGDOM HEARTS FINAL MIX's nm00_01, room 0's layout\n# put in this room: the two rooms meet at the town gate, Days's gates 0 and 1\n",
}


def new_ground(put, d, room):
    """the ground and walls made new: (what both rooms share, the room's own floor) as Geo"""
    import anew, extra

    E = extra.earth(d)
    g = anew.Geo()
    if room is None:
        for n in anew.WALL:
            anew.wall(g, n)
        anew.rims(g)
        anew.grass(
            g,
            anew.OUT,
            True,
            anew.F_out,
            [(7, 2.0), (16, 3.6), (35, 6), (400, 9)],
            anew.feet(anew.OUT, anew.COURT, 1.22),
        )
        anew.grass(g, anew.MOUND, False, anew.F_in, [(99, 1.8)])
        anew.grass(g, anew.LANE, False, anew.F_in, [(99, 1.8)])
        anew.pillars(g, d)
        anew.horizon(g)
        g.fences = anew.fences(g)
        return g
    anew.PATCH = [t for P, _ in E for t in P]
    anew.floors(g, room)
    anew.earth(g, E, room)
    return g


def beyond_the_gate(P):
    """the lines of what lands past the gate to the next area, where Days shows the sky alone: its trees not drawn, the old earth's
    line dropped (hidden already)"""
    out = []
    for l in P:
        w = l.split()
        if w and w[0] == "move_pieces":
            x, z = float(w[4]), float(w[6])
            if (x, z) == (27.996, -60.81):
                continue
            if any(
                abs(x - u) + abs(z - v) < 0.05
                for u, v in ((32.516, -51.191), (33.455, -62.752), (38.808, -50.788), (21.834, -54.522))
            ):  # (the last a grey tree's three branches: its trunk was of the ground's piece, not drawn; the other grey one stood past the hill's crest, its branch ends alone over it)
                l = "hide_pieces " + l[l.index(" at ") + 1 :]
        out.append(l)
    return out


def main(what):
    K, T, F, put, G0, L = build()
    M = mesh_lines(K, T, F, L)
    if what == "layout":
        layout(M)
        return
    import extra, anew, kcol, edge
    from things import things

    P = piece_lines(put, L, ("fence n", "fence e", "fence s"))
    d = {t[0]: t for t in things(put)}
    out = defaultdict(list)
    extra.steps(out, *extra.RAMP)
    __import__("seams").faces(out, things(put), put, L)  # (house a's band to its plaster)
    __import__("fence10").faces(out)  # (the pumpkin fence laid flat, panel by panel: fence10.py)

    HIDE.append(
        "hide_pieces at "
        + "  ".join(
            "%s %s %s" % tuple(map(f3, corner_of(i)))
            for i in (681, 846, 885, 22584, 21592, 17220, 22996, 6366, 6390, 6448, 15646)
        )
    )  # (6366 6390 6448: branches KH1 leans on its 8.9-high wall's outside; ours there is 5.4, they hung in the air; 22996: the pumpkin fence, laid anew by fence10.py; 17220: a stub of KH1's wall at house a's north corner, its wall drawn anew)
    anew.DOOR_FOOT = 2.629 + up_at(put, L, -9.6, 1.0, 2.6)  # (the doorway's lintel over the door: anew's `door top`)
    G = new_ground(put, d, None)
    HIDE.append("# the court's fences: put on the new grass with the rest")
    HIDE.append("hide_pieces at " + "  ".join("%s %s %s" % tuple(map(f3, corner_of(i))) for i in G.fences))
    R = {r: new_ground(put, d, r) for r in (0, 4)}
    n = len(G.P)
    for r in R:  # (its points after the ones both share)
        g = anew.Geo()
        g.P = G.P + R[r].P
        g.F = {k: [tuple(i + n for i in t) for t in f] for k, f in R[r].F.items()}
        R[r] = ["add_points " + l[11:] for l in R[r].lines() if l.startswith("add_points")] + [
            l for l in g.lines() if l.startswith("add_point_faces")
        ]
    tiles = []  # (nothing repeated: the pumpkin fence, 10, and the flat trees, 44, are laid one picture a panel)
    lay = {r: R[r] for r in R}
    col = {}
    if what == "all":  # (its fences go by what the rooms draw: make.py dumps the drawing first)
        col = {
            r: kcol.ground_lines(put, r, d)
            + ["# the walls drawn anew, on the lines of Days's own"]
            + edge.fences(r, G)
            + (
                GATE
                + ["# the rises that carry a floor of Days's over its lower ground: nobody goes in under it"]
                + __import__("risers").risers(0)
                + step_faces()
                if r == 0
                else []
            )
            for r in (0, 4)
        }
        col["both"] = (
            ["objects nm01 0 item1 item1:2 item2 item2:2 item3 item4 item5 item6"]
            + [b for b in BLOCKS]
            + kcol.move_lines(put, L, things(put))
        )
    settings(
        M,
        lay,
        tiles + paving() + HIDE + KH1_STEPS + face_lines(out) + G.lines() + beyond_the_gate(P) + object_lines(put, L),
        col,
    )


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "all")
