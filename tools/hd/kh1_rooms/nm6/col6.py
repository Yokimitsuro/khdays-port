"""col6.py [out dir]: rooms 6 and 9's collision: Days's floors, fence, gates and unseen walls kept, the crater's wall on KH1's line, the rocks as drawn"""

import numpy as np
import os
from gen6 import A, DOWN, FRAME, ROCK17, W, box, f2, f3, inv
from lib import MADE
from raw import T0, s


# KH1's wall at its foot, the innermost it stands: from the river's south mouth round by west and north to its north one, and back by the south-east
def foot():
    p = W[np.abs(W[..., 1] + 47.06) < 0.03]
    u = np.unique(p.round(2), axis=0)[:, [0, 2]]
    a = np.degrees(np.arctan2(u[:, 1] - 28, u[:, 0])) % 360
    i = np.argsort(a)
    return u[i], a[i]


def line(a0, a1, ends):
    u, a = foot()
    q = [p for p, w in zip(u, a) if a0 < w < a1]
    o = [ends[0]] + q + [ends[1]]
    k = [o[0]]
    for i in range(1, len(o) - 1):  # (corners on a straight run left out)
        d = A(o[i + 1]) - A(k[-1])
        e = A(o[i]) - A(k[-1])
        if abs(d[0] * e[1] - d[1] * e[0]) / np.hypot(*d) > 0.04:
            k.append(o[i])
    return k + [o[-1]]


plan = lambda p: (A(p) - T0[[0, 2]]) / s
ang = lambda p: float(np.degrees(np.arctan2(p[1] - 28, p[0])) % 360)
SM_W, SM_E, NM_N, BR_S = plan((-20.31, 24.68)), plan((-15.91, 23.59)), plan((-2.62, -18.47)), plan((-2.9, 3.6))
ROCKS = {5: 0, 8: 0, 9: 0, 17: ROCK17[2], 18: 0, 19: 0}


