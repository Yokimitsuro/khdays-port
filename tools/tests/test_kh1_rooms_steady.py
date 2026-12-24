"""The generators' even cuts (tools/hd/kh1_rooms/steady.py): the same however a triangulator cut them."""

import random
import sys
import unittest
from pathlib import Path

try:
    import numpy as np
except ImportError:
    np = None

HERE = Path(__file__).resolve().parents[1] / "hd" / "kh1_rooms"


@unittest.skipIf(np is None, "numpy is not installed")
class SteadyTest(unittest.TestCase):
    def setUp(self):
        sys.path.insert(0, str(HERE))
        import steady

        self.steady = steady
        self.addCleanup(sys.path.remove, str(HERE))

    def test_squares_cut_either_way(self):
        wide, deep = 9, 7
        places = [(x * 0.7, z * 0.7) for z in range(deep) for x in range(wide)]
        made = set()
        for seed in range(8):
            rng = random.Random(seed)
            faces = []
            for z in range(deep - 1):
                for x in range(wide - 1):
                    a, b, c, d = (n + z * wide + x for n in (0, 1, wide + 1, wide))
                    faces += [(a, b, c), (a, c, d)] if rng.random() < 0.5 else [(b, d, a), (b, d, c)]
            rng.shuffle(faces)
            moved = [(x + rng.uniform(-1e-12, 1e-12), z) for x, z in places]
            made.add(self.steady.even_cuts(moved, faces).tobytes())
        self.assertEqual(len(made), 1)

    def test_many_on_one_circle(self):
        n = 12
        places = [(5 * np.cos(t), 5 * np.sin(t)) for t in np.arange(n) * 2 * np.pi / n]
        fans = [[(f, (f + k) % n, (f + k + 1) % n) for k in range(1, n - 1)] for f in range(n)]
        made = {self.steady.even_cuts(places, fan).tobytes() for fan in fans}
        self.assertEqual(made, {self.steady.even_cuts(places, fans[0]).tobytes()})
        self.assertTrue((self.steady.even_cuts(places, fans[5])[:, 0] == 0).all())

    def test_an_uneven_cut_stays(self):
        kite = [(0, 0), (4, -1), (5, 0), (4, 1)]
        cut = self.steady.even_cuts(kite, [(1, 3, 0), (1, 2, 3)])
        self.assertEqual(cut.tolist(), [[0, 1, 3], [1, 2, 3]])

    def test_rounding(self):
        self.assertEqual(self.steady.fine(np.float64(0.1 + 0.2)), self.steady.fine(np.float64(0.3)))
        self.assertEqual(str(self.steady.fine(np.float64(-1e-17))), "0.0")
        self.assertAlmostEqual(float(self.steady.digits(np.float64(1.2345e-14))) / 1.2345e-14, 1, places=9)


if __name__ == "__main__":
    unittest.main()
