"""ship4_fit.py: pp room 4's settings (wd_pp #11 pp_05, drawn only: Days's collision stays): KH1's ship, sea and
sky (pp00_02 area 8, room 6's settings' own lines for the ship) on Days's prop ship, Days's rocks in their places.
Runs after deck_fit.py, whose settings of room 6 it takes the ship's lines from."""

from pathlib import Path
import numpy as np
from lib import MADE
from deck_fit import TINT, n, words

S = 1.3  # the deck's size: the prop's decks, hull and masts are Days's own deck's
SEA = 0.1  # KH1's sea over Days's (y 0): the rocks' feet end on it
X, Z = 29.34, -117.5  # x4 = X - S z, z4 = Z + S x (stern -3.5, bow 58.3, bowsprit 70.2: Days's)
Y = SEA + 7.83  # (KH1's sea is at -7.83 of the deck's units)
ME = "mi/wd/wd_pp:11/mdl/pp_05"
HEAD = f"""# Neverland's room 4 (mi/wd/wd_pp #11, pp_05: the rocks at sea; collision #10) with KINGDOM HEARTS FINAL MIX's ship, sea
# and sky (pp00_02, kh1_third) in place of its pictures of them (docs/KH2_MAPS.md, "The rocks by the pirate ship"). Drawn
# only: the rocks are Days's own, in their places, and its collision is left alone. Written by
# tools/hd/kh1_rooms/pp/ship4_fit.py.
map kh1map/pp00_02.bin
# KH1's ship on Days's, whose decks, hull and masts are as large as its room 0's: 1.3, its stern, bow and bowsprit's end
# on Days's, its sea {SEA} over Days's
map_frame {n(S)} {n(S)} {n(S)} 270 0 0 {n(X)} {n(Y)} {n(Z)}
# KH1's area, as the deck's: the effects its .bin places for it, the lanterns' among them
kh1_area 8
groups 1f
# Nothing of KH1's is under what stands here: its deck's own colour, away from the lamps, for all of it
ground_colour 0
"""


def ship():
    """Room 6's lines for the ship itself (the cabin's door shut)."""
    out, on = [], False
    for l in Path(MADE, "graphics/mi/wd/wd_pp#16/mdl/pp_02_dp.kh2map.txt").read_text(encoding="utf-8").splitlines():
        if l.startswith("# KH1's objects"):
            on = True
        if l.startswith(("# the gun EV_PP", "# Days's rocks about")):
            on = False
        if on:
            out.append(l)
    i = next(k for k, l in enumerate(out) if l.startswith("objects"))
    return [
        "# The ship as rooms 0 and 6 have it (their settings say why of each): its flags, wheel and shut doors, its things, its",
        "# decks, yards and nests at Days's heights",
    ] + [l for l in out[i:] if not l.startswith("#")]


def rocks():
    at = words(np.array([-Z, -Y, X]) / S)  # the room into the map: x = (z4 - Z) / S, z = (X - x4) / S
    here = f"game_shapes {ME} {1 / S:.6f} 90 {at}"
    return [
        "# Days's rocks, where they are: what is stood on takes shadows. As dark as KH1's night has its ship beside Days's,",
        "# in the rocks Birth by Sleep's Neverland has (pp01: its rocks' tops, layered cliffs and columns), as light as Days's are",
        "wear rock00 bbsmap/pp01/pp_cl00.dds 2 2",
        "wear rock02 bbsmap/pp01/pp_cl00.dds",
        "wear 05rock01 bbsmap/pp01/pp_ro10.dds",
        "wear 05rock05 bbsmap/pp01/pp_ro10.dds",
        "wear 05rock03 bbsmap/pp01/pp_ro11.dds 1 2 joined",
        "wear 05rock03_2 bbsmap/pp01/pp_ro11.dds",
        "wear 05rock04 bbsmap/pp01/pp_ro11.dds",
        "# and, as there, the tops' rock broken unevenly over the cliffs' edges",
        "edge bbsmap/pp01/pp_cl02m.dds 2.6 4.85 rock00 rock02",
        "waves 56 9.5 1.15 5 8.2 2.75 rock01 rock02 rock03 rock03_2 rock04 rock05",
        f"{here} ground tint {TINT} shapes rock00 rock02",
        "# (these without the blue of Days's sea painted along their feet)",
        f"{here} ground foot 0.125 tint {TINT} shapes rock01 rock03 rock03_2 rock04 rock05",
        "# what lies about them",
        f"{here} tint {TINT} shapes box doll bottle00",
        "# the far ones, flat pictures in Days, made solid: in those cliffs, the cards' few texels too big",
        f"{here} solid skin bbsmap/pp01/pp_ro10.dds 12 tint {TINT} shapes rock_a04 rock_a05",
        "# All of them end at the sea (texture 52) and stand upside down in it, black under its whole surface as KH1's ship does",
        "reflect 52 0.1 0",
    ]


if __name__ == "__main__":
    p = Path(MADE, "graphics/mi/wd/wd_pp#11/mdl/pp_05.kh2map.txt")
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(HEAD + "\n".join(ship() + rocks()) + "\n", encoding="utf-8", newline="\n")
