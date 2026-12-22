#!/usr/bin/env python3
"""The event lab's runner: plays event scenes in the production runtime, in their own maps, on a virtual clock, and
captures what the graphics card draws. docs/EVENT_LAB.md has the whole of it.

  python tools/hd/event_lab.py list [--search TEXT] [--model e_rox_hb]
  python tools/hd/event_lab.py run EV_TT#1 --out DIR [--capture 0:99999:30] [--views own;side=root:90:5:2.2]
  python tools/hd/event_lab.py view EV_TT#1 [--at FRAME] [--loop FROM:TO]      # a window, its keys in the docs
  python tools/hd/event_lab.py variants [--install]                            # baseline, native, solution mods
  python tools/hd/event_lab.py sweep [SCENE...] [--variant solution] [--jobs 4] # resumable, every scene by default
  python tools/hd/event_lab.py isolated [--all]                                # clips no scene reached, in a harness
  python tools/hd/event_lab.py report [--variant solution]                     # coverage counts and the HTML table

A run is a fresh game in a temporary folder, so it never touches the player's saves. It ends with its result in
OUT/result.json: code 0 the scene ended, 3 no picture from the graphics card, 4 out of time, 5 the scene could not be
loaded; anything else, or none, is a crash. Seeking is replay: a run always plays from the game's start.
"""

from __future__ import annotations

import argparse
import hashlib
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
LAB = Path(os.environ.get("KHDAYS_LAB_HOME", r"C:\dev\khdays-event-lab"))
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
    views: str = "own",
    mods: Path = MODS,
    scale: int = 4,
    window: bool = False,
    run_to: int = 0,
    end_at: int = 0,
    layers: int = 0,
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
            "KHDAYS_LAB_VIEWS": views,
            "KHDAYS_LAB_TIMEOUT": str(timeout),
            "KHDAYS_LAB_LAYERS": str(layers),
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
    result["pictures"] = len(list(out.glob("f*_*.png")))
    result_path.write_text(json.dumps(result, indent=1), encoding="utf-8")
    return result


# The settings each variant draws the event models with: `baseline` the settings as first found installed (scale, place,
# spine, leg hide), `native` the repository's without the interaction file (native size, nothing corrected), `solution`
# the repository's whole. Only the event models' text files differ.
EVENT_FOLDERS = {"0C.z": "e_rox_hb", "47.z": "e_roh_hb", "07.z": "e_axe_hb", "50.z": "r_axe_hb"}
TREE = ROOT / "tools" / "hd" / "kh2_models" / "graphics" / "mi" / "ch"
KINDS = ("bones", "motions", "secondary", "interaction")


def junction(link: Path, target: Path) -> None:
    subprocess.run(["cmd", "/c", "mklink", "/J", str(link), str(target.resolve())], check=True, capture_output=True)


def clear_tree(path: Path) -> None:
    """A variant's folder removed: its junctions alone, never what they point to."""
    if not path.exists():
        return
    for one in path.iterdir():
        if regress._is_link(one):
            os.rmdir(one)
        elif one.is_dir():
            clear_tree(one)
        else:
            one.unlink()
    path.rmdir()


def make_variant(name: str) -> Path:
    """LAB/mods/<name>: the installed mod by junctions, but for the event models' folders, whose big files are hard
    links and whose text files are the variant's."""
    root = LAB / "mods" / name
    clear_tree(root)
    pack = root / "HD PACK"
    pack.mkdir(parents=True)
    real = MODS / "HD PACK"
    for one in real.iterdir():
        if one.name != "graphics":
            junction(pack / one.name, one) if one.is_dir() else shutil.copy2(one, pack / one.name)
    (pack / "graphics").mkdir()
    for one in (real / "graphics").iterdir():
        if one.name != "mi":
            junction(pack / "graphics" / one.name, one) if one.is_dir() else None
    (pack / "graphics" / "mi").mkdir()
    for one in (real / "graphics" / "mi").iterdir():
        if one.name != "ch":
            junction(pack / "graphics" / "mi" / one.name, one) if one.is_dir() else None
    (pack / "graphics" / "mi" / "ch").mkdir()
    for folder in (real / "graphics" / "mi" / "ch").iterdir():
        model = EVENT_FOLDERS.get(folder.name)
        to = pack / "graphics" / "mi" / "ch" / folder.name
        if model is None:
            junction(to, folder)
            continue
        (to / "mdl").mkdir(parents=True)
        for item in (folder / "mdl").iterdir():
            if item.is_dir():
                junction(to / "mdl" / item.name, item)
            elif not item.name.startswith(f"{model}.") or item.suffix != ".txt":
                os.link(item, to / "mdl" / item.name)
        settings = (
            LAB / "settings" / "baseline" / folder.name / "mdl" if name == "baseline" else TREE / folder.name / "mdl"
        )
        for kind in KINDS:
            source = settings / f"{model}.{kind}.txt"
            if source.is_file() and not (kind == "interaction" and name != "solution"):
                shutil.copy2(source, to / "mdl" / source.name)
    return root


