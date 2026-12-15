"""Cycle 38 dynamic-value invariants: dispatch-safe hooks and long-list equality."""

from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[3]
ATOM = ROOT / (
    "src/testing/contracts/fixtures/embedding/branches/dynamic-values/"
    "atom.embedding.38.dynamic-values.dispatch-safety"
)


class DynamicDispatchTests(unittest.TestCase):
    def test_hook_replacement_and_long_list_equality(self):
        subprocess.run(["./make", "libmonad-embed.a"], cwd=ROOT, check=True,
                       text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        with tempfile.TemporaryDirectory(prefix="monadc-dynamic-dispatch-") as directory:
            executable = Path(directory) / "host"
            built = subprocess.run(
                ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                 "-I", str(ROOT / "src/embed/include"),
                 str(ATOM / "host.c"), str(ROOT / "libmonad-embed.a"),
                 "-pthread", "-o", str(executable)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.assertEqual(built.returncode, 0, built.stdout)
            ran = subprocess.run([str(executable)], cwd=ROOT, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.assertEqual(ran.returncode, 0, ran.stdout)
            self.assertEqual(ran.stdout, (ATOM / "stdout").read_text())


if __name__ == "__main__":
    unittest.main()
