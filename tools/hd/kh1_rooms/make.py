"""The settings of the rooms fitted to KINGDOM HEARTS FINAL MIX's maps, made again from the player's own files
(docs/KH2_MAP_ROOMS.md, "How the meshes are made"): KH1's maps out of the HD mod, Days's rooms out of the game.

    python tools/hd/kh1_rooms/make.py <work folder> [<name> ...] [--write] [--new-light]

The names, none meaning all: Halloween Town's `town` (rooms 0 and 4: nm/), `graveyard` (5: nm5/), `yards` (1, 2, 3 and
7: nmx/) and `crater` (6 and 9: nm6/); Wonderland's `bizarre` (1, 5 and 10), `lotus` (3) and `tea` (4), in aw/;
Agrabah's `desert` (3 and 14) and `urns` (4), in al/; Neverland's `cabin` (1) and `deck` (0, 4 and 6), in pp/.
Everything read or measured on the way goes to the work folder, which must be outside the repository: it holds the
games' own meshes. The settings made are in <work folder>/out, compared with the repository's (the differing ones
listed, exit 1); --write copies them there. --new-light: the town's light from KH1's mesh alone, not kept from the
settings already made (nm/anew.py). Needs khdays-map-dump (cmake --target khdays-map-dump), the studio (its room
export) and the graphics dump it reads (khdays-native --dump-graphics saves/dump/graphics), numpy, scipy and Pillow:
any versions, on any processor, make the same files (steady.py).
"""

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import threading
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
SETTINGS = HERE.parent / "kh2_models"  # the repository's: graphics/...
sys.path[:0] = [str(HERE.parent), str(ROOT / "tools" / "mods"), str(ROOT / "tools" / "mods" / "overhaul")]
import ds_tex  # noqa: E402
import nitro3d  # noqa: E402

# Halloween Town's rooms: the room's drawing (its model as the port names it) by our number
MODELS = {
    0: "wd_nm#3/mdl/nm_01_1",
    1: "wd_nm#5/mdl/nm_02",
    2: "wd_nm#8/mdl/nm_02_2",
    3: "wd_nm#11/mdl/nm_06",
    4: "wd_nm#13/mdl/nm_00",
    5: "wd_nm#15/mdl/nm_03",
    7: "wd_nm#20/mdl/nm_04",
}
PATHS = {"nm": ["nm"], "nm5": ["nm5"], "nmx": ["nmx", "nm5"], "nm6": ["nm6", "nm5"]}
# as many programs at once, below the others' priority
SLOTS = threading.Semaphore(6)
QUIET = {"creationflags": getattr(subprocess, "BELOW_NORMAL_PRIORITY_CLASS", 0)}


def newest(*places: Path) -> Path | None:
    found = [p for p in places if p.exists()]
    return max(found, key=lambda p: p.stat().st_mtime) if found else None


