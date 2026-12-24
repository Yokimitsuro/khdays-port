#!/usr/bin/env python3
"""The event models, clips and scenes of chosen characters, from the game's own data: a machine-readable manifest
with stable IDs for the event lab (tools/hd/event_lab.py, docs/EVENT_LAB.md). Nothing is assumed about counts: the
clips are enumerated from the motion archives and the model archives, the scenes from every event archive's scripts.

  python tools/hd/event_manifest.py OUT.json [--nitrofs data/extracted/<hash>/nitrofs] [--character rox,axe]

Stable IDs: a clip is `<archive>#<entry>/<name>` (`mi/mo/ro.p2#17/e_rox_910a`), a scene `EV_TT#12`, a scene instance
`<scene>@<entity>:<command offset>`. Script layout: ds_scripts.py. Commands read here, from
external/khdays-decomp/src/overlays/field/ov023_event_script (data_ov023_0208a384, in pairs per sub-op):

  0.27 <entity> <path>                 the entity's resource (Game_Action..., a model or object archive)
  1.10 <entity> <track> <a> <b> <e>    Ov023_Cmd_PlayNamedMotionOrNode
  1.27 <entity> <track> <a> <b> <e>    Ov023_Cmd_StartNamedMotion
                                       (Ov023_ResolveSpeakerOperands: of a and b one may be the motion archive's path,
                                       the other the entry; neither: b is the entry of the model's own animations)
  1.39 <entity> <node name> ...        Ov023_CmdAttachWeapons
  1.19 ...                             Ov023_CmdMoveCamera
"""

from __future__ import annotations

import argparse
import hashlib
import json
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tools" / "mods"))
import ds_scripts as ds  # noqa: E402
import nitro3d as n3  # noqa: E402

# Each character's whole motion archive belongs to its clip universe, whatever a clip is named (ro.p2 also holds
# 013rox_st_*, 050rox_* and b_ro_E000).
CHARACTER_ARCHIVES = {"rox": "mi/mo/ro.p2", "roh": "mi/mo/ro.p2", "axe": "mi/mo/ax.p2"}
# The world's letters in a scene's archive -> the slot it is loaded by. EV_S is the shared archive (slot 4); each
# world's own is slot 5 of a mission of that world (Ov023_LoadScripts); EV_DP is Dual Pack's, a secondary script.
SHARED = "S"
MOTION_OPS = {(1, 10), (1, 27)}
RESOURCE_OP = (0, 27)
WEAPONS_OP = (1, 39)
PLAYABLE_FRAME_LIMIT = 100000


def operands_of(script: bytes, operands: bytes, pool: dict[int, str]) -> list[dict]:
    out = []
    for k in range(0, len(operands) - 7, 8):
        kind = struct.unpack_from("<h", operands, k)[0]
        value = struct.unpack_from("<i", operands, k + 4)[0]
        item: dict = {"type": kind, "value": value}
        if kind == 2 and value in pool:
            item["text"] = pool[value]
        out.append(item)
    return out


def clips_of(nitrofs: Path) -> dict:
    """Every joint animation of mi/mo and of the event models' own archives: id -> name, frames, nodes."""
    out = {}
    motion = nitrofs / "mi" / "mo"
    for path in sorted(motion.iterdir()):
        rel = f"mi/mo/{path.name}"
        data = path.read_bytes()
        if data[:2] == b"P2":
            entries = [(str(i), e) for i, e in enumerate(n3.p2_entries(data))]
        else:
            entries = [("0", n3.unpacked(data))]
        for entry, blob in entries:
            for index, an in enumerate(n3.animations(blob)):
                cid = f"{rel}#{entry}/{an.name}"
                out[cid] = {
                    "archive": rel,
                    "entry": int(entry),
                    "index": index,
                    "name": an.name,
                    "frames": an.frames,
                    "nodes": len(an.nodes),
                }
    return out


def models_of(nitrofs: Path) -> dict:
    """Each model archive of mi/ch: its model's name and nodes, and its own animations."""
    out = {}
    for path in sorted((nitrofs / "mi" / "ch").iterdir()):
        rel = f"mi/ch/{path.name}"
        blob = n3.unpacked(path.read_bytes())
        names, own = [], []
        at = blob.find(b"BMD0")  # not listed among the package's blocks
        if at >= 0:
            names = [(name, [x["name"] for x in nodes]) for name, nodes, _ in n3.models(blob, at)]
        for at, _, magic in n3.kaph_blocks(blob):
            if magic == b"BCA0":
                own += [{"name": a.name, "frames": a.frames, "nodes": len(a.nodes)} for a in n3.parse_bca(blob, at)]
        out[rel] = {
            "model": names[0][0] if names else None,
            "nodes": names[0][1] if names else [],
            "own_clips": own,
            "sha256": hashlib.sha256(blob).hexdigest()[:16],
        }
    return out


