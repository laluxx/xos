#!/usr/bin/env python3
"""Regression coverage for aliases declared in a Wisp define header."""

import os
import subprocess
import tempfile
import textwrap
import unittest
from pathlib import Path


from src.testing.monad_binary import resolve_monad_binary
ROOT = Path(__file__).resolve().parents[3]
MONAD = resolve_monad_binary()


class WispFunctionAliasSugarTests(unittest.TestCase):
    def test_unicode_identifier_suffix_stays_attached_to_ascii_name(self):
        source = """
            module Main
            define choose :: Int -> Int
              value -> value + 1
            define chooseΣ :: Int -> Int
              value -> value + 2
            show (choose 40)
            show (chooseΣ 40)
        """
        with tempfile.TemporaryDirectory(prefix="monad-wisp-unicode-name-") as tmp:
            work = Path(tmp)
            program = work / "Main.mon"
            output = work / "Main"
            core = work / "core"
            core.mkdir()
            program.write_text(textwrap.dedent(source).lstrip(), encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(work / "home")
            env["MONAD_CORE"] = str(core)
            compiled = subprocess.run(
                [str(MONAD), str(program), "-o", str(output)],
                cwd=work, env=env, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            runtime = subprocess.run(
                [str(output)], cwd=work, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            )
            self.assertEqual(runtime.returncode, 0, runtime.stdout)
            self.assertEqual(runtime.stdout, "41\n42\n")

    def test_method_headers_accept_the_same_multiple_alias_syntax(self):
        source = """
            module Main
            method increment inc plus-one :: Int -> Int
              value -> value + 1
            show (increment 1)
            show (inc 2)
            show (plus-one 3)
        """
        with tempfile.TemporaryDirectory(prefix="monad-wisp-method-alias-") as tmp:
            work = Path(tmp)
            program = work / "Main.mon"
            output = work / "Main"
            core = work / "core"
            core.mkdir()
            program.write_text(textwrap.dedent(source).lstrip(), encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(work / "home")
            env["MONAD_CORE"] = str(core)
            compiled = subprocess.run(
                [str(MONAD), str(program), "-o", str(output)],
                cwd=work, env=env, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            runtime = subprocess.run(
                [str(output)], cwd=work, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            )
            self.assertEqual(runtime.returncode, 0, runtime.stdout)
            self.assertEqual(runtime.stdout, "2\n3\n4\n")

    def test_every_name_before_signature_separator_is_a_callable_alias(self):
        source = """
            module Main
            define increment inc plus-one ∪ :: Int -> Int
              value -> value + 1
            show (increment 1)
            show (inc 2)
            show (plus-one 3)
            show (∪ 4)
        """
        with tempfile.TemporaryDirectory(prefix="monad-wisp-alias-") as tmp:
            work = Path(tmp)
            program = work / "Main.mon"
            output = work / "Main"
            core = work / "core"
            core.mkdir()
            program.write_text(textwrap.dedent(source).lstrip(), encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(work / "home")
            env["MONAD_CORE"] = str(core)
            compiled = subprocess.run(
                [str(MONAD), str(program), "-o", str(output)],
                cwd=work, env=env, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            runtime = subprocess.run(
                [str(output)], cwd=work, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            )
            self.assertEqual(runtime.returncode, 0, runtime.stdout)
            self.assertEqual(runtime.stdout, "2\n3\n4\n5\n")

    def test_constrained_header_accepts_multiple_aliases(self):
        source = """
            import Data.Eq
            module Main
            define same? equivalent? hello wow :: Eq a => a -> a -> Bool
              left right -> (= left right)
            show (same? 2 2)
            show (equivalent? 2 2)
            show (hello 2 2)
            show (wow 2 2)
        """
        with tempfile.TemporaryDirectory(prefix="monad-wisp-alias-import-") as tmp:
            work = Path(tmp)
            program = work / "Main.mon"
            output = work / "Main"
            program.write_text(textwrap.dedent(source).lstrip(), encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(work / "home")
            env["MONAD_CORE"] = str(ROOT / "core")
            compiled = subprocess.run(
                [str(MONAD), str(program), "-o", str(output)],
                cwd=work, env=env, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            runtime = subprocess.run(
                [str(output)], cwd=work, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            )
            self.assertEqual(runtime.returncode, 0, runtime.stdout)
            self.assertEqual(runtime.stdout, "True\nTrue\nTrue\nTrue\n")

    def test_haskell_dollar_alias_declares_right_associative_application(self):
        source = """
            module Main
            define increment :: Int -> Int
              value -> value + 1
            define apply-to |> :: Int -> (Int -> Int) -> Int
              value function -> function value
            ($) = (|>)
            show (increment $ 4)
            show (increment $ 4 + 1)
            show (increment $ increment $ 4)
        """
        with tempfile.TemporaryDirectory(prefix="monad-wisp-dollar-alias-") as tmp:
            work = Path(tmp)
            program = work / "Main.mon"
            output = work / "Main"
            program.write_text(textwrap.dedent(source).lstrip(), encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(work / "home")
            core = work / "core"
            core.mkdir()
            env["MONAD_CORE"] = str(core)
            compiled = subprocess.run(
                [str(MONAD), str(program), "-o", str(output)],
                cwd=work, env=env, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            runtime = subprocess.run(
                [str(output)], cwd=work, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            )
            self.assertEqual(runtime.returncode, 0, runtime.stdout)
            self.assertEqual(runtime.stdout, "5\n6\n6\n")

    def test_function_prelude_exports_haskell_dollar(self):
        source = """
            import Function
            module Main
            show (id $ 4)
        """
        with tempfile.TemporaryDirectory(prefix="monad-wisp-dollar-prelude-") as tmp:
            work = Path(tmp)
            program = work / "Main.mon"
            output = work / "Main"
            program.write_text(textwrap.dedent(source).lstrip(), encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(work / "home")
            env["MONAD_CORE"] = str(ROOT / "core")
            compiled = subprocess.run(
                [str(MONAD), str(program), "-o", str(output)],
                cwd=work, env=env, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            runtime = subprocess.run(
                [str(output)], cwd=work, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            )
            self.assertEqual(runtime.returncode, 0, runtime.stdout)
            self.assertEqual(runtime.stdout, "4\n")

    def test_subject_only_guard_header_binds_names_before_a_range_relation(self):
        source = """
            module Main
            define enum-step-empty :: Int -> Int -> Int -> Int
              start next end
                | (next > start..end) -> 1
                | (next < start..end) -> 1
              _ _ _ -> 0
            show (enum-step-empty 1 2 0)
        """
        with tempfile.TemporaryDirectory(prefix="monad-wisp-range-guard-") as tmp:
            work = Path(tmp)
            program = work / "Main.mon"
            output = work / "Main"
            program.write_text(textwrap.dedent(source).lstrip(), encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(work / "home")
            core = work / "core"
            core.mkdir()
            env["MONAD_CORE"] = str(core)
            compiled = subprocess.run(
                [str(MONAD), str(program), "-o", str(output)],
                cwd=work, env=env, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            runtime = subprocess.run(
                [str(output)], cwd=work, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            )
            self.assertEqual(runtime.returncode, 0, runtime.stdout)
            self.assertEqual(runtime.stdout, "1\n")


if __name__ == "__main__":
    unittest.main()
