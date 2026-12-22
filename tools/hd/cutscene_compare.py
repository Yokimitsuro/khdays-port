"""Days's cutscenes in its own rooms against the same cutscenes drawn over a KH2 or KH1 map, shot for shot.

    python tools/hd/cutscene_compare.py run EV_AW --member 2 --out ../khdays-event-lab/compare/aw0
    python tools/hd/cutscene_compare.py sheets --out ../khdays-event-lab/compare/aw0

`run` plays each scene (a key, or a world's prefix such as EV_AW for all its scenes in the lab's manifest) with KH2's
maps on, keeping the session log, which names the stage the scene loads (`a cutscene's stage is \\`2:<member>\\``);
with `--member`, only the scenes staged in that member of the world's archive go on (Wonderland's room 0 is member 2).
Each is then played again with KH2's maps off (Days's own room). Both are shot at the same scene frames (`--step`).
`sheets` lays each scene's shots out in pairs, Days's on the left, the map's on the right (`sheets/<scene>_<page>.png`), to
look for a camera that ends up behind a wall, in the map's geometry or looking at something Days's room does not have.
A run already made is kept (`--again` to make it anew). The lab's own setup applies (docs/EVENT_LAB.md).
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import event_lab  # noqa: E402

STAGE = re.compile(r"a cutscene's stage is `2:(\d+)`")


def scenes_of(names: list[str]) -> list[str]:
    """Scene keys: those given, a world's prefix (EV_AW) widened to its scenes in the manifest, in number order."""
    manifest = json.loads(event_lab.MANIFEST.read_text(encoding="utf-8"))
    known = manifest["scenes"] if isinstance(manifest, dict) and "scenes" in manifest else manifest
    keys = list(known) if isinstance(known, dict) else [s.get("key") for s in known]
    out: list[str] = []
    for name in names:
        if "#" in name:
            out.append(name)
        else:
            out += sorted((k for k in keys if k.startswith(name + "#")), key=lambda k: int(k.split("#")[1]))
    return out


def stage_of(log: Path) -> int | None:
    """The member of the world's archive the scene staged (its session log's last word on it)."""
    if not log.exists():
        return None
    found = STAGE.findall(log.read_text(encoding="utf-8", errors="replace"))
    return int(found[-1]) if found else None


def play(key: str, out: Path, kh2_maps: bool, capture: str, args: argparse.Namespace) -> dict:
    done = out / "result.json"
    if done.exists() and not args.again:
        return json.loads(done.read_text(encoding="utf-8"))
    return event_lab.run_scene(
        key, out, capture=capture, mods=args.mods, timeout=args.timeout, kh2_maps=kh2_maps, keep_log=kh2_maps
    )


def command_run(args: argparse.Namespace) -> int:
    capture = f"0:999999:{args.step}"
    keys = scenes_of(args.scenes)

    def one(key: str) -> str:
        name = key.replace("#", "_")
        mapped = play(key, args.out / "map" / name, True, capture, args)
        member = stage_of(args.out / "map" / name / "session.log")
        if args.member is not None and member != args.member:
            return f"{key}: stage {member}, not {args.member}: left"
        days = play(key, args.out / "days" / name, False, capture, args)
        return (
            f"{key}: stage {member}; map {mapped.get('code')} ({mapped.get('pictures')} shots), "
            f"Days {days.get('code')} ({days.get('pictures')} shots)"
        )

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for line in pool.map(one, keys):
            print(line, flush=True)
    return 0


def command_sheets(args: argparse.Namespace) -> int:
    from PIL import Image, ImageDraw

    (args.out / "sheets").mkdir(parents=True, exist_ok=True)
    for days in sorted((args.out / "days").iterdir()):
        mapped = args.out / "map" / days.name
        shots = sorted(p.name for p in days.glob("f*_own.png") if (mapped / p.name).exists())
        if not shots:
            continue
        first = Image.open(days / shots[0])
        w, h = first.size[0] // args.shrink, first.size[1] // args.shrink
        per_page = args.rows * args.across
        pair_w = 2 * w + 6
        for page, at in enumerate(range(0, len(shots), per_page)):
            pairs = shots[at : at + per_page]
            rows = (len(pairs) + args.across - 1) // args.across
            sheet = Image.new("RGB", (args.across * (pair_w + 12) - 12, rows * (h + 18)), (24, 24, 24))
            draw = ImageDraw.Draw(sheet)
            for n, shot in enumerate(pairs):
                x, y = (n % args.across) * (pair_w + 12), (n // args.across) * (h + 18)
                draw.text((x + 4, y + 2), f"{days.name} {shot[:7]}: Days's room | the map", fill=(230, 230, 230))
                for col, side in enumerate((days, mapped)):
                    sheet.paste(Image.open(side / shot).convert("RGB").resize((w, h)), (x + col * (w + 6), y + 16))
            sheet.save(args.out / "sheets" / f"{days.name}_{page:02}.png")
        print(days.name, len(shots), "pairs")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = ap.add_subparsers(dest="command", required=True)
    p = sub.add_parser("run")
    p.add_argument("scenes", nargs="+")
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--member", type=int, help="only the scenes staged in this member of the world's archive")
    p.add_argument("--step", type=int, default=30, help="a shot every so many scene frames")
    p.add_argument("--jobs", type=int, default=3)
    p.add_argument("--timeout", type=int, default=300)
    p.add_argument("--mods", type=Path, default=event_lab.MODS, help="the mods folder to play with")
    p.add_argument("--again", action="store_true")
    p.set_defaults(run=command_run)
    p = sub.add_parser("sheets")
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--shrink", type=int, default=3)
    p.add_argument("--rows", type=int, default=5, help="rows a page")
    p.add_argument("--across", type=int, default=1, help="pairs a row")
    p.set_defaults(run=command_sheets)
    args = ap.parse_args()
    args.out = args.out.resolve()  # each game runs in a folder of its own
    return args.run(args)


if __name__ == "__main__":
    sys.exit(main())
