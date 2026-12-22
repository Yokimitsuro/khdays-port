#!/usr/bin/env python3
"""The event lab's runner: plays event scenes in the production runtime, in their own maps, on a virtual clock, and
captures what the graphics card draws. docs/EVENT_LAB.md has the whole of it.

  python tools/hd/event_lab.py list [--search TEXT] [--model e_rox_hb]
  python tools/hd/event_lab.py run EV_TT#1 --out DIR [--capture 0:99999:30]
  python tools/hd/event_lab.py view EV_TT#1 [--at FRAME] [--loop FROM:TO]      # a window, its keys in the docs
  python tools/hd/event_lab.py sweep [SCENE...] [--mods DIR] [--jobs 4]         # resumable, every scene by default
  python tools/hd/event_lab.py report                                          # coverage counts and the HTML table

A run is a fresh game in a temporary folder, so it never touches the player's saves. It ends with its result in
OUT/result.json: code 0 the scene ended, 3 no picture from the graphics card, 4 out of time, 5 the scene could not be
loaded; anything else, or none, is a crash. Seeking is replay: a run always plays from the game's start.
"""

from __future__ import annotations

import argparse
import functools
import hashlib
import html
import json
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "port" / "tools"))
import regress  # noqa: E402

RELEASE = ROOT / "build" / "port" / "obj-release-x64"
EXE = Path(
    os.environ.get("KHDAYS_LAB_EXE", RELEASE / "khdays-native.exe")
)  # a copy, so the port can be built meanwhile
MODS = RELEASE / "mods"
LAB = Path(os.environ.get("KHDAYS_LAB_HOME", ROOT.parent / "khdays-event-lab"))
MANIFEST = LAB / "manifest.json"

# The story walk's start (port/tools/regress_walks/story.input) to the first field, as scene_census.py plays it, then
# A every 45 frames for the lines.
PREFIX = (
    "uOv000_TickMenuLoop 60+A 66-A 260+A 266-A 460+A 466-A 610+LEFT 616-LEFT 670+A 676-A s11 400+START 410-START s2 "
)
PRESSES = 800
DAY = 7  # a new game's day whose event's first scene is written over (KHDAYS_TEST_SCENE)


def walk() -> str:
    return PREFIX + " ".join(f"{200 + 45 * i}+A {204 + 45 * i}-A" for i in range(PRESSES))


# Two screens: on one screen a mod's new game asks a further question the walk does not answer (newgame.c). KH2's
# maps on: off by default (hud_settings.c), so without it every cutscene shows Days's own room
SETTINGS = """[video]
movies = ds
internal_resolution = {scale}
picture_pace = ds
screens = two

[enhancements]
kh2_maps = {kh2_maps}
"""


def scene_env(key: str) -> dict[str, str]:
    """What plays scene `key`: its archive's slot, and for a world's scene that world's archive in slot 5."""
    m = re.fullmatch(r"EV_([A-Z]+)#(\d+)", key)
    if m is None:
        raise SystemExit(f"event_lab: {key}: a scene is EV_<world>#<entry>, as `list` names them")
    world, entry = m.groups()
    env = {"KHDAYS_TEST_DAY": str(DAY), "KHDAYS_LAB_SCENE": key}
    if world == "S":
        env["KHDAYS_TEST_SCENE"] = f"4:{entry}"
    else:
        env["KHDAYS_TEST_SCENE"] = f"5:{entry}"
        env["KHDAYS_LAB_WORLD"] = world
    return env


