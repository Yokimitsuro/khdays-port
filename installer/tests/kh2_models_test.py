"""The KH2 models in the HD pack: made from the collection's files alone, each setting's file provided."""

import re
import struct
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "installer"))
sys.path.insert(0, str(ROOT / "tools" / "hd"))
import build_installer as installer  # noqa: E402
import kh2_models as models  # noqa: E402
import setup_steps as setup  # noqa: E402

# the settings' lines that name a file beside them
NAMES_A_FILE = re.compile(r"^\s*(?:mset|motions|skeleton|include)\s+(\S+)|^\s*weapon_motions\s+(\S+)\s+(\S+)", re.M)


def collection(root: Path, without: str = "") -> tuple[Path, Path, Path]:
    """The two archives' extractions, each file its own name as its bytes."""
    first, fifth, sixth = root / "kh2_first.hed_out", root / "kh2_fifth.hed_out", root / "kh2_sixth.hed_out"
    places = {models.FIRST: first, models.FIFTH: fifth, models.SIXTH: sixth}
    for name, archive in models.SOURCES.items():
        if name == without:
            continue
        target = places[archive] / "original" / "obj" / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(name.encode())
        if name.endswith(".mdlx"):
            pictures = places[archive] / "remastered" / "obj" / name
            pictures.mkdir(parents=True)
            for n in range(2):
                (pictures / f"-{n}.dds").write_bytes(f"{name} {n}".encode())
    for name, archive in models.EFFECTS.items():
        target = places[archive] / "original" / "obj" / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(name.encode())
        pages = places[archive] / "remastered" / "obj" / name
        pages.mkdir(parents=True)
        for n in models.EFFECT_PAGES.get(name, range(1)):
            page = models.EFFECT_PAGE_NAMES.get(name, "-{}.dds").format(n)
            (pages / page).write_bytes(f"{name} {n}".encode())
    for name, archive in models.MAPS.items():  # a map, its area and two HD pictures
        for target in (
            places[archive] / "original" / "map" / f"{name}.map",
            places[archive] / "original" / "ard" / "us" / f"{name}.ard",
        ):
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(target.name.encode())
        pages = places[archive] / "remastered" / "map" / f"{name}.map"
        pages.mkdir(parents=True)
        for n in range(2):
            (pages / f"-{n}.dds").write_bytes(f"{name} {n}".encode())
    for name, archive in models.MAP_OBJECTS.items():  # a map's lift's
        target = places[archive] / "original" / "obj" / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(name.encode())
    for name, page, archive, *_ in models.TEXTURES:  # a picture 4 x 2, its top-left corner red, else blue
        from PIL import Image

        picture = Image.new("RGBA", (4, 2), (0, 0, 255, 255))
        picture.putpixel((0, 0), (255, 0, 0, 255))
        (places[archive] / "remastered" / name).mkdir(parents=True, exist_ok=True)
        picture.save(places[archive] / "remastered" / name / page, format="PNG")
    return first, fifth, sixth


def settings_of(folder: str, model: str) -> dict[str, Path]:
    """A model's settings files as make() gives them: its own, then each taken along its SAME_SETTINGS chain."""
    found = {p.name: p for p in (models.SETTINGS / folder).glob(f"{model}.*.txt")}
    taken = models.SAME_SETTINGS.get((folder, model))
    while taken is not None:
        from_folder, from_model = taken
        for source in sorted((models.SETTINGS / from_folder).glob(f"{from_model}.*.txt")):
            found.setdefault(model + source.name[len(from_model) :], source)
        taken = models.SAME_SETTINGS.get(taken)
    return found


