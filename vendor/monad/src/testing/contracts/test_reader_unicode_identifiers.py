#!/usr/bin/env python3
"""Regression coverage for Unicode identifier continuations."""

import os
import subprocess
import tempfile
import unittest
from pathlib import Path

from src.testing.monad_binary import resolve_monad_binary


MONAD = resolve_monad_binary()


class ReaderUnicodeIdentifierTests(unittest.TestCase):
    def test_subscript_digits_remain_part_of_identifier(self):
        with tempfile.TemporaryDirectory(prefix="monad-unicode-identifier-") as tmp:
            root = Path(tmp)
            source = root / "Main.mon"
            executable = root / "program"
            core = root / "core"
            core.mkdir()
            source.write_text(
                "module Main\n\n"
                "define answer₀ :: Int\n"
                "  42\n\n"
                "show answer₀\n",
                encoding="utf-8",
            )
            env = os.environ.copy()
            env["HOME"] = str(root / "home")
            env["MONAD_CORE"] = str(core)

            compiled = subprocess.run(
                [str(MONAD), str(source), "-o", str(executable)],
                cwd=root,
                env=env,
                text=True,
                encoding="utf-8",
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout[-4000:])

            executed = subprocess.run(
                [str(executable)],
                cwd=root,
                env=env,
                text=True,
                encoding="utf-8",
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(executed.returncode, 0, executed.stdout[-4000:])
            self.assertEqual(executed.stdout, "42\n")


if __name__ == "__main__":
    unittest.main()