def scenes_of(nitrofs: Path) -> dict:
    """Every event archive entry that is a script: what it loads and plays, in command order."""
    out = {}
    for archive in sorted((nitrofs / "ev").glob("EV_*.p2")):
        world = archive.stem[3:]
        for entry, data in ds.p2_entries(archive.read_bytes()):
            if len(data) < 8:
                continue
            pool_at = struct.unpack_from("<I", data, 0)[0]
            if not 4 < pool_at <= len(data):
                continue
            try:
                pool = ds.strings(data)
                commands = ds.commands(data)
            except (struct.error, ValueError):
                continue
            scene = {
                "archive": archive.name,
                "world": world,
                "entry": int(entry),
                "slot": 4 if world == SHARED else 5,
                "bytes": len(data),
                "stage": sorted({t for t in pool.values() if t.startswith("/mi/wd/")}),
                "resources": {},
                "motions": [],
                "weapons": [],
                "camera_tracks": sorted({t for t in pool.values() if t.startswith("ev/") or "ecam" in t}),
                "cameras": 0,
                "lines": 0,
                "waits": 0,
            }
            for at, op, sub, operands in commands:
                items = operands_of(data, operands, pool)
                if (op, sub) == RESOURCE_OP and len(items) >= 2 and "text" in items[1]:
                    scene["resources"][str(items[0]["value"])] = items[1]["text"]
                elif (op, sub) in MOTION_OPS and len(items) >= 4:
                    a, b = items[2], items[3]
                    archive_path = a.get("text") or b.get("text")
                    index = b["value"] if "text" in a else a["value"] if "text" in b else b["value"]
                    # register operands (not an immediate) cannot be told statically: kept, marked
                    known = (a["type"] in (1, 2)) and (b["type"] in (1, 2)) and items[0]["type"] == 1
                    scene["motions"].append(
                        {
                            "at": at,
                            "op": f"{op}.{sub}",
                            "entity": items[0]["value"],
                            "track": items[1]["value"],
                            "archive": archive_path,
                            "index": index,
                            "static": known,
                        }
                    )
                elif (op, sub) == WEAPONS_OP and len(items) >= 2:
                    scene["weapons"].append({"entity": items[0]["value"], "node": items[1].get("text")})
                elif (op, sub) == (1, 19):
                    scene["cameras"] += 1
                elif (op, sub) == ds.SKIP_TARGET:
                    pass
                for item in items:
                    if item["type"] == ds.MESSAGE:
                        scene["lines"] += 1
            out[f"{archive.stem}#{entry}"] = scene
    return out


def mission_sections(nitrofs: Path, paths: list[str]) -> dict[str, list[str]]:
    """The mission script sections naming each model archive: a model no event archive names (r_axe_hb) plays there."""
    out: dict[str, list[str]] = {p: [] for p in paths}
    for path in sorted((nitrofs / "mi" / "mi").iterdir()):
        data = path.read_bytes()
        if data[:2] != b"P2":
            continue
        for name, entry in ds.p2_entries(data):
            for p in paths:
                if p.encode() in entry:
                    out[p].append(f"mi/{path.name}/{name.removesuffix('.Z')}")
    return out


def character_table(models: dict, wanted: list[str]) -> dict:
    """The model archives of each wanted character: event (e_) and real-time (r_) models by their three letters."""
    table = {}
    for rel, m in models.items():
        name = m["model"] or ""
        for code in wanted:
            if name[2:5] == code and name[:2] in ("e_", "r_"):
                table[rel] = {"model": name, "character": code}
    return table


def resolve_clip(motion: dict, clips: dict, models: dict, model_rel: str) -> str | None:
    if motion["archive"] is None:
        own = models[model_rel]["own_clips"]
        i = motion["index"]
        return f"{model_rel}#own/{own[i]['name']}" if 0 <= i < len(own) else None
    for cid, c in clips.items():
        if c["archive"] == motion["archive"] and c["entry"] == motion["index"]:
            return cid
    return None


