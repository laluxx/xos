import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path

from src.testing.monad_binary import resolve_monad_binary

ROOT = Path(__file__).resolve().parents[3]
MONAD = resolve_monad_binary()


class TupleCommaTests(unittest.TestCase):
    def test_brace_type_syntax_expands_each_tuple_component(self):
        with tempfile.TemporaryDirectory(prefix="monadc-tuple-type-syntax-") as tmp:
            directory = Path(tmp)
            home = directory / "home"
            home.mkdir()
            source = directory / "TupleType.mon"
            source.write_text(
                "type-syntax {_} Set\n"
                "define split :: {a} -> ({a}, {a})\n"
                "  values -> (values, values)\n",
                encoding="utf-8",
            )
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(home / "core")
            result = subprocess.run(
                [str(MONAD), "--emit-json", str(source)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stdout)
            ast = json.loads(source.with_suffix(".json").read_text(encoding="utf-8"))
            definition = ast[0]["items"]
            self.assertEqual(definition[0]["name"], "define")
            self.assertEqual(
                definition[2]["return_type"],
                "(Set a, Set a)",
            )

    def test_tuple_product_methods_synthesize_and_run(self):
        with tempfile.TemporaryDirectory(prefix="monadc-tuple-synth-") as tmp:
            directory = Path(tmp)
            home = directory / "home"
            home.mkdir()
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE_CACHE"] = str(directory / "core-cache")
            result = subprocess.run(
                [str(MONAD), "test", str(ROOT / "core/prelude/Data/Tuple.mon")],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("Data/Tuple tests passed", result.stdout)

    def test_signature_type_variable_survives_same_named_term_parameter(self):
        with tempfile.TemporaryDirectory(prefix="monadc-type-namespace-") as tmp:
            directory = Path(tmp)
            home = directory / "home"
            home.mkdir()
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(home / "core")
            source = directory / "Namespace.mon"
            for code, expected in (
                ("method keep :: (a -> f) -> f -> f\n  f value -> value\nshow 0\n", "0"),
                ("method higher :: (a -> f c) -> (b -> f d) -> Int\n  f g -> 0\nshow 0\n", "0"),
                (
                    "(define same-name (lambda ([n :: Int] [x :: n]) x))\n"
                    "show (same-name 1 2)\n",
                    "2",
                ),
            ):
                with self.subTest(expected=expected):
                    source.write_text(code, encoding="utf-8")
                    result = subprocess.run(
                        [str(MONAD), str(source), "-o", str(directory / "out")],
                        cwd=directory, env=env, text=True,
                        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
                    )
                    self.assertEqual(result.returncode, 0, result.stderr)
                    run = subprocess.run(
                        [str(directory / "out")],
                        text=True,
                        stdout=subprocess.PIPE,
                        stderr=subprocess.PIPE,
                        check=False,
                    )
                    self.assertEqual(run.returncode, 0, run.stderr)
                    self.assertEqual(run.stdout.strip(), expected)

    def test_unary_tuple_pattern_preserves_nonexhaustive_constructor_rejection(self):
        with tempfile.TemporaryDirectory(prefix="monadc-tuple-partial-") as tmp:
            directory = Path(tmp)
            source = directory / "Partial.mon"
            source.write_text(
                "data Wrapper :: Type -> Type\n"
                "  Wrapped : a -> Wrapper a\n"
                "  Empty : Wrapper a\n"
                "type-syntax (A,) (Wrapper A)\n"
                "reader-syntax Solo\n  |(x,)| Wrapped\n"
                "method unwrap :: (Int,) -> Int\n  (value,) -> value\n"
                "show (unwrap (1,))\n",
                encoding="utf-8",
            )
            home = directory / "home"
            home.mkdir()
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(home / "core")
            result = subprocess.run(
                [str(MONAD), str(source), "-o", str(directory / "out")],
                cwd=directory, env=env, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("non-exhaustive patterns for Wrapper; missing: Empty", result.stderr)

    def test_source_owned_unary_tuple_reader_survives_signature_reparse(self):
        with tempfile.TemporaryDirectory(prefix="monadc-tuple-import-") as tmp:
            directory = Path(tmp)
            (directory / "Owner.mon").write_text(
                "data Solo :: Type -> Type\n  SoloValue : a -> Solo a\n"
                "type-syntax (A,) (Solo A)\n"
                "reader-syntax Solo\n  |(x,)| SoloValue\n"
                "method keep :: (a,) -> (a,)\n  value -> value\n"
                "method un-solo :: (a,) -> a\n  (value,) -> value\n"
                "data Product :: Type -> Type -> Type\n"
                "  Product : a -> b -> Product a b\n"
                "type-syntax (A,B) (Product A B)\n"
                "method keep-pair :: (a, b) -> (a, b)\n  value -> value\n",
                encoding="utf-8",
            )
            source = directory / "Consumer.mon"
            source.write_text(
                "import Owner\n(show (Owner.un-solo (Owner.keep (41,))))\n",
                encoding="utf-8",
            )
            home = directory / "home"
            home.mkdir()
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(home / "core")
            result = subprocess.run(
                [str(MONAD), "--trace=ast", str(source), "-o", str(directory / "out")],
                cwd=directory, env=env, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("(SoloValue 41)", result.stdout)
            run = subprocess.run(
                [str(directory / "out")], text=True,
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
            )
            self.assertEqual(run.returncode, 0, run.stderr)
            self.assertEqual(run.stdout.strip(), "41")

    def trace_ast(self, code: str) -> str:
        with tempfile.TemporaryDirectory(prefix="monadc-tuple-") as tmp:
            tmpdir = Path(tmp)
            source = tmpdir / "TupleComma.mon"
            source.write_text(f"{code}\n", encoding="utf-8")
            home = tmpdir / "home"
            core = home / "core"
            home.mkdir()
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(core)

            proc = subprocess.run(
                [str(MONAD), "--trace=ast", "-o", str(tmpdir / "tuple-out"), str(source)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                check=False,
            )
            self.assertIn("=== desugared AST", proc.stderr)
            self.assertIn("=== end desugared AST ===", proc.stderr)
            return proc.stdout.strip()

    def test_comma_tuple_literal_survives_as_tuple_value(self):
        self.assertEqual(self.trace_ast('(show (1, "x"))'), '(show (1 , "x"))')

    def test_comma_tuple_supports_three_or_more_fields(self):
        self.assertEqual(self.trace_ast("(show (1, 2, 3))"), "(show (1 , 2 , 3))")


if __name__ == "__main__":
    unittest.main()
