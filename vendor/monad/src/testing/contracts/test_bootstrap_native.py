"""Real stage-zero builds and native execution, independent of mocked bootstrap tests."""

import os
from pathlib import Path
import platform
import subprocess
import sys
import tempfile
import unittest

from src.testing.monad_binary import resolve_monad_binary


ROOT = Path(__file__).resolve().parents[3]
MONAD = resolve_monad_binary()


def native_environment():
    env = os.environ.copy()
    env["MONAD_CORE"] = str(ROOT / "core")
    includes = str(ROOT / "src" / "embed" / "include")
    env["CPATH"] = includes + (os.pathsep + env["CPATH"] if env.get("CPATH") else "")
    return env


class RuntimeProcessContracts(unittest.TestCase):
    def test_native_main_exposes_arguments_and_checked_text_io(self):
        with tempfile.TemporaryDirectory(prefix="monadc-process-io-") as td:
            work = Path(td)
            source = work / "Main.mon"
            binary = work / "program"
            incoming = work / "input file.txt"
            outgoing = work / "output file.txt"
            incoming.write_text("payload", encoding="utf-8")
            source.write_text('''module Main
include <monad/process.h>
define argument :: Int -foreign-> String
  index -> monad_process_argument index
show (monad_process_argument_count)
show (argument 1)
define [text :: String] ""
show (monad_text_read_file (argument 2) 4096 (&text))
show text
show (monad_text_write_file (argument 3) text)
''', encoding="utf-8")
            built = subprocess.run([str(MONAD), str(source), "-o", str(binary)],
                                   cwd=ROOT, env=native_environment(), text=True,
                                   capture_output=True, timeout=120)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([str(binary), "argument with spaces", str(incoming), str(outgoing)],
                                 env=native_environment(), text=True, capture_output=True, timeout=10)
            self.assertEqual(ran.returncode, 0, ran.stderr)
            self.assertEqual(ran.stdout, "4\nargument with spaces\n0\npayload\n0\n")
            self.assertEqual(outgoing.read_text(), "payload")


@unittest.skipUnless(sys.platform.startswith("linux") and
                     platform.machine().lower() in {"x86_64", "amd64"},
                     "the experimental word backend targets Linux x86-64")
class NativeBootstrapCompilerContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.workspace = tempfile.TemporaryDirectory(prefix="monadc-native-bootstrap-")
        cls.work = Path(cls.workspace.name)
        cls.compiler = cls.work / "monadc-stage1"
        cls.env = native_environment()
        built = subprocess.run(
            [str(MONAD), str(ROOT / "core/Compiler/Driver/Cli.mon"), "-o", str(cls.compiler)],
            cwd=ROOT, env=cls.env, text=True, capture_output=True, timeout=180)
        if built.returncode:
            cls.workspace.cleanup()
            raise AssertionError("stage-one compiler build failed:\n" + built.stdout + built.stderr)

    @classmethod
    def tearDownClass(cls):
        cls.workspace.cleanup()

    def compile_program(self, source, name="Program", env=None):
        program = self.work / f"{name}.mon"
        binary = self.work / name
        program.write_text(source, encoding="utf-8")
        result = subprocess.run([str(self.compiler), str(program), "-o", str(binary)],
                                cwd=self.work, env=env or self.env, text=True,
                                capture_output=True, timeout=30)
        return result, binary

    def test_compiles_different_constants_into_native_executables(self):
        for number in (7, 42, 99):
            with self.subTest(number=number):
                built, binary = self.compile_program(
                    f"module Example where\nmain : Signed64\nmain = {number}\n", f"Constant{number}")
                self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                self.assertEqual(binary.read_bytes()[:4], b"\x7fELF")
                ran = subprocess.run([str(binary)], timeout=5)
                self.assertEqual(ran.returncode, number)

    def test_compiles_calls_nested_arithmetic_and_negative_literals(self):
        built, binary = self.compile_program(
            "module Example where\nanswer : Signed64 -> Signed64 -> Signed64\n"
            "answer x y = sub(mul(x, y), negate(-3))\n"
            "main : Signed64\nmain = answer(5, 9)\n", "Call")
        self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
        self.assertEqual(subprocess.run([str(binary)], timeout=5).returncode, 42)

    def test_quotes_file_paths_for_the_assembler(self):
        built, binary = self.compile_program(
            "module Example where\nmain : Signed64\nmain = 23\n", "a space and ' quote")
        self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
        self.assertEqual(subprocess.run([str(binary)], timeout=5).returncode, 23)

    def test_rejects_invalid_source_without_publishing_an_executable(self):
        for text in (
            "module Example where\nmain : UnsupportedType\nmain = 42\n",
            "module Example where\nmain : Signed64\nmain = absent(42)\n",
        ):
            with self.subTest(text=text):
                built, binary = self.compile_program(text, "Rejected")
                self.assertNotEqual(built.returncode, 0)
                self.assertFalse(binary.exists())

    def test_missing_input_is_a_reported_failure(self):
        result = subprocess.run([str(self.compiler), str(self.work / "absent.mon"),
                                 "-o", str(self.work / "absent")],
                                env=self.env, capture_output=True, text=True, timeout=5)
        self.assertNotEqual(result.returncode, 0)
        self.assertFalse((self.work / "absent").exists())

    def test_compilation_does_not_require_stage_zero_or_core_source_at_runtime(self):
        env = self.env.copy()
        env["MONAD_BINARY"] = str(self.work / "no-stage-zero")
        env["MONAD_CORE"] = str(self.work / "no-core-source")
        built, binary = self.compile_program(
            "module Detached where\nmain : Signed64\nmain = 37\n", "Detached", env=env)
        self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
        self.assertEqual(subprocess.run([str(binary)], timeout=5).returncode, 37)

    def test_six_argument_call_uses_the_native_register_abi(self):
        source = "module Six where\nsix : " + " -> ".join(["Signed64"] * 7)
        source += "\nsix a b c d e f = add(add(add(a, b), add(c, d)), add(e, f))\n"
        source += "main : Signed64\nmain = six(1, 2, 3, 4, 5, 6)\n"
        built, binary = self.compile_program(source, "Six")
        self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
        self.assertEqual(subprocess.run([str(binary)], timeout=5).returncode, 21)

    def test_missing_assembler_is_failure(self):
        env = self.env.copy()
        env["PATH"] = str(self.work / "no-toolchain")
        built, binary = self.compile_program(
            "module Example where\nmain : Signed64\nmain = 42\n", "NoAssembler", env=env)
        self.assertNotEqual(built.returncode, 0)
        self.assertFalse(binary.exists())

    def test_negative_and_bitwise_expressions_execute(self):
        for expression, expected in (("-7", 249),
                                     ("bitXor(bitAnd(15, 6), bitOr(8, 1))", 15)):
            with self.subTest(expression=expression):
                built, binary = self.compile_program(
                    "module Bits where\nmain : Signed64\nmain = " + expression + "\n", "Bits")
                self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                self.assertEqual(subprocess.run([str(binary)], timeout=5).returncode, expected)

    def test_version_and_usage_are_observable(self):
        version = subprocess.run([str(self.compiler), "--version"], text=True,
                                 capture_output=True, timeout=5)
        self.assertEqual(version.returncode, 0, version.stdout + version.stderr)
        self.assertIn("experimental Linux x86-64", version.stdout)
        usage = subprocess.run([str(self.compiler)], text=True,
                               capture_output=True, timeout=5)
        self.assertNotEqual(usage.returncode, 0)
        self.assertIn("usage:", usage.stdout)

    def test_current_compiler_source_is_rejected_as_a_self_rebuild(self):
        stage_two = self.work / "monadc-stage2"
        result = subprocess.run(
            [str(self.compiler), str(ROOT / "core/Compiler/Driver/Cli.mon"), "-o", str(stage_two)],
            text=True, capture_output=True, timeout=30)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("outside the textual word subset", result.stdout)
        self.assertFalse(stage_two.exists())


if __name__ == "__main__":
    unittest.main()
