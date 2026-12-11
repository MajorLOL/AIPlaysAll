"""The shinies of the last day (battle_nav.storage_tiles, gamebot.new_shinies): the tiles of the search
'shiny&age0' of the storage and which of them were not told yet.
Run: python3 -m unittest discover -s tests"""
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
os.environ.setdefault("HOME", tempfile.mkdtemp())
import battle_nav as BN  # noqa: E402
try:
    import gamebot as G
except Exception:  # noqa: BLE001
    G = None


def line(words):
    return (" ".join(w for w, _x, _y in words), words[0][1], words[0][2], list(words))


class StorageTiles(unittest.TestCase):
    def test_grid(self):
        lines = [line([("SHINY&AGE0", 540, 330)]),
                 line([("CP1234", 200, 640), ("CP", 500, 640), ("567", 570, 640), ("CP88", 900, 640)]),
                 line([("PIDGEY", 200, 960), ("RATTATA", 540, 962)]),
                 line([("CP2011", 200, 1090)]), line([("MAGIKARP", 205, 1410)])]
        self.assertEqual(BN.storage_tiles(lines, 1080, 2340),
                         [("PIDGEY", 1234), ("RATTATA", 567), ("", 88), ("MAGIKARP", 2011)])

    def test_nothing_above_the_tiles(self):
        lines = [line([("CP1234", 200, 200)]), line([("PIDGEY", 200, 500)])]
        self.assertEqual(BN.storage_tiles(lines, 1080, 2340), [])

    def test_empty(self):
        self.assertEqual(BN.storage_tiles([], 1080, 2340), [])


@unittest.skipIf(G is None, "gamebot.py cannot be imported here")
class NewShinies(unittest.TestCase):
    def test_first_and_again(self):
        fresh, seen = G.new_shinies([("PIDGEY", 1234)], {}, 1000.0)
        self.assertEqual(fresh, [("PIDGEY", 1234)])
        fresh, seen = G.new_shinies([("PIDGEY", 1234), ("RATTATA", 567)], seen, 2000.0)
        self.assertEqual(fresh, [("RATTATA", 567)])
        self.assertEqual(set(seen), {"PIDGEY|1234", "RATTATA|567"})

    def test_old_ones_forgotten(self):
        _fresh, seen = G.new_shinies([], {"PIDGEY|1234": 0.0}, 4 * 86400.0)
        self.assertEqual(seen, {})


if __name__ == "__main__":
    unittest.main()
