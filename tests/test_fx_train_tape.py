"""On the PC, built with emscripten for a 32-bit target and run with node: fx train's tape tracks' trains
(fx train/build_r15_tape.cpp), tests/tape_r15_test.cpp. It needs the base's headers: a checkout of open-field named by
OPEN_FIELD (its module/). Skipped where em++, node or OPEN_FIELD is missing.

  OPEN_FIELD=../open-field python -I -m unittest discover -s tests
"""
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OPEN_FIELD = os.environ.get("OPEN_FIELD", "")


@unittest.skipUnless(shutil.which("em++") and shutil.which("node") and os.path.isdir(os.path.join(OPEN_FIELD, "module")),
                     "needs em++, node and OPEN_FIELD")
class OnThePC(unittest.TestCase):
    def test_tape_tracks_trains(self):
        with tempfile.TemporaryDirectory() as out:
            js = os.path.join(out, "tape_r15_test.js")
            subprocess.run(["em++", "-std=c++11", "-DOP1F_HOST", "-w", "-I", os.path.join(OPEN_FIELD, "module"), "-I", os.path.join(ROOT, "tests"),
                            "-I", os.path.join(ROOT, "shared"), os.path.join(ROOT, "tests", "tape_r15_test.cpp"), "-o", js], check=True, capture_output=True)
            done = subprocess.run(["node", js], capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertIn("fx train tape trains host test: ok", done.stdout)


if __name__ == "__main__":
    unittest.main()