def main():
    r = lambda y: (y - T0[1]) / s
    lo, hi = r(-24.2), r(23.2)
    C = [
        "map kh1map/nm00_05.bin",
        "kh1_area 8",
        FRAME,
        "# Days's own floors, slopes, bridge and fence kept (their heights exactly), its exits, ceilings and unseen walls;",
        "# but its rocks and the broken bridge up at the exit, which are walked as KH1's are drawn, and its crater's wall, on KH1's line",
    ]
    rb = []
    for i in ROCKS:
        a, b = box(i)
        a = a * s + T0
        b = b * s + T0
        d = ROCKS[i] * s
        rb.append((a[0] - 0.6, a[2] + d - 0.6, b[0] + 0.6, b[2] + d + 2.3 if i == 17 else b[2] + d + 0.6))
    ex = " ".join("except %s %s %s %s" % tuple(map(f2, q)) for q in rb)
    wall = [
        (-72.5, -44, -55.5, -24.5),
        (-72.5, 8.5, -55.5, 25.2),
        (-72.5, -25.2, -71.5, 9),
        (-56.2, -43.8, -20, -43),
        (-56.2, 24.4, -20, 25),
        (-20.6, -43.8, -3.3, -25.2),
        (-3.6, -25.6, -2.4, -18.3),
        (-4.7, -25.9, -2.4, -18.3),
        (-12.1, 8.6, -4.3, 22),
        (-16.1, 21.6, -11.7, 23.8),
        (-4.7, 3.4, -2.7, 9),
        (-3.8, -3.45, -2.5, -3.38),
        (-3.8, -3.45, -3.6, 3.6),
        (-3.8, 3.45, -2.6, 3.6),
        (-0.2, 2.8, 0.7, 4.1),
    ]
    C += [
        "keep grounds -90 -90 90 90 y -30 -22.6",
        "keep grounds -90 -90 90 90 y -22.6 -5 " + ex,
        "keep ceilings -90 -90 90 90 except -3.9 -3.5 -2.7 3.6",
        "keep walls -90 -90 90 90 " + ex + " " + " ".join("except %s %s %s %s" % tuple(map(f2, q)) for q in wall),
        "# the iron fence, seen through: bodies and attacks stop at it, the camera does not",
        "keep walls -22.2 -22 -1.7 26.6 y -22.55 -18.25 camera_passes",
        "keep grounds -22.2 -22 -1.7 26.6 y -18.45 -18.2 camera_passes",
        "keep nohit -90 -90 90 90",
        "keep slide -90 -90 90 90",
        "keep sicon -90 -90 90 90",
        "drop_faces others",
    ]
    C += [
        "# the crater's wall where KH1 draws it, up over the rim as Days's: the west, then the south-east beside the river"
    ]
    for a0, a1, e in ((ang(SM_W), ang(NM_N), (SM_W, NM_N)), (ang(BR_S), ang(SM_E), (BR_S, SM_E))):
        l = line(a0, a1, e)
        for i in range(0, len(l) - 1, 8):
            C.append(
                "fence %s %s %s seen" % (f2(lo), f2(hi), " ".join("%s %s" % (f3(x), f3(z)) for x, z in l[i : i + 9]))
            )
    C += ["# the rocks as they are drawn, one where the drawing moves it, their tops caught on from a jump"]
    for i, d in ROCKS.items():
        a, b = box(i)
        q = (a[0] - 0.1, a[2] - 0.1, b[0] + 0.1, b[2] + 0.1)
        C.append(
            "bank_drawn 28 1 whole -47.5 %s%s %s"
            % (
                " ".join(map(f2, q)),
                " by 0 0 %s" % f3(d) if d else "",
                " ".join(map(f2, (q[0], q[1], q[2], q[1], q[2], q[3], q[0], q[3]))),
            )
        )
    # (no cutscene stands anyone up there)
    g = (plan((-4.2, -8)), plan((24, 10)))
    g = " ".join(map(f2, (g[0][0], g[0][1], g[1][0], g[0][1], g[1][0], g[1][1], g[0][0], g[1][1])))
    C += [
        "# the broken bridge as it is drawn: the ground, the three planks, the post by them (its foot in the ground) and its top;",
        "# KH1's upper level as far down as the drawing puts it",
    ]
    C += ["bank_drawn %d 1 by 0 %s 0 %s" % (n, f3(DOWN), g) for n in (19, 21, 22, 23)]
    for i, ts in ((76, (14, 51)), (79, (13, 51)), (80, (12, 51)), (82, (4, 50))):
        a, b = box(i)
        q = (a[0] - 0.02, a[2] - 0.02, b[0] + 0.02, b[2] + 0.02)
        C += [
            "bank_drawn %d 1 by 0 %s 0 %s"
            % (n, f3(DOWN), " ".join(map(f2, (q[0], q[1], q[2], q[1], q[2], q[3], q[0], q[3]))))
            for n in ts
        ]
    # (KH1's planks lie .03 to .2 apart: a foot stepping over the gap fell for a frame)
    q = [
        inv(p)
        for p in ((-0.981, -0.104, -2.785), (-0.990, -0.104, 1.880), (-1.014, -0.106, 1.880), (-1.172, -0.106, -2.785))
    ]
    C += [
        "# the slit between the second plank and the third stepped over",
        "bank " + " ".join(" ".join(map(f3, q[k])) for k in (0, 2, 1, 0, 3, 2)),
    ]
    C += ["catch -.3 2.7 .8 3.8 y 1.7 2.2"]
    C += ["catch %s %s %s %s y -22.9 -19" % tuple(map(f2, q)) for q in rb]
    # (the moved rock's back stands .5 from the wall: a body falling there hung between them)
    B = [
        ((x, y, z), (x, y, 25.95))
        for x, y, z in (
            (-42.75, -21.35, 24.6),
            (-42.06, -21.29, 24.94),
            (-40.57, -21.69, 25.28),
            (-39.08, -22.1, 24.94),
            (-38.43, -22.1, 24.4),
        )
    ]
    m = lambda p: " ".join(f3(v) for v in (A(p) - T0) / s)
    C += [
        "# the gap behind the moved rock closed at its edge: a body falling in hung between it and the wall",
        "bank "
        + " ".join(" ".join((m(a0), m(b1), m(b0), m(a0), m(a1), m(b1))) for (a0, a1), (b0, b1) in zip(B, B[1:])),
    ]
    d = os.path.join(MADE, "graphics/mi/wd")
    for n, room in ((17, 6), (25, 9)):
        os.makedirs(os.path.join(d, "wd_nm#%d" % n), exist_ok=True)
        h = [
            "# Halloween Town room %d's collision (mi/wd/wd_nm #%d), for KINGDOM HEARTS FINAL MIX's nm00_05 drawn as #18's settings lay it out"
            % (room, n),
            '# (docs/KH2_MAPS.md, "Halloween Town rooms 6 and 9"); generated by the maintainer\'s nm6/col6.py.'
            + ("" if n == 17 else " Room 9's unseen walls (`sicon`) kept."),
        ]
        open(os.path.join(d, "wd_nm#%d" % n, "collision.kh2map.txt"), "w", newline="\n").write("\n".join(h + C) + "\n")
    print(len(C), "lines")


if __name__ == "__main__":
    main()
