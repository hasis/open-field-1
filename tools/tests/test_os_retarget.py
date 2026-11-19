"""tools/os_retarget.py's rewriting of addresses, on text alone (no firmware needed).

  python -I -m unittest discover -s tools/tests -p "test_os_retarget.py"
"""
import importlib.util
import os
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
spec = importlib.util.spec_from_file_location("os_retarget", os.path.join(ROOT, "tools", "os_retarget.py"))
os_retarget = importlib.util.module_from_spec(spec)
spec.loader.exec_module(os_retarget)

MAP = {0x8c0b23a4: 0x8c0b2b84, 0x0801b7f8: 0x0801b804, 0x8d2e36cc: 0x8d2e4234}


class Rewrite(unittest.TestCase):
    def test_whole_addresses(self):
        missed = {}
        out = os_retarget.rewrite_text("#define X ((void*)0x8d2e36ccu) /* and 0x8c0b23a4 */ 0x8fffffff", MAP, missed, "f")
        self.assertIn("0x8d2e4234u", out)
        self.assertIn("0x8c0b2b84", out)
        self.assertIn(0x8fffffff, missed)                     # not in the map: listed, left as it is

    def test_case_and_width_kept(self):
        self.assertEqual(os_retarget.rewrite_text("0x8D2E36CC", MAP, {}, "f"), "0x8D2E4234")

    def test_halves(self):
        # the bug the first 1.7.3 start met: a load of an address in two halves, which no whole-address rewrite sees
        src = "    R0.H = 0x8c0b;\n    R0.L = 0x23a4;                      /* the displaced load */\n    P1.H = 0x0801;\n    P1.L = 0xb7f8;\n"
        out = os_retarget.rewrite_halves(src, MAP)
        self.assertIn("R0.H = 0x8c0b;", out)
        self.assertIn("R0.L = 0x2b84;", out)
        self.assertIn("P1.L = 0xb804;", out)

    def test_halves_of_other_registers_left(self):
        src = "    R0.H = 0x8c0b;\n    R1.L = 0x23a4;\n"
        self.assertEqual(os_retarget.rewrite_halves(src, MAP), src)


if __name__ == "__main__":
    unittest.main()
