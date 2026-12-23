"""hd_inputs.txt (the collection files the HD tools read, traced by `setup_steps.py trace-inputs`) is
not stale: it was traced with the HD tools as they are now, and every line names a known archive."""

import ast
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import setup_steps as s  # noqa: E402

ARCHIVES = {
    "Mare",
    "SettingMenu",
    "Recom",
    "kh1_first",
    "kh1_second",
    "kh1_third",
    "kh1_fourth",
    "kh1_fifth",
    "bbs_third",
    "kh2_first",
    "kh2_fifth",
    "kh2_sixth",
    "kh3d_first",
    "movies",
}


class Inputs(unittest.TestCase):
    def test_traced_with_these_tools(self):
        digest = s.tools_digest(HERE.parent.parent)
        lines = s.INPUTS_FILE.read_text(encoding="utf-8").splitlines()
        recorded = [line.split()[-1] for line in lines if line.startswith("# tools ")]
        self.assertEqual(
            recorded,
            [digest],
            "an HD tool or the scene map changed since hd_inputs.txt was traced: run setup_steps.py trace-inputs",
        )

    def test_lines(self):
        lines = s.INPUTS_FILE.read_text(encoding="utf-8").splitlines()
        # each piece's section, in PIECES' order, before any entry
        self.assertEqual([line[len("# piece ") :] for line in lines if line.startswith("# piece ")], list(s.PIECES))
        first_piece = next(i for i, line in enumerate(lines) if line.startswith("# piece "))
        self.assertFalse([line for line in lines[:first_piece] if line and not line.startswith("#")])
        entries = [line for line in lines if line and not line.startswith("#")]
        self.assertTrue(entries)
        for line in entries:
            archive, _, path = line.partition(" ")
            self.assertIn(archive, ARCHIVES, line)
            self.assertTrue(path and not path.startswith("/"), line)
        menus, videos = s.hd_inputs(("menus",)), s.hd_inputs(("videos",))
        # the glove's sheet newgame_dialog takes from KH2, and KH2's fonts: the menus'
        for archive, entry in (
            ("kh2_first", s.HAND),
            ("kh2_first", "msg/us/fontinfo.bar"),
            ("kh2_first", "msg/us/fontimage.bar"),
            ("kh2_first", "radar.tm2"),
        ):
            self.assertIn(entry, menus.get(archive, []))
        for region in ("us", "sp", "fr", "gr", "it"):
            self.assertIn(f"field2d/{region}/zz0field.2dd", menus["kh2_fifth"])
        # the videos read the theater's archive and the movies only (the Japanese collection gives them)
        self.assertEqual(set(videos), {"Mare", "movies"})
        self.assertTrue(videos["movies"])
        self.assertNotIn("movies", menus)
        # the maps read KH1's, KH2's and Birth by Sleep's archives, none of the other pieces' own
        maps = s.hd_inputs(("maps",))
        self.assertEqual({a.partition("_")[0] for a in maps}, {"kh1", "kh2", "bbs"})
        # all together: every entry once
        everything = s.hd_inputs()
        for archive, listed in everything.items():
            each = {entry for piece in (menus, maps, videos) for entry in piece.get(archive, [])}
            self.assertEqual(sorted(listed), sorted(each))

    def test_minimap_generator_wiring(self):
        self.assertIn(("minimap_icons.py", ["--settings", "{minimap_settings}", "--kh2", "{kh2}"]), s.HD_MENU_TOOLS)
        self.assertIn("minimap_icons.py", s.DATA_TOOLS)
        source = ast.parse((HERE.parent / "build_installer.py").read_text(encoding="utf-8"))
        tools = next(
            node.value
            for node in source.body
            if isinstance(node, ast.Assign) and any(isinstance(t, ast.Name) and t.id == "TOOLS" for t in node.targets)
        )
        self.assertIn("tools/hd/minimap_icons.py", ast.literal_eval(tools))

    def test_font_generator_wiring(self):
        self.assertIn(("kh2_fonts.py", ["{kh2}"]), s.HD_MENU_TOOLS)
        self.assertIn("kh2_fonts.py", s.DATA_TOOLS)
        self.assertEqual(s.tool_arguments(["{kh2}"], {"kh2": Path("extracted-kh2")}), ["extracted-kh2"])
        source = ast.parse((HERE.parent / "build_installer.py").read_text(encoding="utf-8"))
        tools = next(
            node.value
            for node in source.body
            if isinstance(node, ast.Assign) and any(isinstance(t, ast.Name) and t.id == "TOOLS" for t in node.targets)
        )
        self.assertIn("tools/hd/kh2_fonts.py", ast.literal_eval(tools))


if __name__ == "__main__":
    unittest.main()
