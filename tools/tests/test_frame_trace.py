from __future__ import annotations

import importlib.util
import io
import sys
import tempfile
import unittest
from pathlib import Path


def load():
    path = Path(__file__).resolve().parents[2] / "port" / "tools" / "frame_trace.py"
    spec = importlib.util.spec_from_file_location("frame_trace", path)
    module = importlib.util.module_from_spec(spec)
    sys.modules["frame_trace"] = module
    spec.loader.exec_module(module)
    return module


ft = load()

# Clock at 1 MHz (a tick a microsecond): frames 1 (upper, 1 VBlank), 2 (lower, 2), 3 (upper, 0), 4 the end.
TRACE = "\n".join(
    [
        "frametrace 1",
        "why\ttest",
        "frequency\t1000000",
        "phases\tcloth\tVBlank 2D",
        "F 0 1 32768 2 1.0 0 0 0 0 0",
        "F 16700 2 0 2 1.0 0 1000 0 0 0",
        "F 50000 3 32768 2 1.0 0 1500 0 0 500",
        "F 66700 4 0 2 1.0 0 1500 0 0 500",
        "E 4000 W 0 0",
        "E 16000 V 1 30",
        "E 16500 D 0 0",
        "E 16600 R 1 0",
        "E 33000 V 2 40",
        "E 34000 D 0 0",
        "E 36000 W 0 0",
        "E 49000 V 3 20",
        "E 49500 D 0 0",
        "E 49800 R 1 0",
        "S 1000 g 0 1 1",
        "S 20000 g 0 2 2 1",
        "S 25000 g 0 2 2 1",
        "S 55000 g 1 1 1",
        "Y\t1\tkhdays-native.exe\tquick_function\t0\tq.c:1",
        "Y\t2\tkhdays-native.exe\tslow_function\t0\ts.c:1",
        "",
    ]
)


class FrameTraceTest(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.path = Path(self.dir.name) / "frametrace-1.txt"
        self.path.write_text(TRACE, encoding="utf-8")

    def tearDown(self):
        self.dir.cleanup()

    def test_frames_measured(self):
        t = ft.read(str(self.path))
        self.assertEqual([f.number for f in t.frames], [1, 2, 3])
        first, second, third = t.frames
        self.assertTrue(first.upper)
        self.assertFalse(second.upper)
        self.assertEqual((first.vblanks, second.vblanks, third.vblanks), (1, 2, 0))
        self.assertAlmostEqual(first.waiting, 12.6)
        self.assertEqual(first.wakes["VBlank"], 1)
        self.assertAlmostEqual(second.phase_ms[0]["cloth"], 0.5)
        self.assertAlmostEqual(second.phase_ms[1]["VBlank 2D"], 0.5)

    def test_report_names_the_slow_frames_functions(self):
        t = ft.read(str(self.path))
        out = io.StringIO()
        ft.report(t, 2, 10, 5, out)
        text = out.getvalue()
        self.assertIn("lower 2  VBlank:     1 frames", text)
        self.assertIn("slow_function", text)
        self.assertIn("2 in frames of 2+ VBlanks, 2 in quicker ones", text)


if __name__ == "__main__":
    unittest.main()
