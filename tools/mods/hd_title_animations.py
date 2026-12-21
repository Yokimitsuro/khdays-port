"""HD world title animations for Days's, from the player's own 1.5+2.5 copy: the effect files of each world's title
(KH2's event/effect/<world>_event_<n>.pax, KH1's eveffect/<world>/<name>.dpx; the first effect of each) and the pictures
KH2 keeps resident (effect/texcommon.dpd), with their HD pages, which the port plays in place of Days's own title
(port/runtime/mods/hd_title_animations.h, docs/HD_TITLE_ANIMATIONS.md).

    python tools/mods/hd_title_animations.py --kh2 <kh2.hed_out> [--kh1 <kh1 extraction>]
                                             [--mod "Days - HD World Title Animations"]

--kh2 is KH2's entries as the installer extracts them: original/event/effect/<name>.pax and original/effect/texcommon.dpd
with their remastered/<entry>/-0.dds, -1.dds (one a page, in the order of the pages' places); a folder with the entries
directly in it (OpenKH's data/kh2) does too. --kh1 is KH1's the same way: eveffect/<world>/<name>.dpx and
remastered/eveffect/<world>/<name>.dpx/-<address>.dds (KH1 names a page by its address: the script numbers them in the
order the effect does).

Writes mods/<mod>/kh2fx/<name>.pax or .dpx, kh2fx/texcommon.dpd, kh2fx/<name>/-<n>.dds, kh2fx/titles.txt (which of
Days's title models each effect replaces) and the switch days-mods/hd-world-title-animations.txt; says what it made and
what it left out (the worlds whose effects need KH1's are left out without --kh1). Wonderland's sparkles and the blank
card pictures over Days's own are made too (hd_wonderland_sparkles.py).
"""

from __future__ import annotations

import argparse
import struct
import sys
import zlib
from collections.abc import Callable
from pathlib import Path
from typing import NamedTuple

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import hd_wonderland_sparkles  # noqa: E402
import kh2_pax  # noqa: E402

COMMON = "effect/texcommon.dpd"


class Layer(NamedTuple):
    """One effect of a title: the file it is saved as (mod/kh2fx/<out><ext>), the game and entry it comes from, the Days
    files its models are in (every model of each file: `*`; the files the world's mission start reads, the title's name
    beside them as mi/ob/XX_en.z) and its keys (docs/HD_TITLE_ANIMATIONS.md), which go on the first file's row."""

    out: str
    ext: str
    game: str
    entry: str
    files: list[tuple[str, str]]
    keys: str = ""
    # KH1 only: the HD pages by their address, in the order they are numbered (the order of the pages' places in the
    # effect), and the edits some are given (EDITS).
    pages: tuple[str, ...] = ()


# Wonderland: KH1 keeps every card's glow on, Days lights each one once as it lands. Each glow is tinted cyan inside a
# window of game frames and hidden outside it (`tint` in docs/HD_TITLE_ANIMATIONS.md). A glow is the nth of 5 on its page;
# the windows are measured on a capture of Days' title. The A card, last to land, flashes later than the rest.
GLOWS = (
    ("3900", 1, 71, 100),
    ("3900", 2, 50, 88),
    ("3900", 3, 48, 77),
    ("3900", 4, 148, 165),
    ("3900", 5, 59, 87),
    ("3940", 1, 66, 98),
    ("3940", 2, 50, 84),
    ("3940", 3, 47, 74),
    ("3940", 4, 50, 68),
    ("3940", 5, 56, 84),
)
WONDERLAND_GLOWS = " ".join(f"tint={page}/48+{n}/5:0,1.7,1.05:{start}:{end}" for page, n, start, end in GLOWS)


