"""Makes Wonderland's HD sparkles for the HD World Title Animations mod (docs/HD_TITLE_ANIMATIONS.md).

Days draws the sparkles in Wonderland's title from three 128x32 pictures of single pixels (BD.z's particle02 and
particle03, BE.z's particle01). The KH1 effect has nothing like them, so the port keeps drawing Days' own title model
next to the effect (`keep=1` in kh2fx/titles.txt) and this tool replaces that model's textures:

- Each speck becomes the four-point sparkle from KH2's shared pictures (the first page of texcommon), four times
  bigger, in the same place and as bright as the speck.
- The card letters, card backs and blue outlines become blank pictures, so only the sparkles show.

    python tools/mods/hd_wonderland_sparkles.py --page <texcommon/-0.dds> --mod <mods/Days - HD World Title Animations>

The pictures are written to <mod>/graphics/mi/ob/<file>/tex/<texture>.png, the names the port's texture replacement
looks for. The speck positions are stored here as plain numbers. The sparkle is read from the player's own copy of
KH2, so nothing of KH2's is stored in this file.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

from PIL import Image

SCALE = 4  # how many times bigger the HD strips are than Days'
STAR = 17  # size of the sparkle in the HD strips, in pixels

# Where the sparkle is on KH2's first shared page (256 x 512). Its brightest pixel is the middle of the flare.
PAGE_SIZE = (256, 512)
STAR_BOX = (69, 40, 91, 55)  # left, top, right, bottom
STAR_RADIUS = 11

# Days' specks are pale blue in the picture but show white in the game, so the sparkles are white. A speck's brightness
# is its alpha, 139 at most.
BRIGHTEST = 139

# the specks in each picture: (x, y, alpha), in the 128 x 32 picture
STRIPS: dict[str, list[tuple[int, int, int]]] = {
    "BD.z/tex/particle02@particle02_pl": [
        (101, 2, 90),
        (38, 4, 90),
        (107, 4, 106),
        (113, 4, 49),
        (16, 5, 49),
        (67, 5, 90),
        (49, 6, 65),
        (76, 6, 65),
        (8, 7, 90),
        (109, 8, 90),
        (45, 9, 139),
        (2, 10, 90),
        (73, 10, 90),
        (84, 10, 65),
        (11, 11, 139),
        (18, 11, 106),
        (58, 11, 65),
        (80, 11, 139),
        (54, 12, 65),
        (114, 12, 90),
        (22, 13, 49),
        (40, 13, 139),
        (102, 13, 90),
        (124, 13, 65),
        (4, 14, 139),
        (75, 14, 139),
        (91, 14, 49),
        (15, 15, 90),
        (48, 15, 139),
        (87, 15, 139),
        (120, 15, 139),
        (79, 16, 90),
        (11, 17, 139),
        (28, 17, 32),
        (34, 17, 90),
        (44, 17, 90),
        (53, 17, 139),
        (68, 17, 139),
        (112, 17, 139),
        (20, 19, 139),
        (74, 19, 90),
        (87, 19, 65),
        (99, 19, 90),
        (104, 19, 139),
        (42, 20, 139),
        (60, 20, 49),
        (81, 21, 90),
        (109, 21, 90),
        (14, 22, 139),
        (37, 22, 90),
        (118, 22, 65),
        (4, 23, 90),
        (52, 23, 106),
        (76, 25, 106),
        (112, 25, 106),
        (47, 26, 106),
        (106, 26, 90),
        (72, 27, 65),
        (35, 28, 90),
        (101, 28, 90),
        (6, 30, 65),
        (42, 30, 65),
    ],
    "BD.z/tex/particle03@particle02_pl": [
        (21, 2, 90),
        (46, 2, 90),
        (35, 3, 90),
        (90, 3, 90),
        (108, 3, 90),
        (17, 4, 139),
        (78, 4, 139),
        (99, 5, 90),
        (1, 6, 65),
        (59, 6, 90),
        (82, 6, 90),
        (114, 6, 90),
        (122, 6, 90),
        (24, 8, 90),
        (50, 8, 139),
        (68, 8, 65),
        (108, 8, 139),
        (88, 9, 139),
        (33, 10, 65),
        (43, 10, 139),
        (59, 10, 65),
        (76, 10, 90),
        (81, 11, 139),
        (123, 11, 106),
        (54, 13, 139),
        (106, 13, 90),
        (113, 13, 90),
        (119, 13, 90),
        (9, 14, 139),
        (16, 15, 90),
        (26, 16, 49),
        (43, 16, 90),
        (48, 16, 139),
        (84, 16, 139),
        (102, 16, 106),
        (110, 16, 139),
        (74, 17, 90),
        (118, 19, 106),
        (40, 20, 106),
        (78, 20, 139),
        (18, 22, 49),
        (51, 22, 65),
        (105, 22, 65),
        (82, 23, 65),
        (112, 24, 139),
        (77, 26, 49),
        (85, 27, 49),
        (14, 28, 32),
        (43, 28, 49),
        (114, 28, 65),
        (107, 29, 49),
    ],
    "BE.z/tex/particle01@particle01_pl": [
        (122, 2, 90),
        (57, 4, 90),
        (116, 4, 106),
        (92, 5, 90),
        (46, 6, 65),
        (83, 6, 65),
        (23, 7, 90),
        (114, 8, 90),
        (50, 9, 139),
        (108, 9, 106),
        (29, 10, 90),
        (75, 10, 65),
        (86, 10, 90),
        (20, 11, 139),
        (37, 11, 65),
        (79, 11, 139),
        (117, 12, 139),
        (9, 13, 49),
        (55, 13, 139),
        (59, 13, 90),
        (121, 13, 90),
        (27, 14, 139),
        (84, 14, 139),
        (16, 15, 90),
        (72, 15, 139),
        (103, 15, 139),
        (67, 16, 139),
        (80, 16, 90),
        (3, 17, 32),
        (42, 17, 139),
        (51, 17, 90),
        (61, 17, 90),
        (91, 17, 139),
        (111, 17, 139),
        (11, 19, 139),
        (85, 19, 90),
        (124, 19, 90),
        (35, 20, 49),
        (47, 20, 90),
        (98, 20, 49),
        (78, 21, 90),
        (114, 21, 90),
        (17, 22, 139),
        (58, 22, 90),
        (105, 22, 65),
        (27, 23, 90),
        (43, 23, 106),
        (83, 25, 106),
        (48, 26, 106),
        (117, 26, 90),
        (87, 27, 65),
        (60, 28, 90),
        (122, 28, 90),
        (25, 30, 65),
        (53, 30, 65),
    ],
}

# the title's other textures, replaced by blank pictures: name and size
BLANKS: dict[str, tuple[int, int]] = {
    "BD.z/tex/A@A_pl": (64, 64),
    "BD.z/tex/D@A_pl": (64, 64),
    "BD.z/tex/L@A_pl": (64, 64),
    "BD.z/tex/N@A_pl": (64, 64),
    "BD.z/tex/trump02@trump02_pl": (128, 256),
    "BD.z/tex/trump@trump_pl": (128, 256),
    "BE.z/tex/D@D_pl": (64, 64),
    "BE.z/tex/E@D_pl": (64, 64),
    "BE.z/tex/N@D_pl": (64, 64),
    "BE.z/tex/R@D_pl": (64, 64),
    "BE.z/tex/W@D_pl": (64, 64),
    "BE.z/tex/o@D_pl": (32, 64),
    "BE.z/tex/trump02@trump02_pl": (128, 256),
    "BE.z/tex/trump@trump_pl": (128, 256),
    "BF.z/tex/ray01@ray01_pl": (64, 128),
    "BF.z/tex/ray02@ray02_pl": (64, 128),
}


def star_of(page: Image.Image) -> list[list[float]]:
    """Cuts the sparkle out of KH2's page as a STAR x STAR grid of brightnesses (0 to 1), centred on its peak."""
    rgba = page.convert("RGBA")
    left, top, right, bottom = STAR_BOX
    lum = [
        [max(rgba.getpixel((x, y))[:3]) * rgba.getpixel((x, y))[3] / 65025.0 for x in range(left, right)]
        for y in range(top, bottom)
    ]
    best = max(((v, y, x) for y, row in enumerate(lum) for x, v in enumerate(row)))
    if best[0] <= 0.5:
        raise ValueError("KH2's first shared page has no bright sparkle where it should be")
    _, cy, cx = best
    size = 2 * STAR_RADIUS + 1
    square = Image.new("L", (size, size), 0)
    for y, row in enumerate(lum):
        for x, v in enumerate(row):
            px, py = x - cx + STAR_RADIUS, y - cy + STAR_RADIUS
            if 0 <= px < size and 0 <= py < size:
                square.putpixel((px, py), round(v * 255))
    small = square.resize((STAR, STAR), Image.BICUBIC)
    return [[small.getpixel((x, y)) / 255.0 for x in range(STAR)] for y in range(STAR)]


