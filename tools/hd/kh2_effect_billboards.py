"""How each Days model a KH2 effect's settings redraw (tools/hd/kh2_models/graphics/**/<model>.kh2fx.txt) faces
the camera, against how its settings draw the effect: an unbound element faces the camera as a whole unless the
file says `world`, `frame`, `body`, `node` or binds it to a weapon (docs/KH2_MODELS.md, "KH2 effects"). A model
with Y-axis billboards (BBY) or shapes on its own matrices stands upright in Days, so an effect facing the camera
in its place tips with the camera's pitch; those are marked CHECK. With --mod (the HD PACK folder holding the
KH2 files), an element whose KH2 record binds it to its object (flag 1 on 0x4000-0x4004 or 0x4009: on the model's
frame, or world axes with flag 4) counts as placed too; a file whose lines are all `none` draws nothing.

  python tools/hd/kh2_effect_billboards.py <nitrofs> [--mod <HD PACK>] [<settings file> ...]   (none: every one)
"""

from __future__ import annotations

import struct
import sys
from collections import Counter
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "mods"))
import nitro3d as n3  # noqa: E402

SETTINGS = Path(__file__).resolve().parent / "kh2_models" / "graphics"
PLACED = ("world", "frame", "body", "node", "weapon")  # the words that place an effect other than facing
# a file's own setting lines (kh2_effects_fit.h), not an animation's element
SETTING_WORDS = {"switch", "pax", "world", "alpha_restart", "follow", "colour", "trail", "body", "hands", "lift"}
SETTING_WORDS |= {"otherwise", "scale", "top", "unless", "unscaled", "weapon", "with", "prop", "keep_shapes", "room"}
OBJECT_POINTS = (0x4000, 0x4001, 0x4002, 0x4003, 0x4004, 0x4009)  # kh2_effects.cpp's object_point


def model_data(nitrofs: Path, pack: str) -> bytes | None:
    """The bytes holding a settings folder's models: `<file>` (LZ-compressed when it ends .z) or `<P2>#<entry>`."""
    path, _, entry = pack.partition("#")
    if not (nitrofs / path).is_file():
        return None
    blob = n3.read(nitrofs, path)
    if entry:
        entries = n3.p2_entries(blob)
        blob = entries[int(entry)] if int(entry) < len(entries) else None
    return n3.unpacked(blob) if blob else None


def shapes_of(data: bytes, name: str) -> list[tuple[int, str]] | None:
    """The shapes of the model called `name` in any BMD0 of `data` (shape_matrices), None if there is none."""
    at = data.find(b"BMD0")
    while at >= 0:
        for model_name, _, model in n3.models(data, at):
            if model_name == name:
                return n3.shape_matrices(data, model)
        at = data.find(b"BMD0", at + 4)
    return None


def pax_of(blob: bytes) -> bytes | None:
    """The PAX in a KH2 file: the file itself, or a BAR's (a .mag, 00effect.bar) entry of type 0x12."""
    if blob[:4] == b"PAX_":
        return blob
    if blob[:4] == b"BAR":
        for i in range(struct.unpack_from("<I", blob, 4)[0]):
            kind, _, _, at, size = struct.unpack_from("<HH4sII", blob, 16 + 16 * i)
            if kind == 0x12:
                return blob[at : at + size]
    return None


def object_bound(mod: Path, file: str, element: int) -> bool:
    """Whether KH2's record of `element` in `file` (under the mod) binds it to its object (choose_placement)."""
    if not (mod / file).is_file():
        return False
    pax = pax_of((mod / file).read_bytes())
    if pax is None or element >= struct.unpack_from("<I", pax, 8)[0]:
        return False  # a .dpx, or an element past the records: unbound
    bone = struct.unpack_from("<H", pax, 0x10 + 80 * element + 6)[0]
    flags = struct.unpack_from("<I", pax, 0x10 + 80 * element + 0x10)[0]
    return bool(flags & 1) and bone in OBJECT_POINTS


def unplaced_lines(text: str, mod: Path | None) -> int:
    """How many of a settings file's element lines face the camera (none: `none`; with `mod`, object-bound ones)."""
    pax, count = None, 0
    for line in text.splitlines():
        w = line.split("#")[0].split()
        if len(w) >= 2 and w[0] == "pax":
            pax = w[1]
        elif len(w) >= 2 and w[0] not in SETTING_WORDS and w[1].lstrip("-").isdigit():
            file = w[2] if len(w) > 2 and "/" in w[2] else pax
            if mod is None or file is None or not object_bound(mod, file, int(w[1])):
                count += 1
    return count


def report(nitrofs: Path, settings: Path, mod: Path | None = None) -> str:
    folder = settings.parent.relative_to(SETTINGS).as_posix()
    pack = folder.removesuffix("/mdl")
    name = settings.name.removesuffix(".kh2fx.txt")
    text = settings.read_text(encoding="utf-8")
    words = {w for line in text.splitlines() for w in line.split("#")[0].split()}
    placed = [w for w in PLACED if w in words]
    if not placed and not unplaced_lines(text, mod):
        placed = ["bound by its records" if mod and "none" not in words else "nothing (none)"]
    data = model_data(nitrofs, pack)
    shapes = shapes_of(data, name) if data else None
    if shapes is None:
        return f"{pack}/{name}: model not found"
    kinds = Counter(kind or "own" for _, kind in shapes)
    upright = kinds["BBY"] + kinds["own"] > 0
    mark = "CHECK " if upright and not placed else ""
    seen = ", ".join(f"{kinds[k]} {k}" for k in ("BB", "BBY", "own") if kinds[k])
    return f"{mark}{pack}/{name}: shapes {seen}; drawn {' '.join(placed) or 'facing the camera'}"


def main(argv: list[str]) -> int:
    if not argv:
        print(__doc__)
        return 2
    nitrofs, rest, mod = Path(argv[0]), argv[1:], None
    if rest[:1] == ["--mod"] and len(rest) > 1:
        mod, rest = Path(rest[1]), rest[2:]
    files = [Path(a).resolve() for a in rest] or sorted(SETTINGS.rglob("*.kh2fx.txt"))
    for f in files:
        print(report(nitrofs, f, mod))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