class Maker:
    """Runs the tools and generators in one work folder."""

    def __init__(self, a: argparse.Namespace):
        self.work, self.mod, self.game = a.work.resolve(), a.mod, a.game
        self.dump_tool, self.studio, self.root = a.dump, a.studio, a.port
        self.new_light = "1" if a.new_light else ""

    def run(self, *command, **more) -> str:
        with SLOTS:
            r = subprocess.run([str(c) for c in command], capture_output=True, text=True, **QUIET, **more)
        if r.returncode:
            raise SystemExit(f"{' '.join(map(str, command))}\nfailed:\n{(r.stdout + r.stderr)[-3000:]}")
        return r.stdout

    def script(self, name: str, *args: str) -> None:
        """A generator, in its folder of the work folder."""
        folder = name.split("/")[0]
        paths = [str(HERE / p) for p in (*PATHS.get(folder, [folder]), ".")]
        env = {**os.environ, "PYTHONPATH": os.pathsep.join(paths), "PYTHONDONTWRITEBYTECODE": "1"}
        env |= {"KH1_ROOMS_WORK": str(self.work), "KH1_ROOMS_SETTINGS": str(SETTINGS)}
        env |= {"KH1_ROOMS_NEW_LIGHT": self.new_light}
        self.run(sys.executable, HERE / name, *args, cwd=self.work / folder, env=env)
        print(f"  {name} {' '.join(args)}")

    def drawing(self, settings: str, out: str, over: str | Path = "", *more) -> None:
        """What settings draw (`over`: a folder of the work folder whose settings come before the mod's)."""
        self.run(
            self.dump_tool, "drawing", self.mod, settings, self.work / out, "--over", self.work / (over or "out"), *more
        )

    def map(self, name: str, area: int, out: str, *lines: str, more: tuple = ()) -> None:
        """One of KH1's maps with no more settings than these lines."""
        folder = self.work / "maps" / Path(out).stem / Path(out).parent
        put(folder / "graphics" / "map.kh2map.txt", "\n".join([f"map kh1map/{name}.bin", f"kh1_area {area}", *lines]))
        self.drawing("map", out, folder, *more)

    def collision(self, world: str, member: int, out: str) -> None:
        """A Days room's own collision (a member of its world's archive)."""
        raw = self.work / out.replace(".txt", ".bin")
        raw.write_bytes(self.members(f"mi/wd/wd_{world}")[member])
        self.run(self.dump_tool, "days-collision", raw, self.work / out)

    def members(self, path: str) -> list[bytes]:
        return [nitro3d.unpacked(e) if e else b"" for e in nitro3d.p2_entries(nitro3d.read(self.game, path))]

    def model(self, path: str, member: int, out: str) -> None:
        """An object's own model of the game's (a BMD0)."""
        entry = self.members(path)[member]
        at = entry.index(b"BMD0")
        (self.work / out).write_bytes(entry[at : at + int.from_bytes(entry[at + 8 : at + 12], "little")])

    def room(self, out: str, name: str, *export: str) -> None:
        """A Days room as drawn: the studio's export as a dump. The studio leaves out what the graphics dump has not."""
        folder = self.work / "days" / Path(out).stem
        folder.mkdir(parents=True, exist_ok=True)
        gltf = folder / f"{name}.gltf"
        said = self.run(self.studio, "--port", self.root, *export, gltf)
        missing = [x.removeprefix("left out: ") for x in said.splitlines() if "not in the graphics dump" in x]
        if missing or not room_dump(gltf, self.work / out):
            wanted = self.root.resolve() / "saves" / "dump" / "graphics"
            raise SystemExit(
                f"make.py: the studio has no model or pictures for {' '.join(export)}: the graphics dump lacks them\n"
                + "".join(f"  {x}\n" for x in missing)
                + f'Make the dump, then run this again:\n  khdays-native --dump-graphics "{wanted}"\n'
                "(all of the game's graphics, without starting it; one made while playing has only what was shown. The\n"
                "studio reads the folder its settings name as graphics_dump, that one unless changed.)"
            )


def put(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text + "\n", encoding="utf-8", newline="\n")


def together(*jobs) -> None:
    """Runs these at once, eight at most."""
    with ThreadPoolExecutor(8) as pool:
        for j in [pool.submit(f, *args) for f, *args in jobs]:
            j.result()


def accessor(g: dict, buffers: list[bytes], i: int) -> np.ndarray:
    a = g["accessors"][i]
    v = g["bufferViews"][a["bufferView"]]
    n = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[a["type"]]
    kind = np.dtype({5126: "<f4", 5123: "<u2", 5125: "<u4", 5121: "u1"}[a["componentType"]])
    at = v.get("byteOffset", 0) + a.get("byteOffset", 0)
    step = v.get("byteStride", 0) or n * kind.itemsize
    raw = np.frombuffer(buffers[v["buffer"]], "u1")
    r = raw[at + np.arange(a["count"])[:, None] * step + np.arange(n * kind.itemsize)]
    r = r.copy().view(kind).reshape(a["count"], n)
    return r / np.iinfo(kind).max if a.get("normalized") else r


