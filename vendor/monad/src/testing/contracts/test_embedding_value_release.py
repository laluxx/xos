"""Completion-sized value graphs release without recursive C stack growth."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[3]


class ValueReleaseTests(unittest.TestCase):
    def test_small_stack_and_balanced_allocator(self):
        subprocess.run(["./make", "libmonad-embed.a"], cwd=ROOT, check=True,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        with tempfile.TemporaryDirectory(prefix="monad-value-release-") as temp:
            binary = Path(temp) / "release"
            subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                            "-I", str(ROOT / "src/embed/include"),
                            str(ROOT / "src/embed/tests/value_release_regression.c"),
                            str(ROOT / "libmonad-embed.a"), "-pthread", "-o", str(binary)],
                           check=True, capture_output=True)
            result = subprocess.run([str(binary)], capture_output=True, text=True,
                                    timeout=30)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout, "value release regressions passed\n")


if __name__ == "__main__":
    unittest.main()