class Models(unittest.TestCase):
    def test_made_from_the_collection(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            first, fifth, sixth = collection(root)
            mod = root / "mod"
            models.make(first, fifth, sixth, mod)
            place = mod / "graphics/ba/ch/ro/def_hb.p.z/mdl"
            self.assertEqual((place / "roxas_b_h.mdlx").read_bytes(), b"N_EX830.mdlx")
            self.assertEqual((place / "roxas_b_h" / "-1.dds").read_bytes(), b"N_EX830.mdlx 1")
            self.assertEqual((place / "P_EX110.mset").read_bytes(), b"P_EX110.mset")
            self.assertEqual((mod / "graphics/ba/ch/ro/w_.p2#0/mdl/ro_w00600/-0.dds").read_bytes(), b"W_EX010.mdlx 0")
            self.assertEqual((mod / "graphics/ba/ch/r2/def_h.p.z/mdl/roxas_bf_h.mdlx").read_bytes(), b"B_EX390.mdlx")
            # KH2's effect files into kh2fx/, their HD pages under their stem, named by the effect models' settings
            self.assertEqual((mod / "kh2fx/W_EX010.a.us").read_bytes(), b"W_EX010.a.us")
            self.assertEqual((mod / "kh2fx/W_EX010/-0.dds").read_bytes(), b"W_EX010.a.us 0")
            # a room's PAX's pages renumbered from -0 (EFFECT_PAGES)
            self.assertEqual((mod / "kh2fx/al00/-0.dds").read_bytes(), b"../map/al00.map 114")
            self.assertEqual((mod / "kh2fx/al00/-2.dds").read_bytes(), b"../map/al00.map 116")
            # a Limit's pages named by its BAR (EFFECT_PAGE_NAMES), renamed in their order
            self.assertEqual((mod / "kh2fx/riku/-12.dds").read_bytes(), b"../limit/us/riku.bar 12")
            # KH2's pictures as Days's textures, turned: a quarter clockwise puts the top-left corner top-right
            from PIL import Image

            for *_, part, turns, textures in models.TEXTURES:
                for texture in textures:
                    with Image.open(mod / texture) as turned:
                        wide, high = (4, 2) if part is None else (4, 1)  # half the picture: bb04's wall
                        self.assertEqual(turned.size, (high, wide) if turns == 1 else (wide, high))
                        red = (turned.width - 1, 0) if turns == 1 else (0, 0)
                        corner = (255, 0, 0, 255) if part is None or part[1] < 0.5 else (0, 0, 255, 255)
                        self.assertEqual(turned.getpixel(red), corner)
                        self.assertEqual(turned.getpixel((turned.width - 1 - red[0], 0)), (0, 0, 255, 255))
            self.assertTrue((mod / "graphics/mi/wd/wd_al#30/tex/thorn@thorn_pl.png").is_file())
            # KH2's maps into kh2map/: the map, its area, its HD pictures under its name
            self.assertEqual((mod / "kh2map/tt08.map").read_bytes(), b"tt08.map")
            self.assertEqual((mod / "kh2map/tt08.ard").read_bytes(), b"tt08.ard")
            self.assertEqual((mod / "kh2map/tt08/-1.dds").read_bytes(), b"tt08 1")
            hits = (mod / "graphics/ba/ch/ro/w_.p2#160/mdl/ro_w00600_hit.kh2fx.txt").read_text(encoding="utf-8")
            self.assertIn("pax kh2fx/W_EX010.a.us", hits)
            for source in (models.SETTINGS / "graphics").rglob("*"):
                if source.is_file():
                    target = mod / source.relative_to(models.SETTINGS)
                    self.assertEqual(target.read_bytes(), source.read_bytes())
            for folder, *_ in models.MODELS:
                self.assertEqual((mod / folder / models.PRESETS.name).read_bytes(), models.PRESETS.read_bytes())

    def test_recom_files(self):
        # Re:COM's files unwrapped from their tables into recomfx/: EF0001.EFF's texcommon with its 4x pages
        # numbered, an effect's .dpx with its pages (named by their pixels' offset) in the port's order
        def eff(name: bytes, data: bytes, at: int = 0x40) -> bytes:
            entry = struct.pack("<I", at) + name.ljust(24, b"\0") + struct.pack("<I", 0x80000000 | len(data))
            return entry.ljust(at, b"\0") + data

        def effs(names: list[str], data: bytes) -> bytes:  # a Re:COM file holding `data` under each name
            at = 0x20 * len(names) + 0x20
            table = b"".join(
                struct.pack("<I", at + k * len(data))
                + n.encode().ljust(24, b"\0")
                + struct.pack("<I", 0x80000000 | len(data))
                for k, n in enumerate(names)
            )
            return table.ljust(at, b"\0") + data * len(names)

        def picture(tbp: int) -> bytes:
            return struct.pack("<8H", tbp, 0x3D40, 2, 0x13, 0, 0, 64, 64).ljust(32, b"\0")

        # a 0x83 directory of one entry, its block's two pictures: tbp 0x3840 first (pixels at 0x78), 0x3800 (0x98)
        directory = struct.pack("<4I", 0x83, 0, 0, 1) + struct.pack("<3I", 0x38, 0, 0).ljust(32, b"\0")
        lists = struct.pack("<I", 0) + struct.pack("<3I", 2, 0x20, 0x40) + struct.pack("<3I", 0, 0, 0)
        dpx = directory + struct.pack("<2I", 1, 0x38) + (b"\x96\0\0\0" + lists).ljust(0x20, b"\0")
        dpx += picture(0x3840) + picture(0x3800)
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            first, fifth, sixth = collection(root)
            recom = root / "Recom.hed_out"
            block = b"\x96\0\0\0" + bytes(12)
            source = recom / "original" / models.RECOM_COMMON
            source.parent.mkdir(parents=True)
            source.write_bytes(eff(b"texcommon.dpd", block))
            pages = recom / "remastered" / models.RECOM_COMMON
            pages.mkdir(parents=True)
            for n in range(models.RECOM_COMMON_PAGES):
                (pages / f"texcommon_dpd{n}.dds").write_bytes(f"page {n}".encode())
            (pages / "texcommon_dpd90.dds").write_bytes(b"2x")
            for file in models.RECOM_EFFECTS:
                names = [name for name, _ in models.recom_dpx(file)]
                (recom / "original" / file).parent.mkdir(parents=True, exist_ok=True)
                (recom / "original" / file).write_bytes(effs(names, dpx))
                (recom / "remastered" / file).mkdir(parents=True)
                for name in names:
                    for pixels in (0x78, 0x98):
                        page = f"{name.replace('.', '_')}{pixels:x}.dds"
                        (recom / "remastered" / file / page).write_bytes(f"pixels {pixels:x}".encode())
            mod = root / "mod"
            models.make(first, fifth, sixth, mod, recom)
            self.assertEqual((mod / "recomfx/texcommon.dpd").read_bytes(), block)
            self.assertEqual((mod / "recomfx/texcommon/-8.dds").read_bytes(), b"page 8")
            self.assertFalse((mod / "recomfx/texcommon/-9.dds").exists())
            self.assertEqual(models.recom_pages(dpx), [0x98, 0x78])
            for file in models.RECOM_EFFECTS:
                for _, stem in models.recom_dpx(file):
                    self.assertEqual((mod / f"recomfx/{stem}.dpx").read_bytes(), dpx)
                    self.assertEqual((mod / f"recomfx/{stem}/-0.dds").read_bytes(), b"pixels 98")
                    self.assertEqual((mod / f"recomfx/{stem}/-1.dds").read_bytes(), b"pixels 78")
            # a file giving several .dpx: each as EF<n>_<its stem>
            self.assertTrue((mod / "recomfx/EF1500_transform.dpx").is_file())
            source.write_bytes(eff(b"elsewhere.dpd", block))
            with self.assertRaises(SystemExit) as stop:
                models.make(first, fifth, sixth, root / "mod2", recom)
            self.assertIn("holds no texcommon.dpd", str(stop.exception))

    def test_repeated_pictures(self):
        # a picture at an earlier one's tbp and rectangle in its block (the remaster may have no HD page for it)
        def picture(tbp: int) -> bytes:
            return struct.pack("<8H", tbp, 0x3D40, 2, 0x13, 0, 0, 64, 64).ljust(32, b"\0")

        lists = struct.pack("<I", 0) + struct.pack("<4I", 3, 0x40, 0x60, 0x80) + struct.pack("<3I", 0, 0, 0)
        block = (b"\x96\0\0\0" + lists).ljust(0x40, b"\0") + picture(0x3640) + picture(0x3600) + picture(0x3640)
        directory = struct.pack("<4I", 0x78, 0, 0, 1) + struct.pack("<3I", 0x38, 0, 0).ljust(32, b"\0")
        dpx = directory + struct.pack("<2I", 1, 0x38) + block
        self.assertEqual(models.repeated_pictures(dpx), {0x38 + 0x80 + 0x20})

    def test_kh1_files(self):
        # KH1's into kh1fx/: texcommon.dpd's block (from 0x10, its size from +0xc) with its 2x pages renumbered by
        # tbp, an effect's .dpx (a part of its file) with its pages named by their pixels' offset in that file
        def picture(tbp: int) -> bytes:
            return struct.pack("<8H", tbp, 0x3D40, 2, 0x13, 0, 0, 64, 64).ljust(32, b"\0")

        lists = struct.pack("<I", 0) + struct.pack("<3I", 2, 0x20, 0x40) + struct.pack("<3I", 0, 0, 0)
        block = (b"\x96\0\0\0" + lists).ljust(0x20, b"\0") + picture(0x3640) + picture(0x3600)
        common = bytes(12) + struct.pack("<I", 0x50000000 | len(block) // 16) + block + bytes(0x40)
        directory = struct.pack("<4I", 0x82, 0, 0, 1) + struct.pack("<3I", 0x38, 0, 0).ljust(32, b"\0")
        dpx = directory + struct.pack("<2I", 1, 0x38) + block

        def parts(part: int) -> bytes:  # the .dpx at 0x80 as part `part` of a file of parts
            starts = [0x60] * part + [0x80, 0x80 + len(dpx), 0x200]
            return struct.pack(f"<{len(starts) + 1}I", len(starts) - 1, *starts).ljust(0x80, b"\0") + dpx + b"model"

        def room(*parts: int) -> bytes:  # likewise as entries `parts` of a room's .bin, (offset, size) pairs from 0x10
            pairs = [(0x80, len(dpx)) if n in parts else (0x70, 4) for n in range(max(parts) + 1)]
            pairs.append((0x80 + len(dpx), 5))
            table = struct.pack("<I", len(pairs)).ljust(0x10, b"\0") + b"".join(struct.pack("<2I", *p) for p in pairs)
            return table.ljust(0x80, b"\0") + dpx + b"model"

        def area_with(kind: int) -> bytes:  # likewise as the part 3 of an area's object `kind`, the .dpx at 0x80
            kinds = struct.pack("<I", kind + 1) + struct.pack("<I", 0x40 - 8) * (kind + 2)
            carrying = struct.pack("<6I", 4, 0x40, 0x40, 0x40, 0x40, 0x40 + len(dpx))
            return (struct.pack("<2I", 1, 8) + kinds).ljust(0x40, b"\0") + carrying.ljust(0x40, b"\0") + dpx

        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            first, fifth, sixth = collection(root)
            kh1 = root / "kh1_first.hed_out"
            (kh1 / "original").mkdir(parents=True)
            (kh1 / "original" / models.KH1_COMMON).write_bytes(common)
            (kh1 / "remastered" / models.KH1_COMMON).mkdir(parents=True)
            for pixels in (0x40, 0x60):  # the block's pictures' pixels (+0x20 past each), the block at 0x10
                (kh1 / "remastered" / models.KH1_COMMON / f"-{0x10 + pixels:x}.dds").write_bytes(b"%x" % pixels)
            for file, (archive, part) in models.KH1_EFFECTS.items():
                folder = root / f"{archive}.hed_out"
                (folder / "original").mkdir(parents=True, exist_ok=True)
                script = [p for f, (_, p) in models.KH1_SCRIPT_EFFECTS.items() if f == file]  # (its second .dpx)
                (folder / "original" / file).write_bytes(room(part, *script) if file.endswith(".bin") else parts(part))
                (folder / "remastered" / file).mkdir(parents=True)
                for pixels in (0x78, 0x98):  # in the .dpx, which starts at 0x80
                    (folder / "remastered" / file / f"-{0x80 + pixels:x}.dds").write_bytes(b"%x" % pixels)
            for file, (archive, pages) in models.KH1_PICTURES.items():  # taken as they are
                folder = root / f"{archive}.hed_out" / "remastered" / file
                folder.mkdir(parents=True, exist_ok=True)
                for page in pages:
                    (folder / page).write_bytes(page.encode())
            for room, archive in models.KH1_MAPS.items():  # a room: its .bin and .img, their remastered assets
                folder = root / f"{archive}.hed_out"
                (folder / "original").mkdir(parents=True, exist_ok=True)
                for ext in (".bin", ".img"):  # (a room's .bin may hold an effect already: kept)
                    if not (folder / "original" / f"{room}{ext}").exists():
                        (folder / "original" / f"{room}{ext}").write_bytes(f"{room}{ext}".encode())
                    (folder / "remastered" / f"{room}{ext}").mkdir(parents=True, exist_ok=True)
                (folder / "remastered" / f"{room}.bin" / "-a0.mvbl").write_bytes(b"model")
                (folder / "remastered" / f"{room}.img" / "-10.dds").write_bytes(b"page")
            areas = {}
            for area, archive in models.KH1_AREAS.items():  # an area: its .ard, its objects' remastered assets
                folder = root / f"{archive}.hed_out"
                carried = [kind for file, _, kind in models.KH1_OBJECT_EFFECTS.values() if file == f"{area}.ard"]
                areas[area] = area_with(carried[0]) if carried else f"{area}.ard".encode()
                (folder / "original" / f"{area}.ard").write_bytes(areas[area])
                (folder / "remastered" / f"{area}.ard").mkdir(parents=True, exist_ok=True)
                for pixels in (0x78, 0x98) if carried else ():
                    (folder / "remastered" / f"{area}.ard" / f"-{0x80 + pixels:x}.dds").write_bytes(b"%x" % pixels)
                (folder / "remastered" / f"{area}.ard" / "-20cc0.cvbl").write_bytes(b"object")
                (folder / "remastered" / f"{area}.ard" / "-20dc0.dds").write_bytes(b"picture")
            for model, archive in models.KH1_MODELS.items():  # a model file: its .mdls and .mset, its assets
                folder = root / f"{archive}.hed_out"
                (folder / "original").mkdir(parents=True, exist_ok=True)
                for ext in (".mdls", ".mset"):
                    (folder / "original" / f"{model}{ext}").write_bytes(f"{model}{ext}".encode())
                (folder / "remastered" / f"{model}.mdls").mkdir(parents=True, exist_ok=True)
                (folder / "remastered" / f"{model}.mdls" / "-c0.cvbl").write_bytes(b"model")
            archives = {a for a, _ in [*models.KH1_EFFECTS.values(), *models.KH1_PICTURES.values()]}
            archives |= set(models.KH1_MAPS.values()) | set(models.KH1_AREAS.values())
            archives |= set(models.KH1_MODELS.values())
            kh1s = sorted({kh1, *(root / f"{a}.hed_out" for a in archives)})
            mod = root / "mod"
            models.make(first, fifth, sixth, mod, kh1=kh1s)
            self.assertEqual((mod / "kh1fx/texcommon.dpd").read_bytes(), block)
            self.assertEqual((mod / "kh1fx/texcommon/-0.dds").read_bytes(), b"60")  # tbp 0x3600 first
            self.assertEqual((mod / "kh1fx/texcommon/-1.dds").read_bytes(), b"40")
            for file in models.KH1_EFFECTS:
                stem = Path(file).stem
                self.assertEqual((mod / f"kh1fx/{stem}.dpx").read_bytes(), dpx)
            for file, (_, part) in models.KH1_SCRIPT_EFFECTS.items():
                stem = f"{Path(file).stem}_{part}"
                self.assertEqual((mod / f"kh1fx/{stem}.dpx").read_bytes(), dpx)
                self.assertEqual((mod / f"kh1fx/{stem}/-0.dds").read_bytes(), b"98")
                self.assertEqual((mod / f"kh1fx/{stem}/-1.dds").read_bytes(), b"78")
            for name in models.KH1_OBJECT_EFFECTS:  # an object's own: its part 3
                self.assertEqual((mod / f"kh1fx/{name}.dpx").read_bytes(), dpx)
                self.assertEqual((mod / f"kh1fx/{name}/-0.dds").read_bytes(), b"98")
                self.assertEqual((mod / f"kh1fx/{name}/-1.dds").read_bytes(), b"78")
            for room in models.KH1_MAPS:
                for ext in (".bin", ".img"):
                    source = root / f"{models.KH1_MAPS[room]}.hed_out" / "original" / f"{room}{ext}"
                    self.assertEqual((mod / f"kh1map/{room}{ext}").read_bytes(), source.read_bytes())
                self.assertEqual((mod / f"kh1map/{room}/bin/-a0.mvbl").read_bytes(), b"model")
                self.assertEqual((mod / f"kh1map/{room}/-10.dds").read_bytes(), b"page")
                self.assertEqual((mod / f"kh1fx/{stem}/-0.dds").read_bytes(), b"98")
                self.assertEqual((mod / f"kh1fx/{stem}/-1.dds").read_bytes(), b"78")
            for file, (_, pages) in models.KH1_PICTURES.items():
                for page in pages:
                    self.assertEqual((mod / "kh1map" / Path(file).stem / page).read_bytes(), page.encode())
            for area in models.KH1_AREAS:
                self.assertEqual((mod / f"kh1map/{area}.ard").read_bytes(), areas[area])
                self.assertEqual((mod / f"kh1map/{area}/-20cc0.cvbl").read_bytes(), b"object")
                self.assertEqual((mod / f"kh1map/{area}/-20dc0.dds").read_bytes(), b"picture")
            for model in models.KH1_MODELS:
                for ext in (".mdls", ".mset"):
                    self.assertEqual((mod / f"kh1map/{model}{ext}").read_bytes(), f"{model}{ext}".encode())
                self.assertEqual((mod / f"kh1map/{model}/-c0.cvbl").read_bytes(), b"model")
            with self.assertRaises(SystemExit) as stop:
                models.make(first, fifth, sixth, root / "mod2", kh1=[kh1])
            self.assertIn("--kh1 lacks", str(stop.exception))
            (kh1 / "original" / models.KH1_COMMON).write_bytes(bytes(0x40))
            with self.assertRaises(SystemExit) as stop:
                models.make(first, fifth, sixth, root / "mod2", kh1=kh1s)
            self.assertIn("is not KH1's texcommon.dpd", str(stop.exception))

    def test_bbs_pictures(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for room, pictures in models.BBS_PICTURES.items():
                assets = root / "remastered/arc/map" / f"{room}.arc"
                assets.mkdir(parents=True)
                for name, number in pictures.items():
                    (assets / f"JP_{room}_arc{number}.dds").write_bytes(name.encode())
            models.bbs_pictures(root, root / "mod")
            for room, pictures in models.BBS_PICTURES.items():
                for name in pictures:
                    self.assertEqual((root / "mod/bbsmap" / room / f"{name}.dds").read_bytes(), name.encode())
            with self.assertRaises(SystemExit) as stop:
                models.bbs_pictures(root / "none", root / "mod")
            self.assertIn("is missing", str(stop.exception))
            # every picture the settings name is installed, and from an entry the installer extracts
            named = set()
            for path in (models.SETTINGS / "graphics").rglob("*.kh2map.txt"):
                named |= set(re.findall(r"bbsmap/(\w+)/(\w+)\.dds", path.read_text(encoding="utf-8")))
            self.assertEqual(named, {(room, name) for room, p in models.BBS_PICTURES.items() for name in p})
            for room in models.BBS_PICTURES:
                self.assertIn(f"arc/map/{room}.arc", setup.hd_inputs()["bbs_third"])

    def test_a_missing_file_is_named(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            first, fifth, sixth = collection(root, without="GAMEOVER.mset")
            with self.assertRaises(SystemExit) as stop:
                models.make(first, fifth, sixth, root / "mod")
            self.assertIn("GAMEOVER.mset", str(stop.exception))

    def test_each_settings_file_is_provided(self):
        for folder, model, _, files in models.MODELS:
            place = models.SETTINGS / folder
            settings = settings_of(folder, model)
            # its own bones.txt, or one through the models whose settings it takes (as make() follows them)
            self.assertIn(f"{model}.bones.txt", settings, model)
            provided = set(files) | {f"{model}.mdlx"}
            # every file its settings name, inherited ones too, is copied beside it
            for name_in_mod, source in settings.items():
                for line in NAMES_A_FILE.findall(source.read_text(encoding="utf-8")):
                    for name in filter(None, line):
                        known = name in provided or name == models.PRESETS.name or (place / name).is_file()
                        self.assertTrue(known, f"{folder}/{name_in_mod} (from {source}): {name}")

    def test_same_settings(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            first, fifth, sixth = collection(root)
            mod = root / "mod"
            models.make(first, fifth, sixth, mod)
            # each settings file the nearest model of its chain has, all the way along
            for folder, model in models.SAME_SETTINGS:
                for name, source in settings_of(folder, model).items():
                    self.assertEqual((mod / folder / name).read_bytes(), source.read_bytes(), f"{folder}/{name}")
            # the dual wield's keyblades ride its weapon bones; a low poly body plays as its high poly one
            left = mod / "graphics/ba/ch/r2/w_.p2#0/mdl"
            self.assertIn("held kh2_2 rest", (left / "ro_w13600.bones.txt").read_text(encoding="utf-8"))
            self.assertEqual((left / "ro_w13600.mdlx").read_bytes(), b"W_EX010_10.mdlx")
            self.assertTrue((mod / "graphics/ba/ch/ro/def.p.z/mdl/roxas_b.motions.txt").is_file())
            self.assertFalse((mod / "graphics/ba/ch/ro/w_.p2#27/mdl/ro_w9999b.secondary.txt").exists())
            # the cutscene's: the hooded Roxas on B_EX390, its keyblades with chains, F_TT580 without
            self.assertEqual((mod / "graphics/mi/ch/47.z/mdl/e_roh_hb.mdlx").read_bytes(), b"B_EX390.mdlx")
            axel = mod / "graphics/ba/ch/ax"
            self.assertEqual((axel / "def_h.p.z/mdl/axel_h.mdlx").read_bytes(), b"B_EX110.mdlx")
            self.assertEqual((axel / "def.p.z/mdl/axel.mdlx").read_bytes(), b"B_EX110.mdlx")
            self.assertTrue((axel / "def.p.z/mdl/axel.secondary.txt").is_file())
            marluxia = mod / "graphics/ba/ch/ma"
            self.assertEqual((marluxia / "def_h.p.z/mdl/marluxia_h.mdlx").read_bytes(), b"N_CM000_BTL.mdlx")
            self.assertEqual((marluxia / "def.p.z/mdl/marluxia.mdlx").read_bytes(), b"N_CM000_BTL.mdlx")
            self.assertEqual((marluxia / "def.p.z/mdl/N_CM000_BTL.mset").read_bytes(), b"N_CM000_BTL.mset")
            self.assertTrue((marluxia / "def.p.z/mdl/marluxia.bones.txt").is_file())
            larxene = mod / "graphics/ba/ch/la"
            self.assertEqual((larxene / "def_h.p.z/mdl/larxene_h.mdlx").read_bytes(), b"B_EX400.mdlx")
            self.assertEqual((larxene / "def.p.z/mdl/larxene.mdlx").read_bytes(), b"B_EX400.mdlx")
            self.assertTrue((larxene / "def.p.z/mdl/larxene.motions.txt").is_file())
            zexion = mod / "graphics/ba/ch/ze"
            self.assertEqual((zexion / "def_h.p.z/mdl/zexion_h.mdlx").read_bytes(), b"B_EX370.mdlx")
            self.assertEqual((zexion / "def.p.z/mdl/zexion.mdlx").read_bytes(), b"B_EX370.mdlx")
            self.assertTrue((zexion / "def.p.z/mdl/zexion.secondary.txt").is_file())
            vexen = mod / "graphics/ba/ch/ve"
            self.assertEqual((vexen / "def_h.p.z/mdl/vexen_h.mdlx").read_bytes(), b"N_CM040.mdlx")
            self.assertEqual((vexen / "def.p.z/mdl/N_CM040_BTL.mset").read_bytes(), b"N_CM040_BTL.mset")
            self.assertTrue((vexen / "def.p.z/mdl/vexen.bones.txt").is_file())
            lexaeus = mod / "graphics/ba/ch/le"
            self.assertEqual((lexaeus / "def_h.p.z/mdl/lexaeus_h.mdlx").read_bytes(), b"N_CM020_BTL.mdlx")
            self.assertEqual((lexaeus / "def.p.z/mdl/lexaeus.mdlx").read_bytes(), b"N_CM020_BTL.mdlx")
            self.assertTrue((lexaeus / "def.p.z/mdl/lexaeus.motions.txt").is_file())
            demyx = mod / "graphics/ba/ch/de"
            self.assertEqual((demyx / "def_h.p.z/mdl/demyx_h.mdlx").read_bytes(), b"B_EX120_HB.mdlx")
            self.assertEqual((demyx / "def.p.z/mdl/B_EX120_HB.mset").read_bytes(), b"B_EX120_HB.mset")
            self.assertTrue((demyx / "def.p.z/mdl/demyx.secondary.txt").is_file())
            xaldin = mod / "graphics/ba/ch/xa"
            self.assertEqual((xaldin / "def_h.p.z/mdl/xaldin_h.mdlx").read_bytes(), b"B_EX130.mdlx")
            self.assertEqual((xaldin / "def.p.z/mdl/xaldin.mdlx").read_bytes(), b"B_EX130.mdlx")
            self.assertTrue((xaldin / "def.p.z/mdl/xaldin.motions.txt").is_file())
            xigbar = mod / "graphics/ba/ch/xi"
            self.assertEqual((xigbar / "def_h.p.z/mdl/xigbar_h.mdlx").read_bytes(), b"B_EX140.mdlx")
            self.assertEqual((xigbar / "def.p.z/mdl/B_EX140.mset").read_bytes(), b"B_EX140.mset")
            self.assertTrue((xigbar / "def.p.z/mdl/xigbar.motions.txt").is_file())
            luxord = mod / "graphics/ba/ch/lu"
            self.assertEqual((luxord / "def_h.p.z/mdl/luxord_h.mdlx").read_bytes(), b"B_EX150.mdlx")
            self.assertEqual((luxord / "def.p.z/mdl/luxord.mdlx").read_bytes(), b"B_EX150.mdlx")
            self.assertTrue((luxord / "def.p.z/mdl/luxord.bones.txt").is_file())
            saix = mod / "graphics/ba/ch/sa"
            self.assertEqual((saix / "def_h.p.z/mdl/saix_h.mdlx").read_bytes(), b"B_EX160.mdlx")
            self.assertEqual((saix / "def.p.z/mdl/B_EX160.mset").read_bytes(), b"B_EX160.mset")
            self.assertTrue((saix / "def.p.z/mdl/saix.secondary.txt").is_file())
            xemnas = mod / "graphics/ba/ch/xe"
            self.assertEqual((xemnas / "def_h.p.z/mdl/xemnas_h.mdlx").read_bytes(), b"B_EX170.mdlx")
            self.assertEqual((xemnas / "def.p.z/mdl/B_EX170_LAST.mset").read_bytes(), b"B_EX170_LAST.mset")
            self.assertTrue((xemnas / "def.p.z/mdl/xemnas.motions.txt").is_file())
            # the boss Saix: his body with the player's cloth (through 016 for Mission Mode's A_016) and his claymores
            boss = mod / "graphics/Ms"
            self.assertEqual((boss / "53.p#0/mdl/016.mdlx").read_bytes(), b"B_EX160.mdlx")
            self.assertEqual((boss / "53.p#0/mdl/B_EX160_2.mset").read_bytes(), b"B_EX160_2.mset")
            self.assertTrue((boss / "53.p#0/mdl/016.secondary.txt").is_file())
            self.assertTrue((boss / "53.p#1/mdl/A_016.secondary.txt").is_file())
            self.assertTrue((boss / "53.p#1/mdl/A_016.motions.txt").is_file())
            self.assertEqual((boss / "53.p#62/mdl/W01.mdlx").read_bytes(), b"B_EX160.mdlx")
            self.assertTrue((boss / "53.p#63/mdl/A_W01.bones.txt").is_file())
            self.assertFalse((boss / "53.p#60/mdl/W00.secondary.txt").exists())
            # the boss Riku: riku_h's bones and cloth (through B13_01body for A_B13_01body), his own motions, and his
            # sword object as W_EX010_20 with ri_w01600's keychain
            self.assertEqual((boss / "54.p#0/mdl/B13_01body.mdlx").read_bytes(), b"N_EX950.mdlx")
            self.assertEqual((boss / "54.p#0/mdl/W_EH000.mset").read_bytes(), b"W_EH000.mset")
            self.assertTrue((boss / "54.p#0/mdl/B13_01body.bones.txt").is_file())
            self.assertTrue((boss / "54.p#1/mdl/A_B13_01body.secondary.txt").is_file())
            self.assertTrue((boss / "54.p#1/mdl/A_B13_01body.motions.txt").is_file())
            self.assertEqual((boss / "54.p#33/mdl/A_B13_02w.mdlx").read_bytes(), b"W_EX010_20.mdlx")
            self.assertTrue((boss / "54.p#32/mdl/B13_02w.secondary.txt").is_file())
            self.assertIn("held kh2_2 body", (boss / "54.p#33/mdl/A_B13_02w.bones.txt").read_text(encoding="utf-8"))
            # Riku: the coat Riku on the playable Riku's motions and weapon motions, the low poly model through riku_h
            riku = mod / "graphics/ba/ch/ri"
            self.assertEqual((riku / "def_h.p.z/mdl/riku_h.mdlx").read_bytes(), b"N_EX950.mdlx")
            self.assertEqual((riku / "def_h.p.z/mdl/P_EH000.mset").read_bytes(), b"P_EH000.mset")
            self.assertEqual((riku / "def.p.z/mdl/W_EH000.mdlx").read_bytes(), b"W_EH000.mdlx")
            self.assertTrue((riku / "def.p.z/mdl/riku.bones.txt").is_file())
            self.assertTrue((riku / "def.p.z/mdl/riku.secondary.txt").is_file())
            self.assertEqual((riku / "w_.p2#1/mdl/ri_w01600.mdlx").read_bytes(), b"W_EH000.mdlx")
            self.assertEqual((riku / "w_.p2#2/mdl/ri_w14600.mdlx").read_bytes(), b"W_EX010_20.mdlx")
            self.assertTrue((riku / "w_.p2#2/mdl/ri_w14600.secondary.txt").is_file())
            # Mickey: his own motions, both keyblades with the Kingdom Key's settings
            mickey = mod / "graphics/ba/ch/mi"
            self.assertEqual((mickey / "def.p.z/mdl/mickey.mdlx").read_bytes(), b"P_EX200.mdlx")
            self.assertEqual((mickey / "def.p.z/mdl/W_EX200.mset").read_bytes(), b"W_EX200.mset")
            self.assertEqual((mickey / "w_.p2#0/mdl/mi_w00600.mdlx").read_bytes(), b"W_EX200.mdlx")
            self.assertEqual((mickey / "w_.p2#1/mdl/mi_w01600.mdlx").read_bytes(), b"W_EX010_30.mdlx")
            self.assertTrue((mickey / "w_.p2#1/mdl/mi_w01600.secondary.txt").is_file())
            # Donald: his own motions, his three staves posed by W_EX020.mset, do_w02600 with do_w00600's settings
            donald = mod / "graphics/ba/ch/do"
            self.assertEqual((donald / "def.p.z/mdl/donald.mdlx").read_bytes(), b"P_EX020.mdlx")
            self.assertEqual((donald / "def.p.z/mdl/W_EX020.mset").read_bytes(), b"W_EX020.mset")
            self.assertTrue((donald / "def.p.z/mdl/donald.secondary.txt").is_file())
            self.assertEqual((donald / "w_.p2#0/mdl/do_w00600.mdlx").read_bytes(), b"W_EX020.mdlx")
            self.assertEqual((donald / "w_.p2#1/mdl/do_w01600.mdlx").read_bytes(), b"F_TT160.mdlx")
            self.assertEqual((donald / "w_.p2#2/mdl/do_w02600.mdlx").read_bytes(), b"W_EX020_B0.mdlx")
            self.assertTrue((donald / "w_.p2#2/mdl/do_w02600.bones.txt").is_file())
            # Goofy: his own motions, his three shields posed by W_EX030.mset, go_w02600 with go_w00600's settings
            goofy = mod / "graphics/ba/ch/go"
            self.assertEqual((goofy / "def.p.z/mdl/goofy.mdlx").read_bytes(), b"P_EX030.mdlx")
            self.assertEqual((goofy / "def.p.z/mdl/W_EX030.mset").read_bytes(), b"W_EX030.mset")
            self.assertTrue((goofy / "def.p.z/mdl/goofy.secondary.txt").is_file())
            self.assertEqual((goofy / "w_.p2#0/mdl/go_w00600.mdlx").read_bytes(), b"W_EX030.mdlx")
            self.assertEqual((goofy / "w_.p2#1/mdl/go_w01600.mdlx").read_bytes(), b"F_TT150.mdlx")
            self.assertEqual((goofy / "w_.p2#2/mdl/go_w02600.mdlx").read_bytes(), b"W_EX030_B0.mdlx")
            self.assertTrue((goofy / "w_.p2#2/mdl/go_w02600.bones.txt").is_file())
            # the cutscene Axels are not in the pack
            self.assertFalse((mod / "graphics/mi/ch/07.z").exists())
            self.assertFalse((mod / "graphics/mi/ch/50.z").exists())
            cutscene = mod / "graphics/mi/ob"
            self.assertEqual((cutscene / "B0.z/mdl/ro_w13600.mdlx").read_bytes(), b"W_EX010_10.mdlx")
            self.assertEqual((cutscene / "17.z/mdl/e_ro_w.mdlx").read_bytes(), b"W_EX010.mdlx")
            self.assertTrue((cutscene / "17.z/mdl/e_ro_w.secondary.txt").is_file())
            self.assertTrue((cutscene / "B1.z/mdl/ro_w14600.secondary.txt").is_file())
            self.assertEqual((cutscene / "67.z/mdl/ro_w9999b.mdlx").read_bytes(), b"F_TT580.mdlx")
            self.assertFalse((cutscene / "67.z/mdl/ro_w9999b.secondary.txt").exists())

    def test_every_source_is_used(self):
        used = {kh2 for _, _, kh2, _ in models.MODELS} | {n for *_, files in models.MODELS for n in files}
        self.assertEqual(used, set(models.SOURCES))

    def test_nothing_of_the_game_in_the_repository(self):
        files = [p for p in models.SETTINGS.rglob("*") if p.is_file()]
        self.assertTrue(files)
        for path in files:
            self.assertEqual(path.suffix, ".txt", path)
            self.assertTrue(path.read_bytes().isascii(), path)

    def test_each_model_follows_its_switch(self):
        # Settings, Enhancements, KH2 models (hud_settings.h kh2_models): every model of the pack, off together
        bones = sorted(models.SETTINGS.rglob("*.bones.txt"))
        self.assertTrue(bones)
        for path in bones:
            lines = [line.split("#")[0].split() for line in path.read_text(encoding="utf-8").splitlines()]
            self.assertIn(["switch", "kh2_models"], lines, path)

    def test_wiring(self):
        self.assertIn(
            (
                "kh2_models.py",
                [
                    "{kh2}",
                    "{kh2_gauge}",
                    "{kh2_sixth}",
                    "--recom",
                    "{recom}",
                    "--kh1",
                    "{kh1}",
                    "{kh1_second}",
                    "{kh1_third}",
                    "{kh1_fourth}",
                    "{kh1_fifth}",
                    "--bbs",
                    "{bbs_third}",
                ],
            ),
            setup.HD_MENU_TOOLS,
        )
        self.assertIn("tools/hd/kh2_models.py", installer.TOOLS)
        self.assertEqual(
            set(setup.model_settings()),
            {p.relative_to(ROOT).as_posix() for p in models.SETTINGS.rglob("*") if p.is_file()},
        )
        inputs = setup.hd_inputs()
        for name, archive in models.SOURCES.items():
            self.assertIn(f"obj/{name}", inputs[f"kh2_{archive}"])
        self.assertIn(models.RECOM_COMMON, inputs["Recom"])
        self.assertIn(models.KH1_COMMON, inputs["kh1_first"])
        for file, (archive, _) in models.KH1_EFFECTS.items():
            self.assertIn(file, inputs[archive])


if __name__ == "__main__":
    unittest.main()
