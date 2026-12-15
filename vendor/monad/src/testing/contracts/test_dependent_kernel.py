#!/usr/bin/env python3
"""Compiler-boundary contracts for dependent conversion and opaque functions."""

from __future__ import annotations

import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path

from src.testing.monad_binary import resolve_monad_binary

ROOT = Path(__file__).resolve().parents[3]
LINK_METADATA = ROOT / "build" / "bin" / "monad.cmd.json"
KERNEL_FIXTURE = (
    ROOT / "src" / "testing" / "contracts" / "fixtures"
    / "dependent_kernel_contract.c"
)


def build_dependent_kernel_contract(directory: Path) -> Path:
    metadata = json.loads(LINK_METADATA.read_text(encoding="utf-8"))
    command = metadata["command"]
    output_index = command.index("-o")
    main_objects = [
        index for index, item in enumerate(command)
        if Path(item).name == "main.o"
    ]
    if len(main_objects) != 1:
        raise AssertionError("generated compiler link command must contain one main.o")

    object_file = directory / "dependent_kernel_contract.o"
    executable = directory / "dependent_kernel_contract"
    compile_command = [
        item for item in command[:output_index]
        if item != "-rdynamic"
    ]
    compile_command.extend(
        ["-c", str(KERNEL_FIXTURE), "-o", str(object_file)]
    )
    compiled = subprocess.run(
        compile_command,
        cwd=ROOT,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        check=False,
    )
    if compiled.returncode:
        raise AssertionError(f"dependent kernel contract compilation failed:\n{compiled.stdout}")

    compiler_objects = [
        Path(item) for item in command
        if item.endswith(".o") and Path(item).is_file()
    ]
    dependent_object = next(
        (item for item in compiler_objects if item.name == "dep.o"), None
    )
    compiler_archive = ROOT / "build" / "lib" / "libmonad-compiler.a"
    runtime_archive = ROOT / "build" / "lib" / "libmonad.a"
    if not dependent_object or not compiler_archive.is_file() or not runtime_archive.is_file():
        raise AssertionError("dependent checker build objects or archives are missing")
    link_libraries = [
        item for item in command[output_index + 2:]
        if item.startswith(("-l", "-L", "-Wl,"))
    ]
    link_command = [
        command[0], "-rdynamic", str(object_file), str(dependent_object),
        str(compiler_archive), str(runtime_archive), *link_libraries,
        "-lpthread", "-lm", "-o", str(executable),
    ]
    linked = subprocess.run(
        link_command,
        cwd=ROOT,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        check=False,
    )
    if linked.returncode:
        raise AssertionError(f"dependent kernel contract link failed:\n{linked.stdout}")
    return executable