def room_dump(gltf: Path, out: Path) -> bool:
    """The studio's export of a Days room as khdays-map-dump writes a drawing: `mi/<name>#<material>` its pictures, its
    collision left out. Whether it has any pictures."""
    g = json.loads(gltf.read_text(encoding="utf-8"))
    buffers = [(gltf.parent / b["uri"]).read_bytes() if ":" not in b["uri"] else inline(b["uri"]) for b in g["buffers"]]
    lines = ["groups 1"]
    pictured = False
    for p in (p for m in g["meshes"] for p in m["primitives"]):
        mat = g["materials"][p["material"]]
        name = mat.get("name", f"m{p['material']}")
        picture = mat.get("pbrMetallicRoughness", {}).get("baseColorTexture")
        uri = g["images"][g["textures"][picture["index"]]["source"]].get("uri", "") if picture else ""
        if "collision" in name or "collision" in uri:
            continue
        pictured = pictured or bool(picture)
        key = f"mi/{gltf.stem}#{name.replace(' ', '_')}" if picture else "-"
        at = p["attributes"]
        v = accessor(g, buffers, at["POSITION"]).astype(float)
        uv = accessor(g, buffers, at["TEXCOORD_0"]) if "TEXCOORD_0" in at else np.zeros((len(v), 2))
        c = accessor(g, buffers, at["COLOR_0"]) if "COLOR_0" in at else np.ones((len(v), 4))
        c = np.c_[c, np.ones(len(c))] if c.shape[1] == 3 else c
        ix = accessor(g, buffers, p["indices"]).ravel() if "indices" in p else np.arange(len(v))
        alpha = 1 if mat.get("alphaMode") == "BLEND" else 0
        for t in ix.reshape(-1, 3):
            spots = "".join(" %.5f %.5f %.5f %.4f %.4f" % (*v[i], uv[i][0] * 16384, uv[i][1] * 16384) for i in t)
            lit = "".join(" %.3f %.3f %.3f %.3f" % tuple(c[i]) for i in t)
            lines.append(f"{key} {p['material']} 0 1 {alpha}{spots}{lit} sides 2")
    put(out, "\n".join(lines))
    return pictured


def inline(uri: str) -> bytes:
    import base64

    return base64.b64decode(uri.split(",", 1)[1])


def town(m: Maker) -> None:
    """Rooms 0 and 4: nm00_01 bent to Days's plan, its ground, walls and grass made new."""
    together(
        (m.map, "nm00_01", 0, "nm/raw.txt", "groups 7"),
        (m.run, m.dump_tool, "kh1-collision", m.mod / "kh1map/nm00_01.bin", m.work / "nm/kraw.txt"),
        (m.collision, "nm", 2, "nm/dcn0.txt"),
        (m.collision, "nm", 12, "nm/dcn4.txt"),
    )
    m.script("nm/pieces.py")
    together((m.script, "nm/walls.py"), (m.script, "nm/trees.py"))
    m.script("nm/gen.py", "layout")
    # KH1's own mesh bent: its light, and where its ring of flat trees comes
    m.map("nm00_01", 0, "nm/base.txt", "groups 7", "include mi/wd/nm00_01_layout.txt")
    together((m.script, "nm/colown.py"), (m.script, "nm/gen.py", "drawing"))
    together(*((m.drawing, f"mi/wd/{MODELS[r]}", f"nm/t{r}.txt") for r in (0, 4)))
    m.script("nm/gen.py")


def graveyard_inputs(m: Maker) -> None:
    together(
        (m.map, "nm00_02", 2, "nm5/k0.txt", "groups 5f7"),
        (m.collision, "nm", 14, "nm5/dcn5.txt"),
    )


def graveyard(m: Maker) -> None:
    """Room 5: nm00_02 as rooms 1 and 7 see it, its strip made new; the wall that breaks; the coffin."""
    graveyard_inputs(m)
    m.script("nm5/gen5.py", "layout")
    # the yard's grass as the layout lays it, without the strip: what the strip's own runs on from
    model = f"graphics/mi/wd/{MODELS[5]}.kh2map.txt"
    text = (m.work / "out" / model).read_text(encoding="utf-8")
    bare = m.work / "nm5" / "bare"
    put(bare / model, "\n".join(x for x in text.split("\n") if "nm00_02_strip.txt" not in x))
    shutil.copy(m.work / "out/graphics/mi/wd/nm00_02_layout.txt", bare / "graphics/mi/wd")
    m.drawing(f"mi/wd/{MODELS[5]}", "nm5/bare.txt", bare)
    grass = [x for x in open(m.work / "nm5/bare.txt") if "/-3901" in x.split(" ")[0] and x.split(" ")[3] == "1"]
    (m.work / "nm5/outer5.txt").write_text("".join(grass))
    m.script("nm5/gen5.py")


