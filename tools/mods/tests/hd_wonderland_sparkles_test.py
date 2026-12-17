"""Tests for tools/mods/hd_wonderland_sparkles.py. They use a made-up page, so no game files are needed."""

import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image

MODS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(MODS))
import hd_title_animations as titles  # noqa: E402
import hd_wonderland_sparkles as sparkles  # noqa: E402


def made_up_page() -> Image.Image:
    """A black 256 x 512 page with a bright cross (brightest in the middle) where the sparkle is expected."""
    page = Image.new("RGBA", sparkles.PAGE_SIZE, (0, 0, 0, 255))
    left, top, right, bottom = sparkles.STAR_BOX
    cx, cy = (left + right) // 2, (top + bottom) // 2
    for d in range(-9, 10):
        shade = 255 - abs(d) * 20
        page.putpixel((cx + d, cy), (shade, shade, shade, 255))
    for d in range(-6, 7):
        shade = 255 - abs(d) * 30
        page.putpixel((cx, cy + d), (shade, shade, shade, 255))
    return page


class SparklesTest(unittest.TestCase):
    def test_the_star_is_cut_from_the_flare_and_centred(self):
        star = sparkles.star_of(made_up_page())
        self.assertEqual(len(star), sparkles.STAR)
        mid = sparkles.STAR // 2
        self.assertGreater(star[mid][mid], 0.8)
        self.assertGreater(star[mid][mid - 4], 0.2)  # the arms reach out both ways
        self.assertGreater(star[mid - 4][mid], 0.2)
        self.assertEqual(star[0][0], 0.0)  # the corners are dark

    def test_no_sparkle_on_the_page_is_refused(self):
        with self.assertRaises(ValueError):
            sparkles.star_of(Image.new("RGBA", sparkles.PAGE_SIZE, (0, 0, 0, 255)))

    def test_a_strip_has_a_star_at_each_speck_as_bright_as_it(self):
        star = sparkles.star_of(made_up_page())
        strip = sparkles.strip_of([(10, 5, 139), (60, 20, 49)], star)
        self.assertEqual(strip.size, (128 * sparkles.SCALE, 32 * sparkles.SCALE))
        s = sparkles.SCALE
        bright = strip.getpixel((10 * s + s // 2, 5 * s + s // 2))
        dim = strip.getpixel((60 * s + s // 2, 20 * s + s // 2))
        self.assertEqual(bright[:3], (255, 255, 255))
        self.assertEqual(dim[:3], (255, 255, 255))
        self.assertGreater(bright[3], dim[3])
        self.assertEqual(strip.getpixel((100 * s, 12 * s))[3], 0)  # nothing between the specks

    def test_a_speck_at_the_edge_wraps_round(self):
        star = sparkles.star_of(made_up_page())
        strip = sparkles.strip_of([(0, 0, 139)], star)
        self.assertGreater(
            strip.getpixel((strip.width - 3, strip.height - 1))[3] + strip.getpixel((strip.width - 1, 2))[3], 0
        )

    def test_the_speck_tables_match_days_pictures(self):
        counts = sorted(len(v) for v in sparkles.STRIPS.values())
        self.assertEqual(counts, [51, 55, 62])
        for specks in sparkles.STRIPS.values():
            self.assertEqual(len({(x, y) for x, y, _ in specks}), len(specks))
            for x, y, a in specks:
                self.assertTrue(0 <= x < 128 and 0 <= y < 32 and 0 < a <= sparkles.BRIGHTEST)

    def test_the_mod_gets_the_hd_strips_and_the_blanks(self):
        with tempfile.TemporaryDirectory() as tmp:
            page = Path(tmp) / "-0.dds"
            made_up_page().save(page, format="PNG")  # it is a PNG under a .dds name, so it is read by its contents
            mod = Path(tmp) / "mod"
            made, left_out = sparkles.make(page, mod)
            self.assertEqual(left_out, [])
            self.assertEqual(len(made), 1)
            root = mod / "graphics" / "mi" / "ob"
            for name in sparkles.STRIPS:
                with Image.open(root / f"{name}.png") as strip:
                    self.assertEqual(strip.size, (512, 128))
            for name, size in sparkles.BLANKS.items():
                with Image.open(root / f"{name}.png") as blank:
                    self.assertEqual(blank.size, size)
                    self.assertEqual(blank.getextrema()[3], (0, 0))
            self.assertEqual(len(sparkles.BLANKS), 16)

    def test_what_cannot_be_made_is_said(self):
        with tempfile.TemporaryDirectory() as tmp:
            mod = Path(tmp) / "mod"
            self.assertIn("is not there", sparkles.make(Path(tmp) / "none.dds", mod)[1][0])
            small = Path(tmp) / "small.dds"
            Image.new("RGBA", (64, 64)).save(small, format="PNG")
            self.assertIn("not 256x512", sparkles.make(small, mod)[1][0])
            self.assertFalse((mod / "graphics").exists())


class InstallTest(unittest.TestCase):
    """hd_title_animations.py makes the sparkles with Wonderland's other files."""

    def collection(self, tmp: Path, page: Image.Image | None) -> tuple[Path, Path]:
        kh2, kh1 = tmp / "kh2", tmp / "kh1"
        common = kh2 / "original" / "effect" / "texcommon.dpd"
        common.parent.mkdir(parents=True)
        common.write_bytes((0x96).to_bytes(4, "little") + bytes(12))
        if page is not None:
            hd = kh2 / "remastered" / "effect" / "texcommon.dpd" / "-0.dds"
            hd.parent.mkdir(parents=True)
            page.save(hd, format="PNG")  # a PNG under a .dds name, read by its contents
        effect = kh1 / "original" / "eveffect" / "aw" / "aw_001.dpx"
        effect.parent.mkdir(parents=True)
        effect.write_bytes(b"an effect")
        return kh2, kh1

    def test_wonderland_gets_its_sparkles(self):
        with tempfile.TemporaryDirectory() as temp:
            kh2, kh1 = self.collection(Path(temp), made_up_page())
            mod = Path(temp) / "mod"
            made, _ = titles.make(kh2, mod, check=lambda data: None, kh1=kh1)
            self.assertIn("Wonderland's sparkles: 3 HD pictures, 16 blank ones", made)
            self.assertTrue(
                (mod / "graphics" / "mi" / "ob" / "BD.z" / "tex" / "particle02@particle02_pl.png").is_file()
            )
            rows = (mod / "kh2fx" / "titles.txt").read_text(encoding="utf-8").splitlines()
            wonderland = [row.split() for row in rows if " aw_001.dpx" in row]
            self.assertEqual([row[0] for row in wonderland], ["mi/ob/BD.z", "mi/ob/BE.z", "mi/ob/BF.z"])
            self.assertEqual(wonderland[0][-1], "keep=1")  # one title in three files: the first row's keys are its
            self.assertEqual([len(row) for row in wonderland[1:]], [3, 3])

    def test_no_wonderland_no_sparkles(self):
        with tempfile.TemporaryDirectory() as temp:
            kh2, _ = self.collection(Path(temp), made_up_page())
            mod = Path(temp) / "mod"
            titles.make(kh2, mod, check=lambda data: None)  # no KH1: Wonderland is left out
            self.assertFalse((mod / "graphics").exists())

    def test_a_page_that_is_missing_is_said_and_the_rest_made(self):
        with tempfile.TemporaryDirectory() as temp:
            kh2, kh1 = self.collection(Path(temp), None)
            mod = Path(temp) / "mod"
            made, left_out = titles.make(kh2, mod, check=lambda data: None, kh1=kh1)
            self.assertTrue(any(line.startswith("Wonderland: ") for line in made))
            self.assertTrue(any("sparkles" in line and "is not there" in line for line in left_out))
            self.assertTrue((mod / "kh2fx" / "aw_001.dpx").is_file())


if __name__ == "__main__":
    unittest.main()
