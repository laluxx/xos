#!/usr/bin/env python3
"""Regression coverage for constructor patterns nested in cons spines."""

import os
import subprocess
import tempfile
import textwrap
import unittest
from pathlib import Path

from src.testing.monad_binary import resolve_monad_binary

ROOT = Path(__file__).resolve().parents[3]
MONAD = resolve_monad_binary()


class ConstructorConsPatternTests(unittest.TestCase):
    def test_mutual_function_declarations_are_recursive(self):
        with tempfile.TemporaryDirectory(prefix="monad-mutual-functions-") as tmp:
            work = Path(tmp)
            source = work / "MutualFunctions.mon"
            output = work / "MutualFunctions"
            source.write_text(
                textwrap.dedent(
                    """
                    import Builtin.Bool
                    import Builtin.Nat
                    module MutualFunctions []
                    mutual
                      even? : Nat → Bool
                      even? zero = True
                      even? (suc n) = odd? n
                      odd? : Nat → Bool
                      odd? zero = False
                      odd? (suc n) = even? n
                    show (even? 12)
                    """
                ).lstrip(),
                encoding="utf-8",
            )
            env = os.environ.copy()
            env["HOME"] = str(work / "home")
            env["MONAD_CORE"] = str(ROOT / "core")
            compiled = subprocess.run(
                [str(MONAD), str(source), "-o", str(output)],
                cwd=work,
                env=env,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            ran = subprocess.run(
                [str(output)],
                cwd=work,
                env=env,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
            )
            self.assertEqual(ran.returncode, 0, ran.stdout)
            self.assertEqual(ran.stdout, "True\n")

    def test_typed_declaration_after_function_body_is_not_another_clause(self):
        with tempfile.TemporaryDirectory(prefix="monad-typed-boundary-") as tmp:
            work = Path(tmp)
            source = work / "TypedBoundary.mon"
            output = work / "TypedBoundary"
            source.write_text(
                textwrap.dedent(
                    """
                    module TypedBoundary []
                    consume : Int → Int
                    consume value = consume-helper value
                    consume-helper : Int → Int
                    consume-helper value = value + 1
                    show (consume 41)
                    """
                ).lstrip(),
                encoding="utf-8",
            )
            env = os.environ.copy()
            env["HOME"] = str(work / "home")
            env["MONAD_CORE"] = str(ROOT / "core")
            compiled = subprocess.run(
                [str(MONAD), str(source), "-o", str(output)],
                cwd=work,
                env=env,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            ran = subprocess.run(
                [str(output)],
                cwd=work,
                env=env,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
            )
            self.assertEqual(ran.returncode, 0, ran.stdout)
            self.assertEqual(ran.stdout, "42\n")

    def test_typed_function_accepts_multiline_equation_head(self):
        with tempfile.TemporaryDirectory(prefix="monad-multiline-equation-") as tmp:
            work = Path(tmp)
            source = work / "MultilineEquation.mon"
            output = work / "MultilineEquation"
            source.write_text(
                textwrap.dedent(
                    """
                    module MultilineEquation []
                    add : Int → Int → Int
                    add left
                      right =
                        left + right
                    show (add 19 23)
                    """
                ).lstrip(),
                encoding="utf-8",
            )
            env = os.environ.copy()
            env["HOME"] = str(work / "home")
            env["MONAD_CORE"] = str(ROOT / "core")
            compiled = subprocess.run(
                [str(MONAD), str(source), "-o", str(output)],
                cwd=work,
                env=env,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            ran = subprocess.run(
                [str(output)],
                cwd=work,
                env=env,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
            )
            self.assertEqual(ran.returncode, 0, ran.stdout)
            self.assertEqual(ran.stdout, "42\n")

    def test_tuple_pattern_can_head_a_cons_pattern(self):
        with tempfile.TemporaryDirectory(prefix="monad-tuple-cons-pattern-") as tmp:
            work = Path(tmp)
            source = work / "TuplePattern.mon"
            source.write_text(
                textwrap.dedent(
                    """
                    import Builtin.List
                    module TuplePattern []
                    first-fields : List (Int, Int) → List Int
                    first-fields [] = []
                    first-fields ((first, _) ∷ rest) =
                      first ∷ first-fields rest
                    """
                ).lstrip(),
                encoding="utf-8",
            )
            env = os.environ.copy()
            env["HOME"] = str(work / "home")
            env["MONAD_CORE"] = str(ROOT / "core")
            checked = subprocess.run(
                [str(MONAD), "check", str(source)],
                cwd=work,
                env=env,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
            )
            self.assertEqual(checked.returncode, 0, checked.stdout)

    def test_nested_constructor_pattern_in_cons_spine(self):
        with tempfile.TemporaryDirectory(prefix="monad-cons-pattern-") as tmp:
            work = Path(tmp)
            source = work / "Main.mon"
            output = work / "Main"
            source.write_text(
                textwrap.dedent(
                    """
                    import Builtin.List
                    module Main []
                    data Item
                      = Register Int Int
                      | Spill Int
                    count-registers : List Item → Int
                    count-registers [] = 0
                    count-registers (Register _ _ ∷ rest) = 1 + count-registers rest
                    count-registers (_ ∷ rest) = count-registers rest
                    show (count-registers [Register 1 2, Spill 3, Register 4 5])
                    """
                ).lstrip(),
                encoding="utf-8",
            )
            env = os.environ.copy()
            env["HOME"] = str(work / "home")
            env["MONAD_CORE"] = str(ROOT / "core")
            compiled = subprocess.run(
                [str(MONAD), str(source), "-o", str(output)],
                cwd=work,
                env=env,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            ran = subprocess.run(
                [str(output)],
                cwd=work,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
            )
            self.assertEqual(ran.returncode, 0, ran.stdout)
            self.assertEqual(ran.stdout, "2\n")


if __name__ == "__main__":
    unittest.main()
