"""Regression coverage for Wisp ``type … where`` subset declarations."""

import os
import subprocess
import tempfile
import textwrap
import unittest
from pathlib import Path

from src.testing.monad_binary import resolve_monad_binary


ROOT = Path(__file__).resolve().parents[3]
CORE = ROOT / "core"
MONAD = resolve_monad_binary()


class TypeWhereSyntaxTests(unittest.TestCase):
    def test_authored_raylib_fixture_compiles_without_rewriting_where_blocks(self):
        with tempfile.TemporaryDirectory(prefix="monadc-raylib-where-") as td:
            root = Path(td)
            home = root / "home"
            home.mkdir()
            output = root / "RaylibSnake"
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(CORE)
            result = subprocess.run(
                [str(MONAD), str(ROOT / "how_to/RaylibSnake.mon"), "-o", str(output)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )

        self.assertEqual(result.returncode, 0, result.stdout)

    def test_where_rows_and_columns_compile_with_explicit_and_inferred_subset(self):
        source = textwrap.dedent(
            """
            module Main

            type Key
              where :rows :columns
              up    : 1, 2
              down  <: 2, 3
              left  :> 1, 3
              right :< 3, 4
              other >: 4, 5

            show Key.up
            show Key:columns
            """
        ).strip() + "\n"

        with tempfile.TemporaryDirectory(prefix="monadc-type-where-") as td:
            root = Path(td)
            home = root / "home"
            home.mkdir()
            fixture = root / "case.mon"
            output = root / "case"
            fixture.write_text(source, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(CORE)
            result = subprocess.run(
                [str(MONAD), str(fixture), "-o", str(output)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )

        self.assertEqual(result.returncode, 0, result.stdout)

    def test_where_aliases_work_in_point_free_effectful_guards(self):
        source = textwrap.dedent(
            """
            module Main
            import Data.Set
            type Key
              where :rows :columns
              up : 1, 2
              down : 2, 3

            define pressed :: {a} -> Bool
              keys -> contains? keys 1

            define turn-up :: IO ()
              _ -> ()

            define turn-down :: IO ()
              _ -> ()

            define read-input :: {Key} -io-> ()
              | pressed Key.up -> turn-up
              | pressed Key.down -> turn-down
              _                -> ()

            read-input
            """
        ).strip() + "\n"

        with tempfile.TemporaryDirectory(prefix="monadc-type-where-guard-") as td:
            root = Path(td)
            home = root / "home"
            home.mkdir()
            fixture = root / "case.mon"
            output = root / "case"
            fixture.write_text(source, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(CORE)
            result = subprocess.run(
                [str(MONAD), str(fixture), "-o", str(output)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )

        self.assertEqual(result.returncode, 0, result.stdout)


if __name__ == "__main__":
    unittest.main()
