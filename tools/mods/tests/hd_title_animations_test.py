"""tools/mods/hd_title_animations.py with no game data and no collection: made-up files stand for KH2's and KH1's entries
(the effect reader's own checks are tools/mods/tests/kh2_prizes_test.py's), and the mod written from them."""

import struct
import sys
import tempfile
import unittest
import zlib
from pathlib import Path

MODS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(MODS))
import kh2_pax  # noqa: E402
import hd_title_animations  # noqa: E402
import hd_wonderland_sparkles  # noqa: E402

COMMON = (0x96).to_bytes(4, "little") + b"resident pictures"
KH2_WORLDS = ["tt_event_101", "bb_event_101", "al_event_101", "he_event_101", "nm_event_103"]
KH1_PAGES = {  # the KH1 effects' HD pages by address, in the order they are on disk
    "eveffect/aw/aw_001.dpx": ["6100", "8520", "cd60", "115a0", "139c0", "1a620", "21280"],
    "eveffect/nm/nm_000.dpx": ["1060", "11480", "158a0"],
}


def put(path: Path, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def texcommon_page() -> bytes:
    """KH2's first shared page as a small real picture: black, with a bright cross where Wonderland's sparkle is."""
    width, height = hd_wonderland_sparkles.PAGE_SIZE
    left, top, right, bottom = hd_wonderland_sparkles.STAR_BOX
    cx, cy = (left + right) // 2, (top + bottom) // 2
    px = [(0, 0, 0, 255)] * (width * height)
    for d in range(-9, 10):
        shade = 255 - abs(d) * 20
        px[cy * width + cx + d] = (shade, shade, shade, 255)
    for d in range(-6, 7):
        shade = 255 - abs(d) * 30
        px[(cy + d) * width + cx] = (shade, shade, shade, 255)
    return hd_title_animations.encode_dds(width, height, px)


def entries(kh2: Path, names: list[str], hd: int = 2, original: str = "original") -> None:
    """KH2's entries as the installer extracts them (original/<entry>; OpenKH's data folder has them with no
    `original`): each effect with `hd` HD pages, and texcommon with three."""
    base = kh2 / original if original else kh2
    for name in names:
        put(base / "event" / "effect" / f"{name}.pax", b"PAX_" + name.encode())
        for n in range(hd):
            put(
                kh2 / "remastered" / "event" / "effect" / f"{name}.pax" / f"-{n}.dds",
                b"DDS " + name.encode() + bytes([n]),
            )
    put(base / "effect" / "texcommon.dpd", COMMON)
    for n in range(3):
        page = texcommon_page() if n == 0 else b"DDS common" + bytes([n])
        put(kh2 / "remastered" / "effect" / "texcommon.dpd" / f"-{n}.dds", page)


def dds(width: int, height: int, pixel) -> bytes:
    return hd_title_animations.encode_dds(width, height, [pixel(i) for i in range(width * height)])


def kh1_entries(kh1: Path) -> None:
    """KH1's effects and their pages: each page a small real DDS (the ones that are edited are read as pictures), its
    colour its address's, and the other languages' copies of a page (FR_..., not taken) beside them."""
    for entry, pages in KH1_PAGES.items():
        put(kh1 / "original" / entry, b"DPX " + entry.encode())
        for address in pages:
            put(
                kh1 / "remastered" / entry / f"-{address}.dds",
                dds(8, 8, lambda i, a=int(address, 16) % 256: (a, 1, 2, 255)),
            )
        put(kh1 / "remastered" / entry / f"FR_{Path(entry).stem}_dpx{pages[-1]}.dds", b"not a page")


class MakeTheMod(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.kh2 = Path(self.tmp.name) / "kh2"
        self.kh1 = Path(self.tmp.name) / "kh1"
        self.mod = Path(self.tmp.name) / "mods" / "titles"

    def make(self, **kwargs):
        return hd_title_animations.make(self.kh2, self.mod, check=lambda data: None, **kwargs)

    def rows(self) -> list[list[str]]:
        text = (self.mod / "kh2fx" / "titles.txt").read_text()
        return [line.split() for line in text.splitlines() if line and not line.startswith("#")]

    def test_every_kh2_world_copied_with_its_pages(self):
        entries(self.kh2, KH2_WORLDS)
        made, left_out = self.make()
        self.assertEqual(len(made), 4)
        fx = self.mod / "kh2fx"
        for name in ("tt_event_101", "bb_event_101", "al_event_101", "he_event_101"):
            self.assertEqual((fx / f"{name}.pax").read_bytes(), b"PAX_" + name.encode())
            self.assertEqual(sorted(p.name for p in (fx / name).iterdir()), ["-0.dds", "-1.dds"])
        self.assertEqual((fx / "texcommon.dpd").read_bytes(), COMMON)
        self.assertEqual(sorted(p.name for p in (fx / "texcommon").iterdir()), ["-0.dds", "-1.dds", "-2.dds"])
        self.assertTrue((self.mod / "days-mods" / "hd-world-title-animations.txt").is_file())
        # Halloween Town and Wonderland need KH1's effects: said, not half made
        self.assertEqual(len(left_out), 2)
        self.assertTrue(any("Halloween Town" in s and "--kh1" in s for s in left_out))
        self.assertTrue(any("Wonderland" in s and "--kh1" in s for s in left_out))

    def test_the_rows(self):
        entries(self.kh2, ["tt_event_101", "bb_event_101"])
        self.make()
        rows = self.rows()
        self.assertEqual(rows[0], ["mi/ob/72.z", "TTL_town", "tt_event_101.pax"])
        self.assertEqual(rows[1][:3], ["mi/ob/C4.z", "*", "bb_event_101.pax"])
        self.assertIn("scale=0.6", rows[1])  # the keys on the title's first row
        self.assertEqual(rows[2], ["mi/ob/4F.z", "*", "bb_event_101.pax"])  # its second file: no keys
        self.assertEqual(len(rows), 3)  # no row for the others: their effects were not there

    def test_every_worlds_keys_on_its_first_row(self):
        entries(self.kh2, ["tt_event_101", "bb_event_101", "al_event_101"])
        self.make()
        text = (self.mod / "kh2fx" / "titles.txt").read_text()
        self.assertIn("mi/ob/73.z * al_event_101.pax scale=1.05 midy=10\n", text)
        self.assertIn("mi/ob/93.z * al_event_101.pax\n", text)  # its second file: no keys

    def test_the_file_explains_itself(self):
        entries(self.kh2, ["tt_event_101"])
        self.make()
        text = (self.mod / "kh2fx" / "titles.txt").read_text()
        self.assertTrue(text.startswith("# HD World Title Animations"))
        self.assertIn("# Twilight Town (Day 8)\n", text)
        self.assertIn("# Neverland (Days 173 to 176): no row yet.", text)

    def test_a_world_not_there_said(self):
        entries(self.kh2, ["tt_event_101"])
        made, left_out = self.make()
        self.assertEqual(len(made), 1)
        self.assertEqual(len(left_out), 5)
        self.assertTrue(any("Beast's Castle" in s and "bb_event_101.pax is not there" in s for s in left_out))

    def test_nothing_made_without_texcommon(self):
        entries(self.kh2, ["tt_event_101"])
        (self.kh2 / "original" / "effect" / "texcommon.dpd").unlink()
        made, left_out = self.make()
        self.assertEqual(made, [])
        self.assertEqual(len(left_out), 1)
        self.assertFalse(self.mod.exists())

    def test_texcommon_must_be_a_picture_block(self):
        entries(self.kh2, ["tt_event_101"])
        put(self.kh2 / "original" / "effect" / "texcommon.dpd", b"not a block")
        made, left_out = self.make()
        self.assertEqual(made, [])
        self.assertIn("0x96", left_out[0])

    def test_an_effect_the_port_cannot_read_said(self):
        entries(self.kh2, ["tt_event_101", "bb_event_101"])

        def check(data: bytes):
            if b"bb_event_101" in data:
                raise kh2_pax.PaxError("no data block")

        made, left_out = hd_title_animations.make(self.kh2, self.mod, check=check)
        self.assertEqual(len(made), 1)
        self.assertTrue(any("Beast's Castle" in line and "no data block" in line for line in left_out))
        self.assertFalse((self.mod / "kh2fx" / "bb_event_101.pax").exists())

    def test_without_the_remaster_the_originals_are_all_there_is(self):
        entries(self.kh2, ["tt_event_101"], hd=0)
        made, left_out = self.make()
        self.assertEqual(len(made), 1)
        self.assertTrue(any("Twilight Town's HD pages (tt_event_101): none there" in line for line in left_out))

    def test_a_folder_with_no_original_level(self):
        entries(self.kh2, ["tt_event_101"], original="")  # OpenKH's data/kh2
        made, left_out = self.make()
        self.assertEqual(len(made), 1)
        self.assertTrue((self.mod / "kh2fx" / "tt_event_101" / "-1.dds").is_file())

    def test_all_six_worlds_with_kh1(self):
        entries(self.kh2, KH2_WORLDS)
        kh1_entries(self.kh1)
        made, left_out = self.make(kh1=self.kh1)
        self.assertEqual(len(made), 7)  # the six worlds and Wonderland's sparkles
        self.assertEqual(left_out, [])
        rows = self.rows()
        halloween = [r for r in rows if r[0] == "mi/ob/BA.z"]
        self.assertEqual(
            [r[2] for r in halloween], ["nm_event_103.pax", "nm_000.dpx", "nm_event_103b.pax"]
        )  # drawn in this order
        self.assertIn("edge=0.92", " ".join(halloween[1]))
        wonderland = [r for r in rows if r[2] == "aw_001.dpx"]
        self.assertEqual([r[0] for r in wonderland], ["mi/ob/BD.z", "mi/ob/BE.z", "mi/ob/BF.z"])
        self.assertEqual(wonderland[0][-1], "keep=1")  # Days's model is drawn in all three files
        self.assertEqual([len(r) for r in wonderland[1:]], [3, 3])  # the keys are on the first row only
        self.assertEqual(sum(1 for key in wonderland[0] if key.startswith("tint=")), 10)  # a glow for each card
        self.assertTrue(
            (self.mod / "graphics" / "mi" / "ob" / "BD.z" / "tex" / "particle02@particle02_pl.png").is_file()
        )
        fx = self.mod / "kh2fx"
        self.assertEqual(
            (fx / "nm_event_103b.pax").read_bytes(), (fx / "nm_event_103.pax").read_bytes()
        )  # one effect, twice
        self.assertEqual(len(list((fx / "nm_event_103b").iterdir())), 2)

    def test_kh1_pages_numbered_in_the_effects_order_not_the_files(self):
        entries(self.kh2, KH2_WORLDS)
        kh1_entries(self.kh1)
        self.make(kh1=self.kh1)
        pages = self.mod / "kh2fx" / "aw_001"
        self.assertEqual(sorted(p.name for p in pages.iterdir()), [f"-{n}.dds" for n in range(7)])
        for n, address in enumerate(
            ["6100", "1a620", "115a0", "cd60", "8520", "139c0", "21280"]
        ):  # as the effect numbers them
            _, _, px = hd_title_animations.decode_dds((pages / f"-{n}.dds").read_bytes())
            self.assertEqual(px[0][0], int(address, 16) % 256, f"-{n} is {address}")

    def test_halloween_towns_kh1_pages_have_its_lettering_taken_out(self):
        entries(self.kh2, KH2_WORLDS)
        kh1_entries(self.kh1)
        self.make(kh1=self.kh1)
        pages = self.mod / "kh2fx" / "nm_000"
        _, _, second = hd_title_animations.decode_dds(
            (pages / "-1.dds").read_bytes()
        )  # 158a0, rows from 400 down made clear
        self.assertEqual(second[0][3], 255)  # (the made-up one is 8 x 8: nothing is below row 400)
        _, _, third = hd_title_animations.decode_dds((pages / "-2.dds").read_bytes())  # 11480: as it is
        self.assertEqual(third[0], (0x80, 1, 2, 255))

    def test_kh1_missing_said(self):
        entries(self.kh2, KH2_WORLDS)
        kh1_entries(self.kh1)
        (self.kh1 / "original" / "eveffect" / "nm" / "nm_000.dpx").unlink()
        made, left_out = self.make(kh1=self.kh1)
        self.assertEqual(len(made), 6)  # five worlds and Wonderland's sparkles
        self.assertTrue(any("Halloween Town" in line and "nm_000.dpx is not there" in line for line in left_out))
        self.assertNotIn("nm_000.dpx", (self.mod / "kh2fx" / "titles.txt").read_text())


class EditThePages(unittest.TestCase):
    def test_rows_from_the_given_one_made_clear(self):
        data = dds(4, 8, lambda i: (10, 20, 30, 255))
        _, _, px = hd_title_animations.decode_dds(hd_title_animations.edited(data, ("rows", 4)))
        self.assertEqual(px[0], (10, 20, 30, 255))
        self.assertEqual(px[15], (10, 20, 30, 255))  # the last pixel of row 3
        self.assertEqual(px[16], (255, 255, 255, 0))  # the first of row 4
        self.assertEqual(px[31], (255, 255, 255, 0))

    def test_the_masks_pixels_made_clear(self):
        data = dds(8, 8, lambda i: (i, 0, 0, 255))
        with tempfile.TemporaryDirectory() as tmp:
            mask = bytearray(8)  # 64 pixels, a bit each, the first of a byte its highest
            mask[0] |= 0x80  # pixel 0
            mask[1] |= 0x40  # pixel 9
            put(Path(tmp) / "m.mask", zlib.compress(bytes(mask)))
            was, hd_title_animations.HERE = hd_title_animations.HERE, Path(tmp)
            try:
                _, _, px = hd_title_animations.decode_dds(hd_title_animations.edited(data, ("mask", "m.mask")))
            finally:
                hd_title_animations.HERE = was
        self.assertEqual(px[0], (0, 0, 0, 0))  # made transparent, its colour kept
        self.assertEqual(px[9], (9, 0, 0, 0))
        self.assertEqual(px[1], (1, 0, 0, 255))
        self.assertEqual(px[10], (10, 0, 0, 255))

    def test_a_mask_for_a_smaller_picture_refused(self):
        data = dds(8, 8, lambda i: (0, 0, 0, 255))
        with tempfile.TemporaryDirectory() as tmp:
            put(Path(tmp) / "m.mask", zlib.compress(bytes(2)))
            was, hd_title_animations.HERE = hd_title_animations.HERE, Path(tmp)
            try:
                with self.assertRaises(ValueError):
                    hd_title_animations.edited(data, ("mask", "m.mask"))
            finally:
                hd_title_animations.HERE = was

    def test_a_compressed_picture_read(self):
        # one DXT5 block: both colours red (565 0xF800), alpha 255 for all, every index 0
        block = bytes([255, 255]) + bytes(6) + struct.pack("<HHI", 0xF800, 0xF800, 0)
        head = bytearray(dds(4, 4, lambda i: (0, 0, 0, 0))[:128])
        struct.pack_into("<II", head, 80, 4, 0x35545844)  # flags: has a fourcc; "DXT5"
        _, _, px = hd_title_animations.decode_dds(bytes(head) + block)
        self.assertEqual(px[0], (255, 0, 0, 255))
        self.assertEqual(px[15], (255, 0, 0, 255))


if __name__ == "__main__":
    unittest.main()