# Each world's title: its effects in the order they are drawn, the first underneath. The keys are where the title goes
# on Days's screen and how its pictures are arranged to match Days's own, measured on a capture against the effect's.
TITLES: dict[str, list[Layer]] = {
    "Twilight Town": [
        Layer("tt_event_101", ".pax", "kh2", "event/effect/tt_event_101.pax", [("mi/ob/72.z", "TTL_town")]),
    ],
    "Agrabah": [
        Layer(
            "al_event_101",
            ".pax",
            "kh2",
            "event/effect/al_event_101.pax",
            [("mi/ob/73.z", "*"), ("mi/ob/93.z", "*")],
            "scale=1.05 midy=10",
        ),
    ],
    "Beast's Castle": [
        Layer(
            "bb_event_101",
            ".pax",
            "kh2",
            "event/effect/bb_event_101.pax",
            [("mi/ob/C4.z", "*"), ("mi/ob/4F.z", "*")],
            "scale=0.6 midx=65 midy=65 cx=0.04 cy=0.08",
        ),
    ],
    "Olympus Coliseum": [
        Layer(
            "he_event_101",
            ".pax",
            "kh2",
            "event/effect/he_event_101.pax",
            [("mi/ob/BB.z", "*")],
            "scale=0.7 midy=10 block=1 hide=2,3 hide_page=2d20/48*174,2a00/44 follow=2d20/48*849:7 unit=7 "
            "cut=7:0.48:stack cut=8:0.48:stack part=7L+8L:0:0.934:1.68 part=7R+8R:0:-0.934:2.4 part=4+5:0:1.65:1.10 "
            "shrink=7:1:2",
        ),
    ],
    # KH2's blob opening, KH1's backdrop and moon, then KH2's letters (the same effect again, its other pictures).
    "Halloween Town": [
        Layer(
            "nm_event_103",
            ".pax",
            "kh2",
            "event/effect/nm_event_103.pax",
            [("mi/ob/BA.z", "*")],
            "scale=1.35 midy=8 speed=0.5 smooth=0 edge=0.92 until=182 fade=56 hide=1,2,4,5,8,9,10 "
            "hide_page=2a00,0/44,0/88 face=4007c7859d30b3c0 facefrom=18 facein=12 faceto=88 faceout=22 facesize=0.65",
        ),
        Layer(
            "nm_000",
            ".dpx",
            "kh1",
            "eveffect/nm/nm_000.dpx",
            [("mi/ob/BA.z", "*")],
            "scale=3.03 midy=-4 delay=140 speed=0.5 edge=0.92",
            ("1060", "158a0", "11480"),
        ),
        Layer(
            "nm_event_103b",
            ".pax",
            "kh2",
            "event/effect/nm_event_103.pax",
            [("mi/ob/BA.z", "*")],
            "scale=1.25 midy=8 speed=0.5 smooth=0 edge=0.92 hide=2,3,4,6,7,12 hide_page=2a00,2d20,0/44,0/88,32e0/44",
        ),
    ],
    "Wonderland": [
        Layer(
            "aw_001",
            ".dpx",
            "kh1",
            "eveffect/aw/aw_001.dpx",
            [("mi/ob/BD.z", "*"), ("mi/ob/BE.z", "*"), ("mi/ob/BF.z", "*")],
            f"scale=4.01 midy=20 cx=-0.0461 cy=0.0733 hide_page=3980 speed=0.48 {WONDERLAND_GLOWS} keep=1",
            ("6100", "1a620", "115a0", "cd60", "8520", "139c0", "21280"),
        ),
    ],
}


def opened(path: Path) -> bool:
    return path.is_file() and path.stat().st_size > 0


def root_of(game: Path) -> Path:
    """The folder an extraction's entries are under: <game>/original/<entry> as the installer extracts them, or the
    folder itself when it holds them directly (OpenKH's data/kh1)."""
    return game / "original" if (game / "original").is_dir() else game


# KH1's Halloween Town title carries its own lettering (English on page 1060, Japanese on 158a0); the KH2 letters
# are drawn over it, so these pages are edited so that KH1's are not there: page 1060 keeps what is not the lettering
# (the mask: a bit for each of its pixels, row by row, 1 = made transparent; the file is zlib's), page 158a0 is
# transparent from row 400 down. Edited pages are saved uncompressed (A8R8G8B8).
EDITS = {
    ("eveffect/nm/nm_000.dpx", "1060"): ("mask", "hd_title_animations_nm_000_page0.mask"),
    ("eveffect/nm/nm_000.dpx", "158a0"): ("rows", 400),
}