def strip_of(
    specks: list[tuple[int, int, int]], star: list[list[float]], width: int = 128, height: int = 32
) -> Image.Image:
    """Builds the HD picture of a strip: a sparkle at each speck, as bright as the speck. Edges wrap around."""
    w, h = width * SCALE, height * SCALE
    alpha = [[0.0] * w for _ in range(h)]
    r = STAR // 2
    for x, y, a in specks:
        cx, cy = x * SCALE + SCALE // 2, y * SCALE + SCALE // 2
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                v = star[dy + r][dx + r] * min(a / BRIGHTEST, 1.0)
                px, py = (cx + dx) % w, (cy + dy) % h
                alpha[py][px] = max(alpha[py][px], v)
    out = Image.new("RGBA", (w, h))
    out.putdata([(255, 255, 255, round(a * 255)) if a > 0 else (0, 0, 0, 0) for row in alpha for a in row])
    return out


def make(page: Path, mod: Path) -> tuple[list[str], list[str]]:
    """Writes the sparkle and blank pictures into mod/graphics. Returns what was made and what was left out."""
    if not page.is_file() or page.stat().st_size == 0:
        return [], [f"Wonderland's sparkles: KH2's {page} is not there"]
    try:
        image = Image.open(page)
        image.load()
    except OSError as e:
        return [], [f"Wonderland's sparkles: KH2's {page} cannot be read ({e})"]
    if image.size != PAGE_SIZE:
        return [], [
            f"Wonderland's sparkles: KH2's {page} is {image.width}x{image.height}, not {PAGE_SIZE[0]}x{PAGE_SIZE[1]}"
        ]
    try:
        star = star_of(image)
    except ValueError as e:
        return [], [f"Wonderland's sparkles: {e}"]
    root = mod / "graphics" / "mi" / "ob"
    for name, specks in STRIPS.items():
        target = root / f"{name}.png"
        target.parent.mkdir(parents=True, exist_ok=True)
        strip_of(specks, star).save(target)
    for name, size in BLANKS.items():
        target = root / f"{name}.png"
        target.parent.mkdir(parents=True, exist_ok=True)
        Image.new("RGBA", size, (0, 0, 0, 0)).save(target)
    return [f"Wonderland's sparkles: {len(STRIPS)} HD pictures, {len(BLANKS)} blank ones"], []


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--page", type=Path, required=True, help="KH2's effect/texcommon.dpd first HD page (-0.dds)")
    ap.add_argument("--mod", type=Path, required=True, help="the mod folder (mods/<mod>)")
    args = ap.parse_args(argv)
    made, left_out = make(args.page, args.mod)
    for line in made:
        print(f"hd wonderland sparkles: made {line}", file=sys.stderr)
    for line in left_out:
        print(f"hd wonderland sparkles: left out {line}", file=sys.stderr)
    return 1 if left_out else 0


if __name__ == "__main__":
    sys.exit(main())
