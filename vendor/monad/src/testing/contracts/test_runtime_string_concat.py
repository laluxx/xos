"""Regression coverage for rendering an integer inside a String append."""

import os
import subprocess
import tempfile
import unittest
from pathlib import Path

from src.testing.monad_binary import resolve_monad_binary, resolve_runtime_archive


ROOT = Path(__file__).resolve().parents[3]
MONAD = resolve_monad_binary()
RUNTIME = resolve_runtime_archive(MONAD)


class RuntimeStringConcatTests(unittest.TestCase):
    def test_show_integer_can_be_appended_to_a_string(self):
        source_text = (
            "module Main\n\n"
            "define score :: Int 0\n\n"
            "show \"SCORE  \" ++ (show score)\n"
        )

        with tempfile.TemporaryDirectory(prefix="monadc-string-concat-") as td:
            root = Path(td)
            home = root / "home"
            home.mkdir()
            source = root / "case.mon"
            output = root / "case"
            source.write_text(source_text, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_RUNTIME_LIB"] = str(RUNTIME)

            compiled = subprocess.run(
                [str(MONAD), str(source), "-o", str(output)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=30,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout[-5000:])

            ran = subprocess.run(
                [str(output)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=10,
            )

        self.assertEqual(ran.returncode, 0, ran.stdout[-5000:])
        self.assertEqual(ran.stdout, "SCORE  0\n")


if __name__ == "__main__":
    unittest.main()