def decode_dds(data: bytes) -> tuple[int, int, list[tuple[int, int, int, int]]]:
    """A DDS, uncompressed 32-bit or DXT5, as (width, height, [(r, g, b, a)])."""
    height, width = struct.unpack_from("<II", data, 12)
    pf = struct.unpack_from("<8I", data, 76)  # size, flags, fourcc, bits, r, g, b, a masks
    body = data[128:]
    if pf[2] == 0x35545844:  # "DXT5"
        px: list = [None] * (width * height)
        pos = 0
        for by in range(0, height, 4):
            for bx in range(0, width, 4):
                a0, a1 = body[pos], body[pos + 1]
                abits = int.from_bytes(body[pos + 2 : pos + 8], "little")
                c0, c1, cbits = struct.unpack_from("<HHI", body, pos + 8)
                pos += 16

                def rgb(c: int) -> tuple[int, int, int]:
                    return ((c >> 11) * 255 // 31, ((c >> 5) & 63) * 255 // 63, (c & 31) * 255 // 31)

                p0, p1 = rgb(c0), rgb(c1)
                cols = [
                    p0,
                    p1,
                    tuple((2 * x + y) // 3 for x, y in zip(p0, p1)),
                    tuple((x + 2 * y) // 3 for x, y in zip(p0, p1)),
                ]
                if a0 > a1:
                    al = [a0, a1] + [((8 - i) * a0 + (i - 1) * a1) // 7 for i in range(2, 8)]
                else:
                    al = [a0, a1] + [((6 - i) * a0 + (i - 1) * a1) // 5 for i in range(2, 6)] + [0, 255]
                for i in range(16):
                    px[(by + i // 4) * width + bx + i % 4] = cols[(cbits >> (2 * i)) & 3] + (
                        al[(abits >> (3 * i)) & 7],
                    )
        return width, height, px
    if pf[3] != 32:
        raise ValueError("a DDS that is neither 32-bit nor DXT5")
    masks = pf[4:8]
    px = []
    for i in range(width * height):
        v = int.from_bytes(body[i * 4 : i * 4 + 4], "little")
        px.append(tuple(((v & m) >> ((m & -m).bit_length() - 1)) if m else 255 for m in masks))
    return width, height, px


def encode_dds(width: int, height: int, px: list) -> bytes:
    """An uncompressed A8R8G8B8 DDS (no mipmaps)."""
    head = b"DDS " + struct.pack("<7I", 124, 0x100F, height, width, width * 4, 0, 0) + bytes(44)
    head += struct.pack("<8I", 32, 0x41, 0, 32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000) + struct.pack(
        "<5I", 0x1000, 0, 0, 0, 0
    )
    return head + b"".join(bytes((b, g, r, a)) for r, g, b, a in px)


def edited(data: bytes, edit: tuple) -> bytes:
    width, height, px = decode_dds(data)
    kind, arg = edit
    if kind == "rows":
        for i in range(int(arg) * width, len(px)):
            px[i] = (255, 255, 255, 0)
    else:
        mask = zlib.decompress((HERE / arg).read_bytes())
        if len(mask) * 8 < width * height:
            raise ValueError(f"{arg} is for a smaller picture")
        for i in range(width * height):
            if mask[i >> 3] >> (7 - (i & 7)) & 1:
                px[i] = px[i][:3] + (0,)
    return encode_dds(width, height, px)


def copy_hd(game: Path, entry: str, out: Path, order: tuple[str, ...] = ()) -> int:
    """An entry's HD pages, remastered/<entry>/-<n>.dds, into `out`: how many. KH2's go in as they are. KH1 names a
    page by its address in hexadecimal (-6100.dds, ...; the FR_..., GR_... ones are other languages' copies of a
    page, which are not taken): `order` lists the addresses in the order they are numbered, as -0, -1, ..."""
    folder = game / "remastered" / entry
    if order:
        pages = [(n, folder / f"-{a}.dds", (entry, a)) for n, a in enumerate(order)]
        if not all(p.is_file() for _, p, _ in pages):
            return 0
    else:
        found = sorted(folder.glob("-*.dds"), key=lambda p: int(p.stem[1:]))
        pages = [(None, p, None) for p in found]
    if pages:
        out.mkdir(parents=True, exist_ok=True)
    for n, page, key in pages:
        data = page.read_bytes()
        if key in EDITS:
            data = edited(data, EDITS[key])
        (out / (page.name if n is None else f"-{n}.dds")).write_bytes(data)
    return len(pages)


# What titles.txt says before the rows and after them (the notes a player reading it needs), and the days each
# world's title first plays.
HEADER = """# HD World Title Animations: effects from KH1 and KH2, played in place of Days's own world titles (needs a build
# with the title hook).
#
#   <Days's file>  <its title model>  <its effect file: KH2's .pax, KH1's .dpx>  [key=value ...]
#
# Keys (docs/HD_TITLE_ANIMATIONS.md has all of them): scale (size), midx midy (the effect's middle), cx cy, sx sy, speed, delay,
# skip, tail, until, fade, smooth, edge, block, hide, hide_page, follow, unit, cut, part, shrink, face, tint, keep.
# To find a world's Days file and model: set KHDAYS_TITLE_SCAN=1, play that world's intro, and search the session
# log for "hd title scan:" (the title model's name starts with TTL_). To centre it: KHDAYS_TITLE_EXTENT=1.
# Put your tuned values on the row.
#
# A world's title plays only on the first mission in that world. The worlds are in the order the game reaches them
# (mission day).

"""
FOOTER = """# Neverland (Days 173 to 176): no row yet. Its closest HD title is Birth by Sleep's t_pp_000.fep, which is a "FEP"
# file, not a PAX ("PAX_") one, and the port's reader wants a PAX. Only KH1's, Re:CoM's and KH2's effects can be played.
#
# The World That Never Was world title does not appear in 358 Days. However, listed is its KH2 effect (eh_event_101.pax).
"""
DAYS = {
    "Twilight Town": "Day 8",
    "Agrabah": "Day 26",
    "Beast's Castle": "Day 73",
    "Olympus Coliseum": "Day 117",
    "Halloween Town": "Day 149",
    "Wonderland": "Day 152 to 156",
}


def rows_text(made: list[str]) -> str:
    """kh2fx/titles.txt for the worlds made: a row for each of an effect's files, the keys on the first."""
    lines = [HEADER.rstrip("\n") + "\n"]
    for world in made:
        lines.append(f"# {world} ({DAYS[world]})")
        for layer in TITLES[world]:
            for n, (file, model) in enumerate(layer.files):
                row = [file, model, layer.out + layer.ext]
                if n == 0 and layer.keys:
                    row.append(layer.keys)
                lines.append(" ".join(row))
    return "\n".join(lines) + "\n\n" + FOOTER


def make(
    kh2: Path,
    mod: Path,
    check: Callable[[bytes], object] = kh2_pax.data_block,
    kh1: Path | None = None,
) -> tuple[list[str], list[str]]:
    """The worlds' title effects into mod/kh2fx/: what was made and what was left out, each with why."""
    common = root_of(kh2) / COMMON
    if not opened(common):
        return [], [f"the world titles: KH2's {COMMON} is not there"]
    if common.read_bytes()[:4] != (0x96).to_bytes(4, "little"):
        return [], [f"the world titles: KH2's {COMMON} is not a 0x96 picture block"]
    out = mod / "kh2fx"
    made, left_out, worlds = [], [], []
    for world, layers in TITLES.items():
        found, why = [], ""
        for layer in layers:
            if layer.game == "kh1":
                if kh1 is None:
                    why = f"KH1's {layer.entry} needs --kh1"
                    break
                original = root_of(kh1) / layer.entry
            else:
                original = root_of(kh2) / layer.entry
            if not opened(original):
                why = f"{layer.game.upper()}'s {layer.entry} is not there"
            elif layer.game == "kh2":
                try:
                    check(original.read_bytes())
                except kh2_pax.PaxError as e:
                    why = f"KH2's {layer.entry} is not an effect the port reads ({e})"
            if why:
                break
            found.append((layer, original))
        if why:
            left_out.append(f"{world}: {why}")
            continue
        out.mkdir(parents=True, exist_ok=True)
        pages, games = 0, []
        for layer, original in found:
            (out / (layer.out + layer.ext)).write_bytes(original.read_bytes())
            hd = copy_hd(kh1 if layer.game == "kh1" else kh2, layer.entry, out / layer.out, layer.pages)
            pages += hd
            games.append(layer.game.upper())
            if not hd:
                left_out.append(f"{world}'s HD pages ({layer.out}): none there")
        worlds.append(world)
        made.append(f"{world}: {' and '.join(dict.fromkeys(games))}'s, {pages} HD pages")
    if worlds:
        (out / "texcommon.dpd").write_bytes(common.read_bytes())
        copy_hd(kh2, COMMON, out / "texcommon")
        if "Wonderland" in worlds:
            # Days's sparkles drawn from KH2's own sparkle picture (the model's other pictures made blank)
            sparkles, sparkles_left_out = hd_wonderland_sparkles.make(out / "texcommon" / "-0.dds", mod)
            made += sparkles
            left_out += sparkles_left_out
        (out / "titles.txt").write_text(rows_text(worlds), encoding="utf-8", newline="\n")
        switch = mod / "days-mods" / "hd-world-title-animations.txt"
        switch.parent.mkdir(parents=True, exist_ok=True)
        switch.write_text(
            "HD World Title Animations (tools/mods/hd_title_animations.py)\n", encoding="utf-8", newline="\n"
        )
    return made, left_out


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--kh2", type=Path, required=True, help="KH2's entries extracted (<kh2.hed_out>)")
    ap.add_argument(
        "--kh1", type=Path, help="KH1's entries extracted: its effect files (eveffect/<world>/*.dpx) and HD pages"
    )
    ap.add_argument("--mod", default="Days - HD World Title Animations", help="the mod folder under mods/")
    args = ap.parse_args(argv)
    try:
        made, left_out = make(args.kh2, Path("mods") / args.mod, kh1=args.kh1)
    except (OSError, kh2_pax.PaxError) as e:
        print(f"hd title animations: {e}", file=sys.stderr)
        return 1
    for line in made:
        print(f"hd title animations: made {line}", file=sys.stderr)
    for line in left_out:
        print(f"hd title animations: left out {line}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