def yards(m: Maker) -> None:
    """Rooms 1, 2, 3 and 7: nm00_02's yards on Days's; the wall of room 1 that breaks; their collision."""
    shut = ((24, "nm_02_gate09"), (6, "nm_02_gate10"), (9, "nm_02_2_gate07"))  # models of their own, their doors shut
    together(
        (m.map, "nm00_02", 2, "nmx/kg.txt", "groups 5ff"),
        *((m.collision, "nm", c, f"nmx/dcn{c}.txt") for c in (4, 7, 10, 19)),
        *((m.model, "mi/wd/wd_nm", c, f"nmx/{n}.bmd0") for c, n in shut),
        (m.model, "mo/mo", 73, "nmx/gate08.bmd0"),
        (hole_pictures, m),
    )
    together(*((m.script, f"nmx/{s}.py") for s in ("hillfit", "fit2", "fit3b")))
    m.script("nmx/r1.py", "before")
    m.drawing(f"mi/wd/{MODELS[1]}", "nmx/ar1.txt", "before")
    together(
        (m.script, "nmx/r1.py"), (m.script, "nmx/r1.py", "whole"), *((m.script, f"nmx/r{r}.py") for r in (2, 3, 7))
    )
    m.drawing(f"mi/wd/{MODELS[1]}", "nmx/t1n.txt", "whole")
    m.script("nmx/r1.py", "swap")
    unlaid = m.work / "unlaid"  # room 1 before its ground is laid on Days's
    shutil.copytree(m.work / "out", unlaid, dirs_exist_ok=True)
    ground = unlaid / "graphics/mi/wd/nm00_02_ground1.txt"
    put(ground, re.sub(r"^lay_ground", "#lay_ground", ground.read_text(encoding="utf-8"), flags=re.M).rstrip("\n"))
    still = m.work / "still"
    for c, n in shut:
        f = f"graphics/mi/wd/wd_nm#{c}/mdl/{n}.kh2map.txt"
        lines = (SETTINGS / f).read_text(encoding="utf-8").split("\n")
        put(
            still / f,
            "\n".join(x for x in lines if not x.startswith(("kh1_play", "kh1_motion", "kh1_follow", "kh1_pose"))),
        )
    together(
        *((m.drawing, f"mi/wd/{MODELS[r]}", f"nmx/t{r}.txt") for r in (1, 2, 3, 7)),
        (m.drawing, f"mi/wd/{MODELS[1]}", "nmx/b1.txt", "unlaid"),
        (
            m.drawing,
            "mo/mo#73/mdl/nm_02_gate08",
            "nmx/g08.txt",
            "",
            "--prop",
            m.work / "nmx/gate08.bmd0",
            "--state",
            "hole00",
        ),
        *(
            (m.drawing, f"mi/wd/wd_nm#{c}/mdl/{n}", f"nmx/{n}.txt", "still", "--prop", m.work / f"nmx/{n}.bmd0")
            for c, n in shut
        ),
    )
    joined(m, "a1", "t1", "g08", "nm_02_gate09", "nm_02_gate10")
    joined(m, "a2", "t2", "nm_02_2_gate07")
    together(*((m.script, "nmx/rcol.py", r) for r in "1237"))


def joined(m: Maker, out: str, first: str, *more: str) -> None:
    """A room's dump with its gates' models' in it."""
    with open(m.work / f"nmx/{out}.txt", "w") as f:
        f.write((m.work / f"nmx/{first}.txt").read_text())
        for n in more:
            f.write((m.work / f"nmx/{n}.txt").read_text().split("\n", 1)[1])


def hole_pictures(m: Maker) -> None:
    """Days's two pictures of room 1's broken wall."""
    b = m.members("mo/mo")[73]
    tex = ds_tex.parse_tex0(b, b.index(b"TEX0"))
    out = {n: ds_tex.decode(b, tex, tex["texs"][n][0], tex["pals"][f"{n}_pl"])[..., :3] for n in ("hole01", "hole02")}
    np.savez(m.work / "nmx/holes.npz", **out)