def run_scene(
    key: str,
    out: Path,
    capture: str = "",
    mods: Path = MODS,
    scale: int = 4,
    window: bool = False,
    run_to: int = 0,
    end_at: int = 0,
    timeout: int = 900,
    extra: dict[str, str] | None = None,
    exe: Path = EXE,
    kh2_maps: bool = True,
    keep_log: bool = False,
) -> dict:
    out.mkdir(parents=True, exist_ok=True)
    (out / "result.json").unlink(missing_ok=True)
    settings = out / "settings.ini"
    # a run nobody watches is heard by nobody either: muted unless it has a window
    settings.write_text(
        SETTINGS.format(scale=scale, kh2_maps="on" if kh2_maps else "off")
        + ("" if window else "\n[sound]\nvolume = 0\n"),
        encoding="utf-8",
    )
    work = regress.make_workdir(None, mods=mods, settings=settings, data=ROOT / "data")
    env = dict(os.environ)
    env.update(scene_env(key))
    env.update(
        {
            "KHDAYS_LAB": "1",
            "KHDAYS_LAB_OUT": str(out),
            "KHDAYS_LAB_TIMEOUT": str(timeout),
            "KHDAYS_INPUT": walk(),
            # the walk's anchors are found by name: in the debug database beside this executable, whatever was built since
            "_NT_SYMBOL_PATH": str(Path(exe).parent),
        }
    )
    if capture:
        env["KHDAYS_LAB_CAPTURE"] = capture
    if run_to:
        env["KHDAYS_LAB_RUN_TO"] = str(run_to)
    if end_at:
        env["KHDAYS_LAB_END_AT"] = str(end_at)
    if keep_log:
        env["KHDAYS_LOG"] = "1"  # (the session log, saves/logs/session-*.log, kept as out/session.log)
    if not window:
        env["KHDAYS_LAB_TURBO"] = "1"
        env["KHDAYS_LAB_HIDDEN"] = "1"
    env.update(extra or {})
    started = time.monotonic()
    log = out / "run.log"
    try:
        with log.open("wb") as f:
            p = subprocess.run([str(exe)], cwd=work, env=env, stdout=f, stderr=subprocess.STDOUT, timeout=timeout + 60)
        code = p.returncode
    except subprocess.TimeoutExpired:
        code = -1
    finally:
        if keep_log:
            for found in sorted(Path(work).rglob("session-*.log"))[-1:]:
                shutil.copy(found, out / "session.log")
        regress.remove_workdir(work)
    result_path = out / "result.json"
    result = (
        json.loads(result_path.read_text(encoding="utf-8")) if result_path.exists() else {"why": "no result: a crash?"}
    )
    result.update({"exit": code, "wall_seconds": round(time.monotonic() - started, 1), "scene": key})
    result["pictures"] = len(list(out.glob("f*_own.png")))
    result_path.write_text(json.dumps(result, indent=1), encoding="utf-8")
    return result


def scene_summary(result: dict) -> dict:
    """What a sweep keeps of a run."""
    kept = ("scene", "code", "why", "exit", "scene_frames", "pictures")
    return {name: result.get(name) for name in kept} | {"seconds": result.get("wall_seconds")}


