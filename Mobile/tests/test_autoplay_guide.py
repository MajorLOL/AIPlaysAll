"""The guide to Auto play (docs/GO-AUTOPLAY.md and docs/GO-AUTOPLAY-STEPS.md) is made by tools/autoplay_guide.py
from the bot itself: every step's log lines, functions and pictures are in the code, every picture the code saves
belongs to a step, and the pages in the repository are what the script makes now.
Run: python3 -m unittest discover -s tests"""
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(os.path.dirname(HERE), "tools")
sys.path.insert(0, TOOLS)

import autoplay_guide as AG  # noqa: E402


class AutoplayGuide(unittest.TestCase):
    def test_steps_match_the_code(self):
        problems = AG.Code().problems()
        self.assertEqual(problems, [], "\n".join(problems))

    def test_pages_are_up_to_date(self):
        run = subprocess.run([sys.executable, os.path.join(TOOLS, "autoplay_guide.py"), "--check"],
                             capture_output=True, text=True)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr + "\nRun Mobile/tools/autoplay_guide.py.")

    def test_options_come_from_the_program(self):
        names = [n for n, _, _ in AG.program_options()]
        for name in ("SPIN_ON", "CATCH_ON", "GIFTS_OPEN", "BAG_CLEAN", "KEEP_POTION", "SCHEDULE_ON"):
            self.assertIn(name, names)
        defaults = {n: d for n, _, d in AG.program_options()}
        self.assertEqual(defaults["SPIN_ON"], "on")
        self.assertEqual(defaults["KEEP_POKE"], "400")

    def test_local_page_shows_the_pictures_of_a_step(self):
        with tempfile.TemporaryDirectory() as folder:
            os.makedirs(os.path.join(folder, "pictures"))
            for name in ("g_bag_discard_1.png", "g_bag_discard_2.png", "g_look1.png", "g_tag_done.png"):
                open(os.path.join(folder, "pictures", name), "wb").close()
            out = AG.local_page(folder)
            with open(out, encoding="utf-8") as f:
                page = f.read()
            self.assertIn('src="pictures/g_bag_discard_2.png"', page)
            self.assertIn('src="pictures/g_look1.png"', page)
            self.assertNotIn("g_tag_done.png", page)        # not a picture of Auto play


if __name__ == "__main__":
    unittest.main()
