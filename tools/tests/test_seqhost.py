"""The sequencers hosted by a sequencer (module/build_r6_seq.cpp, base 46h) on the PC: tools/tests/host/seqhost_test.cpp,
the sequencer unit itself over tools/tests/host/mock_seq_r5.h and driven by seq_sim_r5.h, built with emscripten for a
32-bit target and run with node. Skipped where either tool is missing."""
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOST = os.path.join(ROOT, "tools", "tests", "host")


@unittest.skipUnless(shutil.which("em++") and shutil.which("node"), "needs em++ and node")
class SeqHost(unittest.TestCase):
    def test_a_sequencer_hosts_another(self):
        with tempfile.TemporaryDirectory() as out:
            js = os.path.join(out, "seqhost_test.js")
            subprocess.run(["em++", "-std=c++11", "-DOP1F_HOST", "-I", os.path.join(ROOT, "module"), "-I", HOST,
                            os.path.join(HOST, "seqhost_test.cpp"), "-o", js], check=True, capture_output=True)
            done = subprocess.run(["node", js], capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertIn("seqhost host test: ok", done.stdout)


if __name__ == "__main__":
    unittest.main()