def build(nitrofs: Path, wanted: list[str]) -> dict:
    clips = clips_of(nitrofs)
    models = models_of(nitrofs)
    scenes = scenes_of(nitrofs)
    selected = character_table(models, wanted)
    for rel, sel in selected.items():
        for clip in models[rel]["own_clips"]:
            clips[f"{rel}#own/{clip['name']}"] = {
                "archive": rel,
                "entry": -1,
                "index": models[rel]["own_clips"].index(clip),
                "name": clip["name"],
                "frames": clip["frames"],
                "nodes": clip["nodes"],
            }
    # A clip belongs to a character when its node count fits the model and its name or archive is the character's.
    clip_uses: dict[str, list[str]] = {}
    instances = []
    unresolved = []
    model_scenes: dict[str, list[str]] = {rel: [] for rel in selected}
    for key, scene in scenes.items():
        chosen = {ent: path for ent, path in scene["resources"].items() if path in selected}
        for rel in chosen.values():
            if key not in model_scenes[rel]:
                model_scenes[rel].append(key)
        for motion in scene["motions"]:
            rel = chosen.get(str(motion["entity"]))
            if rel is None:
                continue
            iid = f"{key}@{motion['entity']}:{motion['at']}"
            if not motion["static"]:
                unresolved.append({"instance": iid, "reason": "entity or clip is a script register, not an immediate"})
                continue
            cid = resolve_clip(motion, clips, models, rel)
            if cid is None:
                unresolved.append({"instance": iid, "reason": f"no such clip: {motion['archive']} {motion['index']}"})
                continue
            clip_uses.setdefault(cid, [])
            if key not in clip_uses[cid]:
                clip_uses[cid].append(key)
            instances.append({"id": iid, "scene": key, "model": selected[rel]["model"], "clip": cid})
    # The selected characters' clip universe: their motion archive and their models' own, used or not
    universe = {}
    for rel, sel in selected.items():
        code = sel["character"]
        for cid, c in clips.items():
            if c["archive"] not in (rel, CHARACTER_ARCHIVES.get(code)) and cid not in clip_uses:
                continue
            universe[cid] = {
                **c,
                "character": code,
                "scenes": sorted(clip_uses.get(cid, [])),
                "scene_association": "referenced" if clip_uses.get(cid) else "none found statically",
            }
    # What a character's scene needs, so a runner can say why it cannot play one
    scene_rows = {}
    for key, scene in scenes.items():
        used = {e: p for e, p in scene["resources"].items() if p in selected}
        if not used:
            continue
        scene_rows[key] = {
            **{k: scene[k] for k in ("archive", "world", "entry", "slot", "stage", "cameras", "lines", "weapons")},
            "camera_tracks": scene["camera_tracks"],
            "models": sorted({selected[p]["model"] for p in used.values()}),
            "props": sorted({p for p in scene["resources"].values() if p.startswith("mi/ob/")}),
            "others": sorted({p for p in scene["resources"].values() if p.startswith("mi/ch/") and p not in selected}),
            "clips": sorted({i["clip"] for i in instances if i["scene"] == key}),
        }
    sections = mission_sections(nitrofs, list(selected))
    return {
        "version": 1,
        "nitrofs": nitrofs.parts[-2],
        "characters": wanted,
        "models": {
            rel: {
                **sel,
                "nodes": models[rel]["nodes"],
                "node_count": len(models[rel]["nodes"]),
                "own_clips": models[rel]["own_clips"],
                "sha256": models[rel]["sha256"],
                "scenes": sorted(model_scenes[rel]),
                "mission_sections": sections[rel],
            }
            for rel, sel in selected.items()
        },
        "clips": dict(sorted(universe.items())),
        "scenes": dict(sorted(scene_rows.items())),
        "instances": instances,
        "unresolved": unresolved,
        "counts": {
            "models": len(selected),
            "clips": len(universe),
            "clips_with_scene": sum(1 for c in universe.values() if c["scenes"]),
            "clips_without_scene": sum(1 for c in universe.values() if not c["scenes"]),
            "scenes": len(scene_rows),
            "instances": len(instances),
            "unresolved_instances": len(unresolved),
        },
    }


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("out", type=Path)
    ap.add_argument("--nitrofs", type=Path)
    ap.add_argument("--character", default="rox,roh,axe")
    args = ap.parse_args()
    nitrofs = args.nitrofs or next((ROOT / "data" / "extracted").glob("*/nitrofs"))
    manifest = build(nitrofs, args.character.split(","))
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(manifest, indent=1), encoding="utf-8")
    print(json.dumps(manifest["counts"], indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main())