class DependentKernelContract(unittest.TestCase):
    def test_implicit_indexed_constructor_binder_is_scoped(self):
        monad = resolve_monad_binary()
        source = """\
module HigherOrderIndexContract []
data Shape :: Type
  End : Shape
  ShapeExt : (Int → Shape) → Shape
data Input :: Shape → Type
  Base : Input End
  More : {continuation : Int → Shape} → (index : Int) → Input (continuation index) → Input (ShapeExt continuation)
shape : Shape
shape = ShapeExt (lambda (index) End)
input : Input shape
input = More 0 Base
"""
        with tempfile.TemporaryDirectory(prefix="monadc-indexed-binder-") as temp:
            directory = Path(temp)
            path = directory / "HigherOrderIndexContract.mon"
            path.write_text(source, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = temp
            env["MONAD_CORE"] = str(ROOT / "core")
            accepted = subprocess.run(
                [str(monad), "check", str(path)],
                cwd=directory,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(accepted.returncode, 0, accepted.stdout)

            path.write_text(
                source.replace("input : Input shape", "input : Input End"),
                encoding="utf-8",
            )
            rejected = subprocess.run(
                [str(monad), "check", str(path)],
                cwd=directory,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
        self.assertNotEqual(rejected.returncode, 0, rejected.stdout)
        self.assertIn("error[MON-", rejected.stdout)

    def test_unicode_binary_equations_execute(self):
        monad = resolve_monad_binary()
        source = """\
module UnicodeEquationContract []

_⊞_ : Int → Int → Int
x ⊞ y = x + y

δouble : Int → Int
δouble x = x + x

(define cons-tail (list 7))

(tests
  (assert-eq (_⊞_ 19 23) 42 "binary equation binds both operands")
  (assert-eq (δouble 21) 42 "Unicode identifier remains one binding")
  (assert-eq (nth [(_⊞_ 19 23)|[7]] 0) 42 "cons accepts computed head")
  (assert-eq (nth [(_⊞_ 19 23)|cons-tail] 1) 7 "adjacent bar preserves tail"))
"""
        with tempfile.TemporaryDirectory(prefix="monadc-unicode-equations-") as temp:
            directory = Path(temp)
            path = directory / "UnicodeEquationContract.mon"
            path.write_text(source, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = temp
            env.setdefault("MONAD_CORE", str(ROOT / "core"))
            result = subprocess.run(
                [str(monad), "test", str(path)],
                cwd=directory,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_constructor_group_binder_expands_to_each_runtime_field(self):
        monad = resolve_monad_binary()
        source = """\
module GroupedConstructorContract []

data Packed :: Type
  PackFive : (first second : Int) -> (third : Int) -> Int -> Int -> Packed

define packed-last :: Packed -> Int
  (PackFive first second third fourth fifth) -> fifth

show (packed-last (PackFive 1 2 3 4 5))
"""
        with tempfile.TemporaryDirectory(
            prefix="monadc-grouped-constructor-"
        ) as temp:
            directory = Path(temp)
            path = directory / "GroupedConstructorContract.mon"
            output = directory / "GroupedConstructorContract"
            core = directory / "core"
            core.mkdir()
            path.write_text(source, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = temp
            env["MONAD_CORE"] = str(core)
            compiled = subprocess.run(
                [str(monad), str(path), "-o", str(output)],
                cwd=directory,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            runtime = subprocess.run(
                [str(output)],
                cwd=directory,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "5\n")

    def test_kernel_conversion_universe_and_meta_contracts(self):
        if not LINK_METADATA.is_file():
            self.fail("build the compiler before running the dependent kernel contract")
        with tempfile.TemporaryDirectory(prefix="monadc-dependent-kernel-") as temp:
            executable = build_dependent_kernel_contract(Path(temp))
            result = subprocess.run(
                [str(executable)],
                cwd=ROOT,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_opaque_definition_remains_executable(self):
        monad = resolve_monad_binary()
        if not monad.is_file():
            self.fail(f"compiler binary is unavailable: {monad}")
        source = """\
(module OpaqueFunctionContract [])
(opaque (define opaque-add-one :: Int -> Int
  (lambda (x) (+ x 1))))
(define opaque-result :: Int
  (opaque-add-one 20))
(tests
  (assert-eq opaque-result 21 "opaque body remains executable"))
"""
        with tempfile.TemporaryDirectory(prefix="monadc-opaque-runtime-") as temp:
            directory = Path(temp)
            path = directory / "OpaqueFunctionContract.mon"
            path.write_text(source, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = temp
            env.setdefault("MONAD_CORE", str(ROOT / "core"))
            result = subprocess.run(
                [str(monad), "test", str(path)],
                cwd=directory,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_opaque_contract_survives_module_import(self):
        monad = resolve_monad_binary()
        if not monad.is_file():
            self.fail(f"compiler binary is unavailable: {monad}")
        provider = """\
(import Data.Nat)
(module OpaqueProvider [opaque-next transparent-next])
(opaque
  (define (opaque-next n :: Nat) -> Nat
    (S n)))
(define (transparent-next n :: Nat) -> Nat
  (S n))
"""
        consumer = """\
(import Data.Nat)
(import Data.Vec)
(import OpaqueProvider)
(module OpaqueConsumer [])
opaque-roundtrip : Vec (opaque-next Z) Int -> Vec (opaque-next Z) Int
opaque-roundtrip values = values
(tests
  (assert-eq (nat-to-int (opaque-next (S Z))) 2 "imported opaque implementation remains executable")
  (assert-eq (nat-to-int (transparent-next (S Z))) 2 "imported transparent implementation remains executable"))
"""
        opaque_mismatch = """\
(import Data.Nat)
(import Data.Vec)
(import OpaqueProvider)
(module OpaqueMismatch [])
opaque-conversion : Vec (opaque-next Z) Int -> Vec (S Z) Int
opaque-conversion values = values
"""
        with tempfile.TemporaryDirectory(prefix="monadc-opaque-import-") as temp:
            directory = Path(temp)
            (directory / "OpaqueProvider.mon").write_text(provider, encoding="utf-8")
            consumer_path = directory / "OpaqueConsumer.mon"
            consumer_path.write_text(consumer, encoding="utf-8")
            mismatch_path = directory / "OpaqueMismatch.mon"
            mismatch_path.write_text(opaque_mismatch, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = temp
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_MODULE_PATH"] = str(directory)
            accepted = subprocess.run(
                [str(monad), "test", str(consumer_path)],
                cwd=directory,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(accepted.returncode, 0, accepted.stdout)
            rejected = subprocess.run(
                [str(monad), "check", str(mismatch_path)],
                cwd=directory,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertNotEqual(rejected.returncode, 0, rejected.stdout)
            self.assertIn("opaque-next", rejected.stdout)
            self.assertIn("__ctor_S", rejected.stdout)
            self.assertIn("error[MON-", rejected.stdout)

    def test_imported_parameterized_type_alias_preserves_its_target(self):
        monad = resolve_monad_binary()
        provider = """\
module TypeAliasProvider [Sequence]
type Sequence (A : Set ℓ) = [A]
"""
        accepted_source = """\
module TypeAliasConsumer []
import TypeAliasProvider
accepts-sequence : Sequence Int -> [Int]
accepts-sequence values = values
"""
        rejected_source = """\
module TypeAliasRejected []
import TypeAliasProvider
rejects-sequence : Sequence Int -> Int
rejects-sequence values = values
"""
        with tempfile.TemporaryDirectory(prefix="monadc-type-alias-import-") as temp:
            directory = Path(temp) / "prelude"
            directory.mkdir()
            (directory / "TypeAliasProvider.mon").write_text(
                provider, encoding="utf-8"
            )
            accepted_path = directory / "TypeAliasConsumer.mon"
            accepted_path.write_text(accepted_source, encoding="utf-8")
            rejected_path = directory / "TypeAliasRejected.mon"
            rejected_path.write_text(rejected_source, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = temp
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_MODULE_PATH"] = str(directory)
            env["MONAD_CORE_CACHE"] = str(Path(temp) / "core-cache")
            accepted = subprocess.run(
                [str(monad), "check", str(accepted_path)],
                cwd=directory,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(accepted.returncode, 0, accepted.stdout)
            rejected = subprocess.run(
                [str(monad), "check", str(rejected_path)],
                cwd=directory,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )

        self.assertNotEqual(rejected.returncode, 0, rejected.stdout)
        self.assertIn("error[MON-00092]", rejected.stdout)

    def test_imported_simple_type_alias_preserves_its_kernel_target(self):
        monad = resolve_monad_binary()
        provider = """\
import Builtin.Nat
import Builtin.Bool
module SimpleTypeAliasProvider [NaturalValue BooleanValue]
type NaturalValue = Nat
type BooleanValue = Bool
"""
        accepted_source = """\
import Builtin.Nat
import SimpleTypeAliasProvider
module SimpleTypeAliasConsumer []
answer : NaturalValue
answer = 42
"""
        rejected_source = """\
import Builtin.Nat
import SimpleTypeAliasProvider
module SimpleTypeAliasRejected []
answer : BooleanValue
answer = 42
"""
        with tempfile.TemporaryDirectory(prefix="monadc-simple-type-alias-") as temp:
            directory = Path(temp) / "prelude"
            directory.mkdir()
            (directory / "SimpleTypeAliasProvider.mon").write_text(
                provider, encoding="utf-8"
            )
            accepted_path = directory / "SimpleTypeAliasConsumer.mon"
            accepted_path.write_text(accepted_source, encoding="utf-8")
            rejected_path = directory / "SimpleTypeAliasRejected.mon"
            rejected_path.write_text(rejected_source, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = temp
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_MODULE_PATH"] = str(directory)
            env["MONAD_CORE_CACHE"] = str(Path(temp) / "core-cache")
            accepted = subprocess.run(
                [str(monad), "check", str(accepted_path)],
                cwd=directory,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            rejected = subprocess.run(
                [str(monad), "check", str(rejected_path)],
                cwd=directory,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )

        self.assertEqual(accepted.returncode, 0, accepted.stdout)
        self.assertNotEqual(rejected.returncode, 0, rejected.stdout)
        self.assertIn(
            "literal 42 is not an inhabitant of finite type 'Bool'",
            rejected.stdout,
        )

    def test_builtin_char_alias_matches_its_unicode_scalar_target(self):
        monad = resolve_monad_binary()
        source = """\
import Builtin.Char
module BuiltinCharAliasConsumer []
char-code : Char -> Nat
char-code = primCharToNat
"""
        with tempfile.TemporaryDirectory(
            prefix="monadc-builtin-char-alias-"
        ) as temp:
            directory = Path(temp) / "prelude"
            directory.mkdir()
            path = directory / "BuiltinCharAliasConsumer.mon"
            path.write_text(source, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = temp
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_MODULE_PATH"] = str(directory)
            env["MONAD_CORE_CACHE"] = str(Path(temp) / "core-cache")
            checked = subprocess.run(
                [str(monad), "check", str(path)],
                cwd=directory,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )

        self.assertEqual(checked.returncode, 0, checked.stdout)

    def test_compiler_verified_primitive_is_available_to_later_definitions(self):
        monad = resolve_monad_binary()
        source = """\
module PrimitiveBindingContract []
primitive primFloatPlus : Float -> Float -> Float
add-floats : Float -> Float -> Float
add-floats = primFloatPlus
"""
        with tempfile.TemporaryDirectory(prefix="monadc-source-primitive-") as temp:
            directory = Path(temp) / "prelude"
            directory.mkdir()
            core = Path(temp) / "core"
            core.mkdir()
            path = directory / "PrimitiveBindingContract.mon"
            path.write_text(source, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = temp
            env["MONAD_CORE"] = str(core)
            checked = subprocess.run(
                [str(monad), "check", str(path)],
                cwd=directory,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )

        self.assertEqual(checked.returncode, 0, checked.stdout)

    def test_dependent_field_projection_requires_its_declaring_type(self):
        monad = resolve_monad_binary()
        source = """\
module AccessorDomainContract []
data FirstBox
  = FirstBox Int
data SecondBox
  = SecondBox Int
project-wrong-field : SecondBox -> Int
project-wrong-field value = __field_FirstBox_0 value
"""
        with tempfile.TemporaryDirectory(prefix="monadc-accessor-domain-") as temp:
            directory = Path(temp) / "prelude"
            directory.mkdir()
            path = directory / "AccessorDomainContract.mon"
            path.write_text(source, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = temp
            env["MONAD_CORE"] = str(ROOT / "core")
            rejected = subprocess.run(
                [str(monad), "check", str(path)],
                cwd=directory,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )

        self.assertNotEqual(rejected.returncode, 0, rejected.stdout)
        self.assertIn("error[MON-00092]", rejected.stdout)

if __name__ == "__main__":
    unittest.main()