def install_settings() -> None:
    """The repository's event settings into the installed mod, what they replace kept beside the lab's baseline."""
    stamp = time.strftime("%Y%m%d_%H%M%S")
    for folder, model in EVENT_FOLDERS.items():
        place = MODS / "HD PACK" / "graphics" / "mi" / "ch" / folder / "mdl"
        backup = LAB / "settings" / "backups" / stamp / folder
        backup.mkdir(parents=True, exist_ok=True)
        for kind in KINDS:
            old = place / f"{model}.{kind}.txt"
            if old.is_file():
                shutil.copy2(old, backup / old.name)
            new = TREE / folder / "mdl" / old.name
            if new.is_file():
                shutil.copy2(new, old)
    print(f"installed; the settings before kept in {LAB / 'settings' / 'backups' / stamp}")


def command_variants(args: argparse.Namespace) -> int:
    for name in ("baseline", "native", "solution"):
        print(make_variant(name))
    if args.install:
        install_settings()
    return 0


def scene_summary(out: Path, result: dict) -> dict:
    """What a run measured, worst values and their frames kept beside the averages. Units: cm, cm/frame, microseconds."""
    rows = []
    path = out / "metrics.jsonl"
    if path.exists():
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            try:
                rows.append(json.loads(line))
            except json.JSONDecodeError:
                pass  # a run cut off mid-line: its other frames still count
    models: dict[str, dict] = {}
    finals = [r for r in rows if r.get("final")]
    rows = [r for r in rows if not r.get("final")]
    for r in rows:
        m = models.setdefault(
            r["model"].rsplit("/", 1)[-1],
            {
                "frames": 0,
                "clips": set(),
                "scales": set(),
                "worst_drift": 0.0,
                "worst_residual": 0.0,
                "worst_residual_at": -1,
                "limit_frames": 0,
                "pelvis_most": 0.0,
                "pelvis_step_most": 0.0,
                "pelvis_step_at": -1,
                "contact_frames": {},
                "us": [],
                "last_pelvis": None,
            },
        )
        m["frames"] += 1
        m["clips"].add(r["clip"])
        m["scales"].add(r["scale"])
        m["worst_drift"] = max(m["worst_drift"], r["drift"])
        if r["worst"] > m["worst_residual"]:
            m["worst_residual"], m["worst_residual_at"] = r["worst"], r["t"]
        m["limit_frames"] += 1 if r["limit"] else 0
        m["pelvis_most"] = max(m["pelvis_most"], sum(v * v for v in r["pelvis"]) ** 0.5)
        if r.get("cut"):
            m["cuts"] = m.get("cuts", 0) + 1
        elif m["last_pelvis"] is not None:  # a cut owes no continuity
            step = sum((a - b) ** 2 for a, b in zip(r["pelvis"], m["last_pelvis"])) ** 0.5
            if step > m["pelvis_step_most"]:
                m["pelvis_step_most"], m["pelvis_step_at"] = step, r["t"]
        m["last_pelvis"] = r["pelvis"]
        m["us"].append(r["us"])
        for e, c in r["contacts"].items():
            if c["w"] > 0.5:
                key = f"{e}:{c['k']}"
                m["contact_frames"][key] = m["contact_frames"].get(key, 0) + 1
    # the final skin against the surface under it: what stands below it, what hangs far above it, and the hand stage's push
    for r in finals:
        m = models.get(r["model"].rsplit("/", 1)[-1])
        if m is None:
            continue
        for key, source in (("gap_l", "src_l"), ("gap_r", "src_r")):
            value = r[key]
            if value >= 999.0:
                continue
            # the source's own foot through the same surface is authored: counted apart, never as a sink
            if r.get(source, 0.0) < -1.0:
                m["sole_source_through_frames"] = m.get("sole_source_through_frames", 0) + (1 if value < -1.0 else 0)
                continue
            if value < m.get("worst_sole_gap", 1e9):
                m["worst_sole_gap"], m["worst_sole_gap_at"] = value, r["t"]
            m["sole_below_frames"] = m.get("sole_below_frames", 0) + (1 if value < -1.0 else 0)
        # a seat is measured while it is one
        if r.get("seated", 0.0) > 0.5 and r["gap_seat"] < 999.0:
            if r["gap_seat"] < m.get("worst_seat_gap", 1e9):
                m["worst_seat_gap"], m["worst_seat_gap_at"] = r["gap_seat"], r["t"]
            m["seat_below_frames"] = m.get("seat_below_frames", 0) + (1 if r["gap_seat"] < -1.0 else 0)
            m["seated_frames"] = m.get("seated_frames", 0) + 1
        for side in ("push_l", "push_r"):
            if r[side] > m.get("worst_hand_push", 0.0):
                m["worst_hand_push"], m["worst_hand_push_at"] = r[side], r["t"]
    for m in models.values():
        us = sorted(m.pop("us"))
        m.pop("last_pelvis")
        m["clips"] = sorted(c for c in m["clips"] if c)
        m["scales"] = sorted(m["scales"])
        m["us_p50"] = us[len(us) // 2] if us else 0
        m["us_p99"] = us[min(len(us) - 1, len(us) * 99 // 100)] if us else 0
    return {
        "scene": result.get("scene"),
        "code": result.get("code"),
        "why": result.get("why"),
        "exit": result.get("exit"),
        "scene_frames": result.get("scene_frames"),
        "seconds": result.get("wall_seconds"),
        "pictures": result.get("pictures"),
        "models": models,
    }


def contact_sheet(out: Path, view: str, columns: int = 6, width: int = 256) -> Path | None:
    from PIL import Image, ImageDraw

    shots = sorted(out.glob(f"f*_{view}.png"))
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
    path = out / f"sheet_{view}.jpg"
    sheet.save(path, quality=80)
    return path


def _hash_files(paths: list[Path]) -> str:
    h = hashlib.sha256()
    for path in sorted(paths):
        h.update(path.name.encode())
        h.update(path.read_bytes())
    return h.hexdigest()[:16]


def variant_mods(variant: str) -> Path:
    """The mod folder a variant runs with: `installed` is the port's own, as the player has it."""
    return MODS if variant == "installed" else LAB / "mods" / variant


def run_identity(variant: str, capture: str, views: str) -> dict:
    """What a sweep's result depends on: the executable, the variant's event settings, the manifest, what it captured."""
    settings = [
        p
        for folder in EVENT_FOLDERS
        for p in (variant_mods(variant) / "HD PACK" / "graphics" / "mi" / "ch" / folder / "mdl").glob("*.txt")
    ]
    return {
        "exe": _hash_files([EXE]),
        "settings": _hash_files(settings),
        "manifest": _hash_files([MANIFEST]),
        "capture": capture,
        "views": views,
    }


def sweep_one(key: str, root: Path, variant: str, capture: str, views: str, timeout: int) -> dict:
    out = root / variant / key.replace("#", "_")
    summary_path = out / "summary.json"
    # resumable, but only for the same build, settings and capture: a stale pass proves nothing
    identity = run_identity(variant, capture, views)
    if summary_path.exists():
        done = json.loads(summary_path.read_text(encoding="utf-8"))
        if done.get("identity") == identity:
            return done
    if out.exists():
        shutil.rmtree(out)
    mods = variant_mods(variant)
    try:
        result = run_scene(key, out, capture=capture, views=views, mods=mods, scale=2, timeout=timeout)
    except Exception as e:  # noqa: BLE001 - a failed run is a line of the report, not the end of the sweep
        result = {"scene": key, "why": f"the runner failed: {e}", "exit": -2}
    summary = scene_summary(out, result)
    summary["identity"] = identity
    for view in views.split(";"):
        contact_sheet(out, view.split("=")[0])
    for shot in out.glob("f*.png"):  # the sheet keeps them; dense frames are taken again on demand
        shot.unlink()
    (out / "metrics.jsonl").unlink(missing_ok=True) if variant != "solution" else None
    summary_path.write_text(json.dumps(summary, indent=1), encoding="utf-8")
    return summary


def command_sweep(args: argparse.Namespace) -> int:
    """Every scene of the manifest (or those named) in one variant, a few at a time, resumable. One bad scene never stops
    the rest: its reason goes in the report."""
    from concurrent.futures import ThreadPoolExecutor, as_completed

    manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    keys = args.scenes or list(manifest["scenes"])
    if args.limit:
        keys = keys[: args.limit]
    done = 0
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        jobs = {
            pool.submit(sweep_one, k, args.root, args.variant, args.capture, args.views, args.timeout): k for k in keys
        }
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
    reviewed = (
        json.loads((root / "reviewed.json").read_text(encoding="utf-8")) if (root / "reviewed.json").exists() else {}
    )
    summaries = {}
    for path in sorted((root / args.variant).glob("*/summary.json")):
        s = json.loads(path.read_text(encoding="utf-8"))
        summaries[s["scene"]] = s
    seen_clips: dict[str, set] = {}
    failed, passed = [], []
    for key, s in summaries.items():
        (passed if s.get("code") == 0 else failed).append(key)
        for model, m in s["models"].items():
            for clip in m["clips"]:
                seen_clips.setdefault(clip, set()).add(key)
    universe = manifest["clips"]
    names = {c["name"] for c in universe.values()}
    simulated = {c for c in seen_clips if c in names}
    captured = {c for c in simulated if any(summaries[k].get("pictures") for k in seen_clips[c])}
    scene_reviewed = [k for k in reviewed.get("scenes", []) if k in summaries]
    counts = {
        "scenes_discovered": len(manifest["scenes"]),
        "scenes_run": len(summaries),
        "scenes_ended_properly": len(passed),
        "scenes_failed": len(failed),
        "scenes_not_run": len(manifest["scenes"]) - len(summaries),
        "scenes_visually_reviewed": len(scene_reviewed),
        "clips_discovered": len(universe),
        "clips_simulated": len(simulated),
        "clips_gpu_captured": len(captured),
        "clips_not_reached": sorted(names - simulated),
    }
    worst = sorted(
        (
            (m["worst_residual"], key, model, m["worst_residual_at"])
            for key, s in summaries.items()
            for model, m in s["models"].items()
        ),
        reverse=True,
    )[:40]
    steps = sorted(
        (
            (m["pelvis_step_most"], key, model, m["pelvis_step_at"])
            for key, s in summaries.items()
            for model, m in s["models"].items()
        ),
        reverse=True,
    )[:40]
    drift = max((m["worst_drift"] for s in summaries.values() for m in s["models"].values()), default=0.0)
    us99 = max((m["us_p99"] for s in summaries.values() for m in s["models"].values()), default=0)
    report = {
        "variant": args.variant,
        "counts": counts,
        "worst_length_drift_cm": drift,
        "worst_us_p99": us99,
        "failed": {k: summaries[k].get("why") for k in failed},
        "worst_residuals": worst,
        "worst_pelvis_steps": steps,
    }
    (root / f"report_{args.variant}.json").write_text(json.dumps(report, indent=1), encoding="utf-8")
    rows = []
    for key, s in sorted(summaries.items()):
        sheet = root / args.variant / key.replace("#", "_") / "sheet_own.jpg"
        models = "; ".join(
            f"{model}: {m['frames']}f, res {m['worst_residual']:.1f}@{m['worst_residual_at']}, "
            f"step {m['pelvis_step_most']:.1f}@{m['pelvis_step_at']}, limit {m['limit_frames']}f, "
            f"scale {m['scales']}, {','.join(sorted(m['contact_frames']))}"
            for model, m in s["models"].items()
        )
        link = f'<a href="{sheet.relative_to(root).as_posix()}">sheet</a>' if sheet.exists() else "no sheet"
        again = f"py tools/hd/event_lab.py view {key} --mods {LAB / 'mods' / args.variant}"
        rows.append(
            f"<tr><td>{key}</td><td>{s.get('code')}</td><td>{s.get('why')}</td><td>{s.get('scene_frames')}</td>"
            f"<td>{link}</td><td>{models}</td><td><code>{again}</code></td></tr>"
        )
    html = (
        "<!doctype html><meta charset=utf-8><title>Event lab report</title>"
        "<style>body{font:13px sans-serif}td,th{border:1px solid #bbb;padding:2px 5px;vertical-align:top}"
        "table{border-collapse:collapse}code{font-size:11px}</style>"
        f"<h1>Event lab: {args.variant}</h1><pre>{json.dumps(counts, indent=1)}</pre>"
        f"<p>Worst bone length change {drift:.4f} cm. Worst solver p99 {us99} microseconds per tick.</p>"
        "<p>A scene counts as visually reviewed only if it is listed in reviewed.json, which is written by hand after "
        "looking at its pictures.</p>"
        "<table><tr><th>scene<th>code<th>why<th>frames<th>pictures<th>per model<th>reproduce</tr>"
        + "".join(rows)
        + "</table>"
    )
    (root / f"report_{args.variant}.html").write_text(html, encoding="utf-8")
    print(json.dumps(counts, indent=1))
    print(f"worst drift {drift:.4f} cm, worst p99 {us99} us")
    return 0


def harnesses(manifest: dict) -> dict[str, tuple[str, int]]:
    """Per motion archive: the scene and entity to play an unused clip in: a real room, marked as a harness in the report.
    The character alone if a scene has it so (Axel is never alone), then the scene starting most of its motions."""
    best: dict[str, tuple[tuple[int, int], str, int]] = {}
    counts: dict[str, int] = {}
    for inst in manifest["instances"]:
        counts[inst["scene"]] = counts.get(inst["scene"], 0) + 1
    for inst in manifest["instances"]:
        clip = manifest["clips"].get(inst["clip"])
        if clip is None or clip["entry"] < 0:
            continue
        entity = int(inst["id"].split("@")[1].split(":")[0])
        scene = manifest["scenes"][inst["scene"]]
        alone = len(scene["models"]) == 1 and not scene["others"]
        rank = (1 if alone else 0, counts[inst["scene"]])
        if clip["archive"] not in best or rank > best[clip["archive"]][0]:
            best[clip["archive"]] = (rank, inst["scene"], entity)
    return {archive: (scene, entity) for archive, (_, scene, entity) in best.items()}


def command_isolated(args: argparse.Namespace) -> int:
    """Every clip of the manifest no sweep reached, played alone in a harness scene. What cannot be played so is reported
    as blocked, with its reason: never counted as run."""
    manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    seen = set()
    for path in (args.root / args.variant).glob("*/summary.json"):
        for model in json.loads(path.read_text(encoding="utf-8"))["models"].values():
            seen.update(model["clips"])
    where = harnesses(manifest)
    results: dict[str, dict] = {}
    out_root = args.root / f"isolated_{args.variant}"
    for cid, clip in manifest["clips"].items():
        if clip["name"] in seen and not args.all:
            continue
        extra = {}
        if clip["entry"] < 0:
            # a model's own animation: on its character's harness, the model swapped in where no scene has it
            own_archive = {
                "mi/ch/0C.z": "mi/mo/ro.p2",
                "mi/ch/47.z": "mi/mo/ro.p2",
                "mi/ch/07.z": "mi/mo/ax.p2",
                "mi/ch/50.z": "mi/mo/ax.p2",
            }
            harness = own_archive.get(clip["archive"])
            if harness not in where:
                results[cid] = {"status": "blocked", "why": "no harness scene for its character"}
                continue
            scene, entity = where[harness]
            extra["KHDAYS_LAB_CLIP"] = f"{entity}:{clip['index']}:own"
            base = {"mi/ch/50.z": "mi/ch/07.z", "mi/ch/47.z": "mi/ch/0C.z"}.get(clip["archive"])
            if base is not None:
                extra["KHDAYS_LAB_SWAP"] = f"{base}={clip['archive']}"
        elif clip["archive"] not in where:
            results[cid] = {"status": "blocked", "why": "no harness scene uses its archive"}
            continue
        else:
            scene, entity = where[clip["archive"]]
            extra["KHDAYS_LAB_CLIP"] = f"{entity}:{clip['entry']}"
        out = out_root / cid.replace("/", "_").replace("#", "_")
        summary_path = out / "summary.json"
        if summary_path.exists():
            results[cid] = json.loads(summary_path.read_text(encoding="utf-8"))
            continue
        result = run_scene(
            scene,
            out,
            capture="0:999999:60",
            views="own;side=root:60:12:2.6",
            mods=LAB / "mods" / args.variant,
            scale=2,
            timeout=args.timeout,
            extra=extra,
        )
        summary = scene_summary(out, result)
        played = any(clip["name"] in m["clips"] for m in summary["models"].values())
        contact_sheet(out, "own")
        for shot in out.glob("f*.png"):
            shot.unlink()
        row = {
            "status": "played" if played else "failed",
            "why": None if played else f"{clip['name']} never showed in the metrics: {result.get('why')}",
            "harness": scene,
            "entity": entity,
            "summary": summary,
        }
        summary_path.write_text(json.dumps(row, indent=1), encoding="utf-8")
        results[cid] = row
        print(cid, row["status"], row["why"] or "", flush=True)
    (args.root / f"isolated_{args.variant}.json").write_text(json.dumps(results, indent=1), encoding="utf-8")
    counts: dict[str, int] = {}
    for row in results.values():
        counts[row["status"]] = counts.get(row["status"], 0) + 1
    print(counts)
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
        views=args.views,
        scale=args.scale,
        run_to=args.run_to,
        end_at=args.end_at,
        layers=int(args.layers, 0),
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
            views=args.views,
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
    p = sub.add_parser("variants")
    p.add_argument("--install", action="store_true", help="also put the repository's settings in the installed mod")
    p.set_defaults(run=command_variants)
    p = sub.add_parser("run")
    p.add_argument("scene")
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--capture", default="0:999999:30")
    p.add_argument("--views", default="own")
    p.add_argument("--scale", type=int, default=4)
    p.add_argument("--run-to", type=int, default=0)
    p.add_argument("--end-at", type=int, default=0)
    p.add_argument("--layers", default="0")
    p.add_argument("--timeout", type=int, default=900)
    p.add_argument("--mods", type=Path, default=MODS)
    p.add_argument("--days-rooms", action="store_true", help="KH2's maps off: Days's own rooms, to compare with")
    p.set_defaults(run=command_run)
    p = sub.add_parser("sweep")
    p.add_argument("scenes", nargs="*")
    p.add_argument("--root", type=Path, default=LAB / "sweep")
    p.add_argument("--variant", default="solution")
    p.add_argument("--capture", default="0:999999:120")
    p.add_argument("--views", default="own;side=root:60:12:2.6")
    p.add_argument("--jobs", type=int, default=4)
    p.add_argument("--timeout", type=int, default=240)
    p.add_argument("--limit", type=int, default=0)
    p.set_defaults(run=command_sweep)
    p = sub.add_parser("isolated")
    p.add_argument("--root", type=Path, default=LAB / "sweep")
    p.add_argument("--variant", default="solution")
    p.add_argument("--timeout", type=int, default=240)
    p.add_argument("--all", action="store_true", help="every clip, not only those no scene reached")
    p.set_defaults(run=command_isolated)
    p = sub.add_parser("report")
    p.add_argument("--root", type=Path, default=LAB / "sweep")
    p.add_argument("--variant", default="solution")
    p.set_defaults(run=command_report)
    p = sub.add_parser("view")
    p.add_argument("scene")
    p.add_argument("--out", type=Path, default=LAB / "view")
    p.add_argument("--at", type=int, default=0)
    p.add_argument("--loop")
    p.add_argument("--views", default="own;orbit=root:30:10:2.2")
    p.add_argument("--scale", type=int, default=4)
    p.add_argument("--mods", type=Path, default=MODS)
    p.set_defaults(run=command_view)
    args = ap.parse_args()
    return args.run(args)


if __name__ == "__main__":
    sys.exit(main())
