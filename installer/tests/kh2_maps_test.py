"""KH1's and KH2's maps in the HD pack: made from the collection's files alone, apart from KH2's models."""

import re
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "installer"))
sys.path.insert(0, str(ROOT / "tools" / "hd"))
import build_installer as installer  # noqa: E402
import kh2_maps as maps  # noqa: E402
import setup_steps as setup  # noqa: E402


def collection(root: Path) -> tuple[Path, Path, list[Path], Path]:
    """The archives' extractions, each file its own name as its bytes: KH2's two, KH1's, Birth by Sleep's."""
    from PIL import Image

    first, fifth = root / "kh2_first.hed_out", root / "kh2_fifth.hed_out"
    places = {maps.FIRST: first, maps.FIFTH: fifth}

    def write(path: Path, data: bytes) -> None:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    for name, archive in maps.MAPS.items():  # a map and two HD pictures
        write(places[archive] / "original" / "map" / f"{name}.map", f"{name}.map".encode())
        for n in range(2):
            write(places[archive] / "remastered" / "map" / f"{name}.map" / f"-{n}.dds", f"{name} {n}".encode())
    for name, archive in maps.MAP_OBJECTS.items():  # a map's lift's
        write(places[archive] / "original" / "obj" / name, name.encode())
    for name, page, archive, *_ in maps.TEXTURES:  # a picture 4 x 2, its top-left corner red, else blue
        picture = Image.new("RGBA", (4, 2), (0, 0, 255, 255))
        picture.putpixel((0, 0), (255, 0, 0, 255))
        picture.save(places[archive] / "remastered" / name / page, format="PNG")
    for file, (archive, pages) in maps.KH1_PICTURES.items():
        for page in pages:
            write(root / f"{archive}.hed_out" / "remastered" / file / page, page.encode())
    for room, archive in maps.KH1_MAPS.items():  # a room: its .bin and .img, their remastered assets
        folder = root / f"{archive}.hed_out"
        for ext in (".bin", ".img"):
            write(folder / "original" / f"{room}{ext}", f"{room}{ext}".encode())
        write(folder / "remastered" / f"{room}.bin" / "-a0.mvbl", b"model")
        write(folder / "remastered" / f"{room}.img" / "-10.dds", b"page")
    for area, archive in maps.KH1_AREAS.items():  # an area: its .ard, its objects' remastered assets
        folder = root / f"{archive}.hed_out"
        write(folder / "original" / f"{area}.ard", f"{area}.ard".encode())
        write(folder / "remastered" / f"{area}.ard" / "-20cc0.cvbl", b"object")
    for model, archive in maps.KH1_MODELS.items():  # a model file: its .mdls and .mset, its assets
        folder = root / f"{archive}.hed_out"
        for ext in (".mdls", ".mset"):
            write(folder / "original" / f"{model}{ext}", f"{model}{ext}".encode())
        write(folder / "remastered" / f"{model}.mdls" / "-c0.cvbl", b"model")
    bbs = root / "bbs_third.hed_out"
    for room, pictures in maps.BBS_PICTURES.items():
        for name, number in pictures.items():
            write(bbs / "remastered/arc/map" / f"{room}.arc" / f"JP_{room}_arc{number}.dds", name.encode())
    return first, fifth, sorted(root.glob("kh1_*.hed_out")), bbs


