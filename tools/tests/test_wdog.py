"""The watchdog's long-gap measure (module/build_r6d_cards.cpp, wdog_gap_ms) on the PC, and its count's width.

  python -I -m unittest discover -s tools/tests -p "test_wdog.py"
"""
import os
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CARDS = os.path.join(ROOT, "module", "build_r6d_cards.cpp")

MAIN = """
int main() {
    const u32 n = 30000u * 100000u;                     // 30 s of SCLK0
    if (wdog_gap_ms(n, n) != 0) return 1;               // kicked a moment ago
    if (wdog_gap_ms(n, n - 2000u * 100000u) != 0) return 2;             // 2000 ms is not over 2000
    if (wdog_gap_ms(n, n - 2001u * 100000u) != 2001) return 3;
    if (wdog_gap_ms(n, n - 12345u * 100000u - 99999u) != 12345) return 4;   // past the cycle counter's 10.7 s
    if (wdog_gap_ms(n, 1) != 29999) return 5;
    if (wdog_gap_ms(n, 0) != 0) return 6;
    return 0;
}
"""


class Watchdog(unittest.TestCase):
    def test_the_count_fits(self):
        with open(CARDS, encoding="utf-8") as f:
            text = f.read()
        ms = int(re.search(r"\bWDOG_MS = (\d+)", text).group(1))
        self.assertEqual(ms, 30000)
        self.assertLess(ms * 100000, 2 ** 32)

    def test_the_gap(self):
        cxx = shutil.which("c++")
        if not cxx:
            self.skipTest("needs a C++ compiler")
        with open(CARDS, encoding="utf-8") as f:
            text = f.read()
        start = text.index("static inline u32 wdog_gap_ms(")
        body = text[start:text.index("\n}\n", start) + 3]
        with tempfile.TemporaryDirectory() as out:
            src, exe = os.path.join(out, "t.cpp"), os.path.join(out, "t")
            with open(src, "w") as f:
                f.write("typedef unsigned int u32;\n" + body + MAIN)
            subprocess.run([cxx, "-std=c++17", src, "-o", exe], check=True, capture_output=True, timeout=60)
            self.assertEqual(subprocess.run([exe], timeout=10).returncode, 0)


if __name__ == "__main__":
    unittest.main()