def contact_sheet(out: Path, columns: int = 6, width: int = 256) -> Path | None:
    from PIL import Image, ImageDraw

    shots = sorted(out.glob("f*_own.png"))
    if not shots:
        return None
    height = width * 3 // 4
    rows = (len(shots) + columns - 1) // columns
    sheet = Image.new("RGB", (columns * width, rows * height))
    for i, shot in enumerate(shots):
        with Image.open(shot) as im:
            thumb = im.convert("RGB").resize((width, height))
        ImageDraw.Draw(thumb).text((4, 2), shot.stem.split("_")[0], fill=(255, 255, 0))
        sheet.paste(thumb, ((i % columns) * width, (i // columns) * height))
    path = out / "sheet_own.jpg"
    sheet.save(path, quality=80)
    return path


def _hash_files(paths: list[Path]) -> str:
    h = hashlib.sha256()
    for path in sorted(paths):
        h.update(path.name.encode())
        h.update(path.read_bytes())
    return h.hexdigest()[:16]


@functools.cache
def run_identity(mods: Path, capture: str) -> str:
    """What a sweep's result depends on: the executable, the mods' settings, the manifest, what it captured."""
    settings = _hash_files(list((mods / "HD PACK" / "graphics").rglob("*.txt")))
    return " ".join([_hash_files([EXE]), settings, _hash_files([MANIFEST]), capture])


def sweep_one(key: str, root: Path, mods: Path, capture: str, timeout: int) -> dict:
    out = root / key.replace("#", "_")
    summary_path = out / "summary.json"
    # resumable, but only for the same build, settings and capture: a stale pass proves nothing
    identity = run_identity(mods, capture)
    if summary_path.exists():
        done = json.loads(summary_path.read_text(encoding="utf-8"))
        if done.get("identity") == identity:
            return done
    if out.exists():
        shutil.rmtree(out)
    try:
        result = run_scene(key, out, capture=capture, mods=mods, scale=2, timeout=timeout)
    except Exception as e:  # noqa: BLE001 - a failed run is a line of the report, not the end of the sweep
        out.mkdir(parents=True, exist_ok=True)
        result = {"scene": key, "why": f"the runner failed: {e}", "exit": -2}
    summary = scene_summary(result)
    summary["identity"] = identity
    contact_sheet(out)
    for shot in out.glob("f*.png"):  # the sheet keeps them; dense frames are taken again on demand
        shot.unlink()
    summary_path.write_text(json.dumps(summary, indent=1), encoding="utf-8")
    return summary


def command_sweep(args: argparse.Namespace) -> int:
    """Every scene of the manifest (or those named), a few at a time, resumable. One bad scene never stops the rest: its
    reason goes in the report."""
    from concurrent.futures import ThreadPoolExecutor, as_completed

    manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    keys = args.scenes or list(manifest["scenes"])
    if args.limit:
        keys = keys[: args.limit]
    done = 0
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        jobs = {pool.submit(sweep_one, k, args.root, args.mods, args.capture, args.timeout): k for k in keys}
        for job in as_completed(jobs):
            done += 1
            s = job.result()
            print(
                f"[{done}/{len(keys)}] {s['scene']}: code {s['code']}, {s['scene_frames']} frames, {s['seconds']} s",
                flush=True,
            )
    return 0


def command_report(args: argparse.Namespace) -> int:
    """The coverage counts and the per-scene table, from what the sweeps left: nothing is counted that did not run."""
    manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    root = args.root
    summaries = {}
    for path in sorted(root.glob("*/summary.json")):
        s = json.loads(path.read_text(encoding="utf-8"))
        summaries[s["scene"]] = s
    failed = [key for key, s in summaries.items() if s.get("code") != 0]
    counts = {
        "scenes_discovered": len(manifest["scenes"]),
        "scenes_run": len(summaries),
        "scenes_ended_properly": len(summaries) - len(failed),
        "scenes_failed": len(failed),
        "scenes_not_run": len(set(manifest["scenes"]) - set(summaries)),
    }
    report = {"counts": counts, "failed": {k: summaries[k].get("why") for k in failed}}
    (root / "report.json").write_text(json.dumps(report, indent=1), encoding="utf-8")
    rows = []
    for key, s in sorted(summaries.items()):
        sheet = root / key.replace("#", "_") / "sheet_own.jpg"
        link = f'<a href="{sheet.relative_to(root).as_posix()}">sheet</a>' if sheet.exists() else "no sheet"
        rows.append(
            f"<tr><td>{key}</td><td>{s.get('code')}</td><td>{html.escape(str(s.get('why')))}</td>"
            f"<td>{s.get('scene_frames')}</td><td>{link}</td>"
            f'<td><code>py tools/hd/event_lab.py view "{key}"</code></td></tr>'
        )
    page = (
        "<!doctype html><meta charset=utf-8><title>Event lab report</title>"
        "<style>body{font:13px sans-serif}td,th{border:1px solid #bbb;padding:2px 5px;vertical-align:top}"
        "table{border-collapse:collapse}code{font-size:11px}</style>"
        f"<h1>Event lab</h1><pre>{json.dumps(counts, indent=1)}</pre>"
        "<table><tr><th>scene<th>code<th>why<th>frames<th>pictures<th>reproduce</tr>" + "".join(rows) + "</table>"
    )
    (root / "report.html").write_text(page, encoding="utf-8")
    print(json.dumps(counts, indent=1))
    return 0


def command_list(args: argparse.Namespace) -> int:
    manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    for key, scene in manifest["scenes"].items():
        row = (
            f"{key:10} {','.join(scene['models']):28} stage {','.join(scene['stage']):16} clips {len(scene['clips']):3}"
        )
        if args.model and args.model not in scene["models"]:
            continue
        if (
            args.search
            and args.search.lower() not in (row + " ".join(scene["clips"]) + " ".join(scene["props"])).lower()
        ):
            continue
        print(row)
    return 0


def command_run(args: argparse.Namespace) -> int:
    result = run_scene(
        args.scene,
        args.out,
        capture=args.capture,
        scale=args.scale,
        run_to=args.run_to,
        end_at=args.end_at,
        timeout=args.timeout,
        mods=args.mods,
        kh2_maps=not args.days_rooms,
    )
    print(json.dumps(result, indent=1))
    return 0 if result.get("code") == 0 else 1


def command_view(args: argparse.Namespace) -> int:
    """A window on one scene: replay (R, or the end of a looped range) starts the game afresh up to the frame asked."""
    while True:
        extra = {"KHDAYS_LAB_INTERACTIVE": "1", "KHDAYS_LAB_TURBO": "1"}
        if args.at:
            extra["KHDAYS_LAB_PAUSED"] = "1"
        if args.loop:
            extra["KHDAYS_LAB_LOOP"] = args.loop
        at = args.at or (int(args.loop.split(":")[0]) if args.loop else 0)
        result = run_scene(
            args.scene,
            args.out,
            scale=args.scale,
            run_to=at,
            window=True,
            timeout=86400,
            extra=extra,
            mods=args.mods,
        )
        if result.get("code") != 10:
            print(json.dumps(result, indent=1))
            return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = ap.add_subparsers(dest="command", required=True)
    p = sub.add_parser("list")
    p.add_argument("--search")
    p.add_argument("--model")
    p.set_defaults(run=command_list)
    p = sub.add_parser("run")
    p.add_argument("scene")
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--capture", default="0:999999:30")
    p.add_argument("--scale", type=int, default=4)
    p.add_argument("--run-to", type=int, default=0)
    p.add_argument("--end-at", type=int, default=0)
    p.add_argument("--timeout", type=int, default=900)
    p.add_argument("--mods", type=Path, default=MODS)
    p.add_argument("--days-rooms", action="store_true", help="KH2's maps off: Days's own rooms, to compare with")
    p.set_defaults(run=command_run)
    p = sub.add_parser("sweep")
    p.add_argument("scenes", nargs="*")
    p.add_argument("--root", type=Path, default=LAB / "sweep" / "installed")
    p.add_argument("--mods", type=Path, default=MODS)
    p.add_argument("--capture", default="0:999999:120")
    p.add_argument("--jobs", type=int, default=4)
    p.add_argument("--timeout", type=int, default=240)
    p.add_argument("--limit", type=int, default=0)
    p.set_defaults(run=command_sweep)
    p = sub.add_parser("report")
    p.add_argument("--root", type=Path, default=LAB / "sweep" / "installed")
    p.set_defaults(run=command_report)
    p = sub.add_parser("view")
    p.add_argument("scene")
    p.add_argument("--out", type=Path, default=LAB / "view")
    p.add_argument("--at", type=int, default=0)
    p.add_argument("--loop")
    p.add_argument("--scale", type=int, default=4)
    p.add_argument("--mods", type=Path, default=MODS)
    p.set_defaults(run=command_view)
    args = ap.parse_args()
    return args.run(args)


if __name__ == "__main__":
    sys.exit(main())