class Maps(unittest.TestCase):
    def test_made_from_the_collection(self):
        from PIL import Image

        with tempfile.TemporaryDirectory() as temp:
            root, mod = Path(temp), Path(temp) / "mod"
            maps.make(*collection(root), mod)
            # KH2's maps into kh2map/: the map, its HD pictures under its name; the objects their settings draw
            for name in maps.MAPS:
                self.assertEqual((mod / f"kh2map/{name}.map").read_bytes(), f"{name}.map".encode())
                self.assertEqual((mod / f"kh2map/{name}/-1.dds").read_bytes(), f"{name} 1".encode())
            for name in maps.MAP_OBJECTS:
                self.assertEqual((mod / "kh2map" / name).read_bytes(), name.encode())
            # KH1's rooms, areas, models and pictures into kh1map/
            for room in maps.KH1_MAPS:
                for ext in (".bin", ".img"):
                    self.assertEqual((mod / f"kh1map/{room}{ext}").read_bytes(), f"{room}{ext}".encode())
                self.assertEqual((mod / f"kh1map/{room}/bin/-a0.mvbl").read_bytes(), b"model")
                self.assertEqual((mod / f"kh1map/{room}/-10.dds").read_bytes(), b"page")
            for area in maps.KH1_AREAS:
                self.assertEqual((mod / f"kh1map/{area}.ard").read_bytes(), f"{area}.ard".encode())
                self.assertEqual((mod / f"kh1map/{area}/-20cc0.cvbl").read_bytes(), b"object")
            for model in maps.KH1_MODELS:
                for ext in (".mdls", ".mset"):
                    self.assertEqual((mod / f"kh1map/{model}{ext}").read_bytes(), f"{model}{ext}".encode())
                self.assertEqual((mod / f"kh1map/{model}/-c0.cvbl").read_bytes(), b"model")
            for file, (_, pages) in maps.KH1_PICTURES.items():
                for page in pages:
                    self.assertEqual((mod / "kh1map" / Path(file).stem / page).read_bytes(), page.encode())
            for room, pictures in maps.BBS_PICTURES.items():
                for name in pictures:
                    self.assertEqual((mod / "bbsmap" / room / f"{name}.dds").read_bytes(), name.encode())
            # KH2's pictures as Days's textures: a part of one (bb04's wall, half the picture) or all of it
            for *_, part, turns, textures in maps.TEXTURES:
                self.assertEqual(turns, 0)
                for texture in textures:
                    with Image.open(mod / texture) as made:
                        self.assertEqual(made.size, (4, 2) if part is None else (4, 1))
                        self.assertEqual(made.getpixel((0, 0)), (255, 0, 0, 255))
            for source in (maps.SETTINGS / "graphics").rglob("*.txt"):
                self.assertEqual((mod / source.relative_to(maps.SETTINGS)).read_bytes(), source.read_bytes())

    def test_what_is_missing_is_named(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            first, fifth, kh1, bbs = collection(root)
            with self.assertRaises(SystemExit) as stop:
                maps.make(first, fifth, kh1[:1], bbs, root / "mod")
            self.assertIn("--kh1 lacks", str(stop.exception))
            with self.assertRaises(SystemExit) as stop:
                maps.bbs_pictures(root / "none", root / "mod")
            self.assertIn("is missing", str(stop.exception))
            (first / "original/map/tt08.map").unlink()
            with self.assertRaises(SystemExit) as stop:
                maps.make(first, fifth, kh1, bbs, root / "mod")
            self.assertIn("tt08.map", str(stop.exception))

    def test_every_file_a_setting_names_is_installed(self):
        named: dict[str, set[str]] = {"kh2map": set(), "kh1map": set(), "bbsmap": set()}
        for path in (maps.SETTINGS / "graphics").rglob("*.txt"):
            lines = [line.split("#")[0] for line in path.read_text(encoding="utf-8").splitlines()]
            for folder, name in re.findall(r"\b(kh2map|kh1map|bbsmap)/([\w./]+)", "\n".join(lines)):
                named[folder].add(name)
        self.assertEqual({n for n in named["kh2map"] if n.endswith(".map")}, {f"{n}.map" for n in maps.MAPS})
        self.assertLessEqual(
            {n.removesuffix(".bin") for n in named["kh1map"] if n.endswith(".bin")}, set(maps.KH1_MAPS)
        )
        pictures = {f"{room}/{name}.dds" for room, p in maps.BBS_PICTURES.items() for name in p}
        self.assertEqual(named["bbsmap"], pictures)

    def test_apart_from_the_models(self):
        # what each tool installs is its own: a room's settings here alone, so without the maps the port draws, walks
        # and places Days's own rooms (docs/KH2_MAPS.md, "On and off")
        ours = {p.relative_to(maps.SETTINGS).as_posix() for p in maps.SETTINGS.rglob("*") if p.is_file()}
        folder = maps.HERE / "kh2_models"
        theirs = {p.relative_to(folder).as_posix() for p in folder.rglob("*") if p.is_file()}
        self.assertFalse(ours & theirs)
        self.assertFalse([p for p in theirs if p.endswith(".kh2map.txt")])
        for name in ours:
            self.assertRegex(name, r"\.kh2map\.txt$|^graphics/mi/wd/[^/]+\.txt$")
            self.assertTrue((maps.SETTINGS / name).read_bytes().isascii(), name)

    def test_wiring(self):
        self.assertEqual(
            dict(setup.HD_MENU_TOOLS)["kh2_maps.py"],
            ["{kh2}", "{kh2_gauge}", "--kh1", "{kh1_second}", "{kh1_third}", "{kh1_fourth}", "--bbs", "{bbs_third}"],
        )
        for tool in ("tools/hd/kh2_maps.py", *setup.HD_SHARED):
            self.assertIn(tool, installer.TOOLS)
        self.assertEqual(
            set(setup.tool_settings("kh2_maps.py")),
            {p.relative_to(ROOT).as_posix() for p in maps.SETTINGS.rglob("*") if p.is_file()},
        )
        # their entries under their own piece, so a player without them has none extracted
        inputs, menus = setup.hd_inputs(("maps",)), setup.hd_inputs(("menus",))
        for name, archive in maps.MAPS.items():
            self.assertIn(f"map/{name}.map", inputs[f"kh2_{archive}"])
            self.assertNotIn(f"map/{name}.map", menus[f"kh2_{archive}"])
        for name, archive in maps.MAP_OBJECTS.items():
            self.assertIn(f"obj/{name}", inputs[f"kh2_{archive}"])
        for room, archive in maps.KH1_MAPS.items():
            self.assertLessEqual({f"{room}.bin", f"{room}.img"}, set(inputs[archive]))
        for area, archive in maps.KH1_AREAS.items():
            self.assertIn(f"{area}.ard", inputs[archive])
        for model, archive in maps.KH1_MODELS.items():
            self.assertLessEqual({f"{model}.mdls", f"{model}.mset"}, set(inputs[archive]))
        for file, (archive, _) in maps.KH1_PICTURES.items():
            self.assertIn(file, inputs[archive])
        for room in maps.BBS_PICTURES:
            self.assertIn(f"arc/map/{room}.arc", inputs["bbs_third"])


if __name__ == "__main__":
    unittest.main()
