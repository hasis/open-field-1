"""On the PC, built with emscripten for a 32-bit target and run with node (skipped where either is missing): the base's
files per tape (module/build_r7_tapes.cpp, base 31), tools/tests/host/tapes_test.cpp; and tape train 11's value
(module/build_t_tape.cpp), tools/tests/host/tapetrain_test.cpp."""
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


@unittest.skipUnless(shutil.which("em++") and shutil.which("node"), "needs em++ and node")
class OnThePC(unittest.TestCase):
    def run_host(self, name):
        with tempfile.TemporaryDirectory() as out:
            js = os.path.join(out, name + ".js")
            subprocess.run(["em++", "-std=c++11", "-DOP1F_HOST", "-I", os.path.join(ROOT, "module"), "-I", os.path.join(ROOT, "tools", "tests", "host"),
                            os.path.join(ROOT, "tools", "tests", "host", name + ".cpp"), "-o", js], check=True, capture_output=True)
            done = subprocess.run(["node", js], capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stderr)
        return done.stdout

    def test_copies_and_deletes_follow_the_tapes(self):
        self.assertIn("tapes host test: ok", self.run_host("tapes_test"))

    def test_tape_train_value_goes_and_comes_back(self):
        self.assertIn("tape train value host test: ok", self.run_host("tapetrain_test"))


if __name__ == "__main__":
    unittest.main()