def crater(m: Maker) -> None:
    """Rooms 6 and 9: nm00_05, its upper and lower halves."""
    m.map("nm00_05", 8, "nm6/k0.txt", "map_frame 1 1 1 0 0 0 0 0 0")
    lines = open(m.work / "nm6/k0.txt").read().split("\n")
    first = [x for x in lines[1:] if x and x.split(" ")[2] == "0"]
    (m.work / "nm6/k_g0.txt").write_text("\n".join([lines[0], *first]) + "\n")
    together((m.script, "nm6/gen6.py"), (m.script, "nm6/col6.py"))


def bizarre(m: Maker) -> None:
    """Wonderland's rooms 1 and 10, and room 5 on KH1's miniature of it: the lines after each file's mark."""
    m.script("aw/aw_fit.py")
    m.script("aw/aw_fit_mini.py")


def lotus(m: Maker) -> None:
    """Wonderland's room 3, the Lotus Forest: aw00_04 piece by piece."""
    shutil.copy(m.mod / "kh1map/aw00_04.bin", m.work / "aw")
    m.map("aw00_04", 4, "aw/lotus.txt", "groups efb5")
    m.script("aw/lotus_fit.py")


def tea(m: Maker) -> None:
    """Wonderland's room 4, the tea party: aw00_08; then its ivy and trim put back before the hedges it bent."""
    (m.work / "aw/tea_glue.txt").unlink(missing_ok=True)
    precise = ("--precise",)
    together(
        (m.map, "aw00_08", 9, "aw/tea.txt", "groups 1fff"),
        (lambda: m.map("aw00_08", 9, "aw/tea_kh1.txt", "groups 1fff", more=precise),),
    )
    m.script("aw/tea_fit.py")
    m.drawing("mi/wd/wd_aw#14/mdl/aw_08", "aw/tea_ours.txt", "", *precise)
    m.script("aw/tea_glue.py", "tea_kh1.txt", "tea_ours.txt", "tea_glue.txt")
    m.script("aw/tea_fit.py")


def desert(m: Maker) -> None:
    """Agrabah's rooms 3 and 14, before the Cave of Wonders: al00_01, its sand on Days's."""
    m.script("al/cave_fit.py", "plain")
    together(
        (m.drawing, "mi/wd/wd_al#9/mdl/al_01", "al/plain3.txt"),
        (m.collision, "al", 8, "al/dcn8.txt"),
    )
    m.script("al/cave_fit.py")
    m.script("al/lay_fit.py")


def urns(m: Maker) -> None:
    """Agrabah's room 4, the Cave of Wonders' chamber of urns: al00_07, its ground on Days's."""
    m.script("al/urn_fit.py", "plain")
    m.drawing("mi/wd/wd_al#11/mdl/al_07a", "al/plain4.txt")
    m.collision("al", 10, "al/dcn10.txt")
    m.script("al/urn_fit.py")


def cabin(m: Maker) -> None:
    """Neverland's room 1, the captain's cabin: pp00_01."""
    m.script("pp/cabin_fit.py")


def deck(m: Maker) -> None:
    """Neverland's rooms 0 and 6, the ship's deck, and 4, the ship from the rocks: pp00_02."""
    m.script("pp/deck_fit.py")
    m.script("pp/ship4_fit.py")


ROOMS = {
    "town": town,
    "graveyard": graveyard,
    "yards": yards,
    "crater": crater,
    "bizarre": bizarre,
    "lotus": lotus,
    "tea": tea,
    "desert": desert,
    "urns": urns,
    "cabin": cabin,
    "deck": deck,
}


# Days's rooms as drawn that these need of the studio, all taken before anything is made: the work folder's file, the
# export's name, what is exported
EXPORTS = {
    "town": [(f"nm/d{r}.txt", f"days{r}", "--room-model", "nm", str(r)) for r in (0, 4)],
    "graveyard": [("nm5/d5.txt", "nm03", "--export-model", f"mi/wd/{MODELS[5]}")],
    "yards": [
        (f"nmx/d{r}.txt", MODELS[r].rsplit("/", 1)[1], "--export-model", f"mi/wd/{MODELS[r]}") for r in (1, 2, 3, 7)
    ],
    "desert": [("al/d3.txt", "al3", "--room-model", "al", "3")],
}


def compare(out: Path, write: bool) -> int:
    differ = 0
    made = sorted(p for p in out.rglob("*.txt"))
    for p in made:
        kept = SETTINGS / p.relative_to(out)
        text = p.read_text(encoding="utf-8")
        if kept.exists() and kept.read_text(encoding="utf-8") == text:
            continue
        differ += 1
        print(f"{'written' if write else 'differs'}: {kept.relative_to(ROOT).as_posix()}")
        if write:
            put(kept, text.rstrip("\n"))
    print(f"{len(made) - differ} of {len(made)} files made as the repository has them")
    return 0 if write or not differ else 1


def main() -> int:
    build = ROOT / "build" / "port" / "obj-release-x64"
    game = sorted((ROOT / "data" / "extracted").glob("*/nitrofs"))
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("work", type=Path, help="a folder outside the repository")
    p.add_argument("rooms", nargs="*", metavar="room", help=f"{', '.join(ROOMS)} (default: all)")
    p.add_argument("--write", action="store_true", help="the settings made copied into tools/hd/kh2_models")
    p.add_argument("--new-light", action="store_true", help="the town lit from KH1's mesh alone")
    p.add_argument("--mod", type=Path, default=build / "mods" / "HD PACK", help="the mod holding kh1map/")
    p.add_argument("--game", type=Path, default=game[0] if game else None, help="the game's extracted nitrofs folder")
    p.add_argument("--port", type=Path, default=ROOT, help="the port's folder the studio reads the game from")
    p.add_argument("--dump", type=Path, default=newest(build / "khdays-map-dump.exe", build / "khdays-map-dump"))
    studio = [ROOT / "build/studio" / c / f"khdays-studio{e}" for c in ("release", "debug") for e in (".exe", "")]
    p.add_argument("--studio", type=Path, default=newest(*studio), help="a built khdays-studio")
    a = p.parse_args()
    unknown = [r for r in a.rooms if r not in ROOMS]
    if unknown:
        p.error(f"no such room: {', '.join(unknown)} (there are {', '.join(ROOMS)})")
    if a.work.resolve().is_relative_to(ROOT):
        p.error("the work folder holds the games' meshes: choose one outside the repository")
    if a.dump is None:
        p.error("no khdays-map-dump: cmake --build build/port/obj-release-x64 --target khdays-map-dump")
    if a.studio is None:
        p.error("no khdays-studio: build it (docs/STUDIO.md) or name it with --studio")
    if a.game is None:
        p.error("no extracted game under data/extracted: run port/build.py first, or name its nitrofs with --game")
    for f in ("nm00_01", "nm00_02", "nm00_05"):
        if not (a.mod / "kh1map" / f"{f}.bin").exists():
            p.error(f"no kh1map/{f}.bin in {a.mod}: run tools/hd/kh2_models.py with --kh1 first")
    m = Maker(a)
    shutil.rmtree(m.work / "out", ignore_errors=True)
    for d in ("nm", "nm5", "nmx", "nm6", "aw", "al", "pp", "out"):
        (m.work / d).mkdir(parents=True, exist_ok=True)
    rooms = a.rooms or list(ROOMS)
    if "yards" in rooms:  # (they stand on the graveyard's layout: one after the other)
        rooms = [r for r in rooms if r not in ("graveyard", "yards")]
        ROOMS["graveyard and yards"] = lambda m: (graveyard(m), yards(m))
        rooms.append("graveyard and yards")
        EXPORTS["graveyard and yards"] = EXPORTS["graveyard"] + EXPORTS["yards"]
    together(*((m.room, *e) for r in rooms for e in EXPORTS.get(r, ())))
    together(*((ROOMS[r], m) for r in rooms))
    return compare(m.work / "out", a.write)


if __name__ == "__main__":
    sys.exit(main())
