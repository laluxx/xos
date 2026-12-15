import json
import os
from collections import Counter
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest

from src.testing.monad_binary import resolve_monad_binary


ROOT = Path(__file__).resolve().parents[3]
MONAD = resolve_monad_binary()
SOURCE = """\
(module Main)
(define classify (lambda ([x : Int] -> Int) | _ -> 20 | 0 -> 10))
(show (classify 0))
"""
NAT_LITERAL_PATTERN_SOURCE = """\
import Builtin.Nat
import Data.Nat

module NatLiteralPatternCoverage where

bit-and : Nat -> Nat -> Nat
bit-and 1 1 = 1
bit-and _ _ = 0

tests
  assert-eq (bit-and 1 1) 1 "matching Nat literals select their equation"
  assert-eq (bit-and 1 0) 0 "wildcard remains useful outside literal cases"
"""
DERIVING_SOURCE = """\
(module Main)
(data Box a | Box a deriving [Eq Show])
"""
KEYWORD_LAYOUT = """\
(module Main)
(layout Point [x :: Int] [y :: Int])
"""
TYPE_STYLE_SOURCE = """\
(module Main)
(type age Int)
(show 42)
"""
BUILD_SOURCE = """\
(module Main)
(show 1)
"""
INVALID_CHARACTER_SOURCE = """\
(module Main)
(show #\\bogus)
"""
INVALID_RATIO_SOURCE = """\
(module Main)
(show 1/)
"""
GENERATE_CALLBACK_ARITY_SOURCE = """\
(module Main)
(show (generate [2] (lambda (row column) row)))
"""
INVALID_EXTENT_SOURCE = """\
(module Main)
(show (extent 1 -1))
"""
ADJACENT_WISP_STRINGS_SOURCE = """\
(module Main)
show "hello""world"
"""
CLASS_MISSING_NAME_SOURCE = """\
(module Main)
(class (Eq a) =>)
"""
CLASS_LAW_NON_BOOL_SOURCE = """\
(module Main)
(class Eq a where
  (law reflexive :: a -> Int (x) => x))
"""
INSTANCE_CONSTRAINT_TYPE_VARIABLE_REQUIRED_SOURCE = """\
(module Main)
(instance (Eq) => Eq Bool)
"""
INSTANCE_METHOD_CLAUSE_REQUIRED_SOURCE = """\
(module Main)
(instance Eq Bool invalid)
"""
CLASS_CLOSE_MISSING_SOURCE = """\
(module Main)
(class Eq a where
"""
DATA_TYPE_NAME_REQUIRED_SOURCE = """\
(module Main)
(data)
"""
LOWERCASE_DATA_TYPE_SOURCE = """\
(module Main)
(data bad Bad)
"""
LOWERCASE_DATA_CONSTRUCTOR_SOURCE = """\
(module Main)
(data Good = bad)
"""
LAYOUT_NAME_REQUIRED_SOURCE = """\
(module Main)
(layout)
"""
LAYOUT_FIELD_SEPARATOR_REQUIRED_SOURCE = """\
(module Main)
(layout Point [x Int])
"""
METHOD_TYPE_FILE_REQUIRED_SOURCE = """\
(method value :: Int -> Int x -> x)
"""
TUPLE_ELEMENT_REQUIRED_SOURCE = """\
(module Main)
(show (1,))
"""
LITERAL_NOT_CALLABLE_SOURCE = """\
(module Main)
(show (1 2))
"""
ARRAY_CLOSE_MISSING_SOURCE = """\
(module Main)
[1 2
"""
LIST_CONS_TAIL_REQUIRED_SOURCE = """\
(module Main)
(show [1 |])
"""
REFINEMENT_SEPARATOR_REQUIRED_SOURCE = """\
(module Main)
{x ∈ Int}
"""
BINDING_SET_CLOSE_MISSING_SOURCE = """\
(module Main)
{x = 1
"""
COMPREHENSION_OPERAND_REQUIRED_SOURCE = """\
(module Main)
{x in [1] | x >}
"""
RELATION_VALUE_REQUIRED_SOURCE = """\
(module Main)
{key ->}
"""
MAP_VALUE_REQUIRED_SOURCE = """\
(module Main)
#{key}
"""
SET_CLOSE_MISSING_SOURCE = """\
(module Main)
{item
"""
MAP_CLOSE_MISSING_SOURCE = """\
(module Main)
#{key value
"""
EMPTY_UNQUOTE_SOURCE = """\
(module Main)
(show ⌜a ⌞⌟ b⌝)
"""
PARENTHESIZED_UNQUOTE_SOURCE = """\
(module Main)
(show ⌜a ⌞(+ 1 2)⌟ b⌝)
"""
UNQUOTE_CLOSE_MISSING_SOURCE = """\
(module Main)
(show ⌜a ⌞1 b⌝)
"""
QUASIQUOTE_CLOSE_MISSING_SOURCE = """\
(module Main)
⌜a b
"""
UNQUOTE_OUTSIDE_QUASIQUOTE_SOURCE = """\
(module Main)
(show ⌞1⌟)
"""
UNEXPECTED_QUASIQUOTE_CLOSE_SOURCE = """\
(module Main)
(show ⌝)
"""
FEATURE_NAME_REQUIRED_SOURCE = """\
(module Main)
#+
(show 1)
#---
"""
NO_METHOD_SOURCE = """\
(module Main)
(define value 1)
(show value.absent)
"""
UNKNOWN_LAYOUT_FIELD_SOURCE = """\
(module Main)
(layout Point [x :: Int])
(define point (Point 1))
(show point.y)
"""
FEATURE_CLOSE_MISSING_SOURCE = """\
(module Main)
#+ experimental
(show 1)
"""
DEFINE_BINDING_NAME_REQUIRED_SOURCE = """\
(module Main)
(define 1 2)
"""
ASM_BLOCK_CLOSE_MISSING_SOURCE = """\
(module Main)
(asm nop
"""
POSTFIX_INDEX_CLOSE_MISSING_SOURCE = """\
(module Main)
x[0
"""
POSTFIX_CALL_CLOSE_MISSING_SOURCE = """\
(module Main)
x(1
"""
EMPTY_FINITE_TYPE_SOURCE = """\
(module Main)
(type Empty {})
"""
TYPE_ALIAS_WITHOUT_TARGET_SOURCE = """\
(module Main)
(type Alias)
"""
UNKNOWN_SUPERCLASS_SOURCE = """\
(module Main)

(class (Missing a) => Local a where value :: a)
"""
UNKNOWN_INSTANCE_SOURCE = """\
(module Main)
(instance Missing Bool)
"""
INVALID_INDEXED_CONSTRUCTOR_SOURCE = """\
(module Main)
data Wrong :: Type -> Type
  MkWrong : Wrong
"""
UNBOUND_NAME_SOURCE = """\
(module Main)
(show missing)
"""
UNKNOWN_MODULE_PREFIX_SOURCE = """\
(module Main)
(show Missing.foo)
"""
DEPENDENT_TYPE_MISMATCH_SOURCE = """\
(module Main)
(define wrong (lambda ([x : Int] -> String) x))
"""
MODULE_IMPORT_ERROR_SOURCES = (
    ("duplicate-module-declaration", "(module A)\n(module B)\n"),
    ("invalid-module-declaration", "(module)\n"),
    ("invalid-import-declaration", "(import Module 1)\n"),
    ("invalid-import-alias", "(import Module :as lower)\n"),
    ("module-declaration-not-first", "(show 1)\n(module Main)\n"),
    ("import-after-code", "(show 1)\n(import Missing)\n"),
    ("missing-import-module", "(module Main)\n(import Missing)\n"),
)


class CompilerDiagnosticIntegrationTests(unittest.TestCase):
    def setUp(self):
        if not MONAD.is_file():
            self.skipTest("compiler binary is unavailable")
        self.directory = tempfile.TemporaryDirectory(prefix="monad diagnostics ")
        self.work = Path(self.directory.name)
        self.home = self.work / "home"
        self.home.mkdir()
        self.source = self.work / "unreachable pattern.mon"
        self.source.write_text(SOURCE, encoding="utf-8")
        self.deriving_source = self.work / "derived type.mon"
        self.deriving_source.write_text(DERIVING_SOURCE, encoding="utf-8")
        self.keyword_layout_source = self.work / "keyword layout.mon"
        self.keyword_layout_source.write_text(KEYWORD_LAYOUT, encoding="utf-8")
        self.type_style_source = self.work / "lowercase type name.mon"
        self.type_style_source.write_text(TYPE_STYLE_SOURCE, encoding="utf-8")
        self.unknown_superclass_source = self.work / "unknown superclass.mon"
        self.unknown_superclass_source.write_text(
            UNKNOWN_SUPERCLASS_SOURCE, encoding="utf-8"
        )
        self.unknown_instance_source = self.work / "unknown instance.mon"
        self.unknown_instance_source.write_text(
            UNKNOWN_INSTANCE_SOURCE, encoding="utf-8"
        )
        self.invalid_indexed_constructor_source = (
            self.work / "invalid indexed constructor.mon"
        )
        self.invalid_indexed_constructor_source.write_text(
            INVALID_INDEXED_CONSTRUCTOR_SOURCE, encoding="utf-8"
        )
        self.unbound_name_source = self.work / "unbound name.mon"
        self.unbound_name_source.write_text(UNBOUND_NAME_SOURCE, encoding="utf-8")
        self.unknown_module_prefix_source = (
            self.work / "unknown module prefix.mon"
        )
        self.unknown_module_prefix_source.write_text(
            UNKNOWN_MODULE_PREFIX_SOURCE, encoding="utf-8"
        )
        self.dependent_type_mismatch_source = (
            self.work / "dependent type mismatch.mon"
        )
        self.dependent_type_mismatch_source.write_text(
            DEPENDENT_TYPE_MISMATCH_SOURCE, encoding="utf-8"
        )
        self.env = os.environ.copy()
        self.env["HOME"] = str(self.home)
        self.env["MONAD_CORE"] = str(ROOT / "core")
        self.env["MONAD_CORE_CACHE"] = str(self.work / "core-cache")

    def tearDown(self):
        self.directory.cleanup()

    def compile(self, options, source=None, env=None):
        output = self.work / f"output-{len(list(self.work.glob('output-*')))}"
        result = subprocess.run(
            [
                str(MONAD),
                *options,
                "--diagnostic-format=json",
                str(source or self.source),
                "-o",
                str(output),
            ],
            cwd=ROOT,
            env=env or self.env,
            text=True,
            capture_output=True,
            timeout=120,
        )
        records = []
        for line in result.stderr.splitlines():
            if not line.strip():
                continue
            try:
                records.append(json.loads(line))
            except json.JSONDecodeError as error:
                raise AssertionError(
                    f"non-JSON output on diagnostic stream: {line!r}"
                ) from error
        return result, records, output

    def test_build_without_manifest_uses_json_diagnostic(self):
        result = subprocess.run(
            [str(MONAD), "--diagnostic-format=json", "build"],
            cwd=self.work,
            env=self.env,
            text=True,
            capture_output=True,
            timeout=120,
        )
        self.assertNotEqual(result.returncode, 0)
        diagnostic = json.loads(result.stderr)
        self.assertEqual(diagnostic["code"], "MON-00135")
        self.assertEqual(diagnostic["name"], "package-manifest-not-found")
        self.assertEqual(diagnostic["severity"], "error")

    def test_unknown_command_suggestion_stays_in_json_record(self):
        result = subprocess.run(
            [str(MONAD), "--diagnostic-format=json", "buid"],
            cwd=self.work,
            env=self.env,
            text=True,
            capture_output=True,
            timeout=120,
        )
        self.assertNotEqual(result.returncode, 0)
        records = [json.loads(line) for line in result.stderr.splitlines()
                   if line.strip()]
        self.assertEqual(len(records), 1)
        self.assertEqual(records[0]["code"], "MON-00004")
        self.assertEqual(records[0]["name"], "unknown-command")
        self.assertIn("did you mean `build`?", records[0]["message"])
        self.assertNotIn("\x1b", result.stderr)

    def test_invalid_utf8_command_text_keeps_json_valid(self):
        result = subprocess.run(
            [
                os.fsencode(MONAD),
                b"--diagnostic-format=json",
                b"\xff",
            ],
            cwd=self.work,
            env=self.env,
            capture_output=True,
            timeout=30,
        )
        self.assertEqual(result.returncode, 1)
        diagnostic = json.loads(result.stderr)
        self.assertEqual(diagnostic["code"], "MON-00004")
        self.assertIn("\ufffd", diagnostic["message"])
        self.assertNotIn(b"\xff", result.stderr)

    def test_invalid_utf8_source_path_keeps_json_valid(self):
        source_path = os.fsencode(self.work) + b"/missing-\xff.mon"
        result = subprocess.run(
            [
                os.fsencode(MONAD),
                b"--diagnostic-format=json",
                source_path,
            ],
            cwd=self.work,
            env=self.env,
            capture_output=True,
            timeout=30,
        )
        self.assertEqual(result.returncode, 1)
        diagnostic = json.loads(result.stderr)
        self.assertEqual(diagnostic["code"], "MON-00063")
        self.assertIn("\ufffd", diagnostic["primary_span"]["file"])
        self.assertNotIn(b"\xff", result.stderr)

    def test_invalid_utf8_command_text_is_escaped_in_human_output(self):
        result = subprocess.run(
            [os.fsencode(MONAD), b"\xff"],
            cwd=self.work,
            env=self.env,
            capture_output=True,
            timeout=30,
        )
        self.assertEqual(result.returncode, 1)
        diagnostic_line = result.stderr.splitlines()[0]
        self.assertIn(b"\\xFF", diagnostic_line)
        self.assertNotIn(b"\xff", diagnostic_line)
        self.assertNotIn(b"\x1b", diagnostic_line)

    def test_eval_without_code_uses_json_diagnostic(self):
        result = subprocess.run(
            [str(MONAD), "--diagnostic-format=json", "eval", ""],
            cwd=ROOT,
            env=self.env,
            text=True,
            capture_output=True,
            timeout=120,
        )
        self.assertNotEqual(result.returncode, 0)
        diagnostic = json.loads(result.stderr)
        self.assertEqual(diagnostic["code"], "MON-00022")
        self.assertEqual(diagnostic["severity"], "error")

    def test_eval_array_and_matrix_inference_failures_have_json_ids(self):
        cases = (
            ("(#[10 20 30] [0..3])", "MON-00594",
             "slice-bounds-out-of-range"),
            ("(#[10 20 30] [1,1..2])", "MON-00593", "slice-step-zero"),
            ("([1 2\n3 4] 1 1 1)", "MON-00596",
             "matrix-index-count-exceeds-rank"),
            ("([1 2\n3 4] [0..1])", "MON-00594",
             "slice-bounds-out-of-range"),
            ("([1 2\n3 4] [1,1..2])", "MON-00593", "slice-step-zero"),
            ('((lambda (a) ([1 "text"\n3 4] [a..2])) 1)', "MON-00595",
             "dynamic-matrix-slice-heterogeneous"),
            ("([1 2\n3 4] 0 1)", "MON-00597",
             "matrix-index-out-of-bounds"),
        )
        for expression, code, name in cases:
            with self.subTest(expression=expression):
                result = subprocess.run(
                    [
                        str(MONAD),
                        "--diagnostic-format=json",
                        "eval",
                        expression,
                    ],
                    cwd=ROOT,
                    env=self.env,
                    text=True,
                    capture_output=True,
                    timeout=120,
                )
                self.assertNotEqual(result.returncode, 0, result.stdout)
                records = [json.loads(line)
                           for line in result.stderr.splitlines()
                           if line.strip()]
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual((records[0]["code"], records[0]["name"]),
                                 (code, name), result.stderr)
                self.assertEqual(records[0]["primary_span"]["file"], "<input>")
                if expression == "(#[10 20 30] [0..3])":
                    self.assertEqual(records[0]["notes"][0]["kind"], "help")

    def test_eval_codegen_failure_keeps_json_policy_and_single_identity(self):
        result = subprocess.run(
            [
                str(MONAD),
                "--diagnostic-format=json",
                "eval",
                "(show (asm nop))",
            ],
            cwd=ROOT,
            env=self.env,
            text=True,
            capture_output=True,
            timeout=120,
        )
        self.assertNotEqual(result.returncode, 0)
        records = [json.loads(line) for line in result.stderr.splitlines()
                   if line.strip()]
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00548")
        self.assertEqual(records[0]["name"], "inline-asm-outside-function-body")
        self.assertEqual(records[0]["primary_span"]["line"], 1)

    def test_invalid_character_literal_uses_lexer_diagnostic(self):
        source = self.work / "invalid character literal.mon"
        source.write_text(INVALID_CHARACTER_SOURCE, encoding="utf-8")
        result, records, _ = self.compile([], source)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00151")
        self.assertEqual(records[0]["name"], "invalid-character-literal")

    def test_missing_ratio_denominator_has_distinct_lexer_diagnostic(self):
        source = self.work / "missing ratio denominator.mon"
        source.write_text(INVALID_RATIO_SOURCE, encoding="utf-8")
        result, records, _ = self.compile([], source)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00180")
        self.assertEqual(records[0]["name"], "ratio-missing-denominator")

    def test_generate_arity_and_invalid_extent_have_specific_ids(self):
        cases = (
            (
                "generate callback arity.mon",
                GENERATE_CALLBACK_ARITY_SOURCE,
                "MON-00561",
                "generate-callback-arity",
            ),
            (
                "invalid extent.mon",
                INVALID_EXTENT_SOURCE,
                "MON-00584",
                "invalid-extent-form",
            ),
        )
        for filename, contents, code, name in cases:
            with self.subTest(filename=filename):
                source = self.work / filename
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile([], source)
                self.assertNotEqual(result.returncode, 0, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual((records[0]["code"], records[0]["name"]),
                                 (code, name), result.stderr)

    def test_internal_binding_forms_have_distinct_source_diagnostics(self):
        cases = (
            (
                "binding set shape.mon",
                '(module Main)\n(show (__binding_set "x"))\n',
                "MON-00579",
                "invalid-binding-set-shape",
            ),
            (
                "binding set name type.mon",
                "(module Main)\n(show (__binding_set x 1))\n",
                "MON-00580",
                "binding-set-name-not-string",
            ),
            (
                "duplicate binding set name.mon",
                '(module Main)\n(show (__binding_set "x" 1 "x" 2))\n',
                "MON-00581",
                "duplicate-binding-set-name",
            ),
            (
                "binding projection shape.mon",
                "(module Main)\n(show (__binding_get 1))\n",
                "MON-00582",
                "invalid-binding-projection",
            ),
            (
                "unknown binding field.mon",
                '(module Main)\n(show (__binding_get (__binding_set "x" 1) "y"))\n',
                "MON-00583",
                "unknown-binding-context-field",
            ),
        )
        for filename, contents, code, name in cases:
            with self.subTest(filename=filename):
                source = self.work / filename
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile([], source)
                self.assertNotEqual(result.returncode, 0, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual((records[0]["code"], records[0]["name"]),
                                 (code, name), result.stderr)

    def test_invalid_perform_and_law_check_have_specific_diagnostics(self):
        cases = (
            (
                "invalid perform.mon",
                "(module Main)\n(show (perform))\n",
                "MON-00585",
                "invalid-perform-form",
            ),
            (
                "invalid law check.mon",
                "(module Main)\n(check-laws)\n",
                "MON-00542",
                "invalid-law-check-invocation",
            ),
        )
        for filename, contents, code, name in cases:
            with self.subTest(filename=filename):
                source = self.work / filename
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile([], source)
                self.assertNotEqual(result.returncode, 0, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual((records[0]["code"], records[0]["name"]),
                                 (code, name), result.stderr)

    def test_wisp_help_is_structured_and_rendered_for_both_formats(self):
        source = self.work / "adjacent strings.mon"
        source.write_text(ADJACENT_WISP_STRINGS_SOURCE, encoding="utf-8")
        result, records, _ = self.compile([], source)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00244")
        self.assertEqual(records[0]["notes"], [{
            "kind": "help",
            "message": (
                "write one string literal, for example \"helloworld\"; "
                "strings may already span multiple lines inside one pair "
                "of quotes"
            ),
        }])

        human = subprocess.run(
            [
                str(MONAD),
                "--diagnostic-format=human",
                str(source),
                "-o",
                str(self.work / "human-output"),
            ],
            cwd=ROOT,
            env=self.env,
            text=True,
            capture_output=True,
            timeout=120,
        )
        self.assertNotEqual(human.returncode, 0)
        self.assertIn("error[MON-00244]", human.stderr)
        self.assertIn("  help: write one string literal", human.stderr)

    def test_class_declaration_and_law_errors_have_distinct_ids(self):
        cases = (
            (
                "class missing name.mon",
                CLASS_MISSING_NAME_SOURCE,
                "MON-00274",
                "class-name-required",
            ),
            (
                "class law return type.mon",
                CLASS_LAW_NON_BOOL_SOURCE,
                "MON-00282",
                "class-law-must-return-bool",
            ),
        )
        for filename, contents, code, name in cases:
            with self.subTest(code=code):
                source = self.work / filename
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile(["--emit-json"], source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(
                    (records[0]["code"], records[0]["name"],
                     records[0]["severity"], records[0]["original_severity"]),
                    (code, name, "error", "error"),
                )
                self.assertGreater(records[0]["primary_span"]["line"], 0)

    def test_finite_type_and_alias_errors_have_distinct_ids(self):
        cases = (
            (
                "empty finite type.mon",
                EMPTY_FINITE_TYPE_SOURCE,
                "MON-00323",
                "finite-type-set-empty",
            ),
            (
                "type alias without target.mon",
                TYPE_ALIAS_WITHOUT_TARGET_SOURCE,
                "MON-00332",
                "type-alias-target-required",
            ),
        )
        for filename, contents, code, name in cases:
            with self.subTest(code=code):
                source = self.work / filename
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile(["--emit-json"], source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(
                    (records[0]["code"], records[0]["name"],
                     records[0]["severity"], records[0]["original_severity"]),
                    (code, name, "error", "error"),
                )
                self.assertGreater(records[0]["primary_span"]["line"], 0)

    def test_instance_and_class_parser_errors_have_distinct_ids(self):
        cases = (
            (
                "instance constraint type variable.mon",
                INSTANCE_CONSTRAINT_TYPE_VARIABLE_REQUIRED_SOURCE,
                "MON-00410",
                "instance-constraint-type-variable-required",
            ),
            (
                "instance method clause.mon",
                INSTANCE_METHOD_CLAUSE_REQUIRED_SOURCE,
                "MON-00418",
                "instance-method-clause-required",
            ),
            (
                "class close missing.mon",
                CLASS_CLOSE_MISSING_SOURCE,
                "MON-00419",
                "class-close-missing",
            ),
        )
        for filename, contents, code, name in cases:
            with self.subTest(code=code):
                source = self.work / filename
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile(["--emit-json"], source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(
                    (records[0]["code"], records[0]["name"],
                     records[0]["severity"], records[0]["original_severity"]),
                    (code, name, "error", "error"),
                )
                self.assertGreater(records[0]["primary_span"]["line"], 0)

    def test_datatype_parser_errors_have_distinct_ids(self):
        cases = (
            (
                "data type name missing.mon",
                DATA_TYPE_NAME_REQUIRED_SOURCE,
                "MON-00420",
                "data-type-name-required",
            ),
            (
                "lowercase data type.mon",
                LOWERCASE_DATA_TYPE_SOURCE,
                "MON-00421",
                "data-type-name-uppercase-required",
            ),
            (
                "lowercase data constructor.mon",
                LOWERCASE_DATA_CONSTRUCTOR_SOURCE,
                "MON-00429",
                "data-constructor-name-uppercase-required",
            ),
        )
        for filename, contents, code, name in cases:
            with self.subTest(code=code):
                source = self.work / filename
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile(["--emit-json"], source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(
                    (records[0]["code"], records[0]["name"],
                     records[0]["severity"], records[0]["original_severity"]),
                    (code, name, "error", "error"),
                )
                self.assertGreater(records[0]["primary_span"]["line"], 0)

    def test_layout_and_method_parser_errors_have_distinct_ids(self):
        cases = (
            (
                "layout name missing.mon",
                LAYOUT_NAME_REQUIRED_SOURCE,
                "MON-00431",
                "layout-name-required",
            ),
            (
                "layout field separator missing.mon",
                LAYOUT_FIELD_SEPARATOR_REQUIRED_SOURCE,
                "MON-00437",
                "layout-field-type-separator-required",
            ),
            (
                "method outside type file.mon",
                METHOD_TYPE_FILE_REQUIRED_SOURCE,
                "MON-00442",
                "top-level-method-type-file-required",
            ),
        )
        for filename, contents, code, name in cases:
            with self.subTest(code=code):
                source = self.work / filename
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile(["--emit-json"], source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(
                    (records[0]["code"], records[0]["name"],
                     records[0]["severity"], records[0]["original_severity"]),
                    (code, name, "error", "error"),
                )
                self.assertGreater(records[0]["primary_span"]["line"], 0)

    def test_tuple_and_literal_call_errors_have_distinct_ids(self):
        cases = (
            (
                "tuple element required.mon",
                TUPLE_ELEMENT_REQUIRED_SOURCE,
                "MON-00447",
                "tuple-element-required",
            ),
            (
                "literal cannot be called.mon",
                LITERAL_NOT_CALLABLE_SOURCE,
                "MON-00450",
                "literal-not-callable",
            ),
        )
        for filename, contents, code, name in cases:
            with self.subTest(code=code):
                source = self.work / filename
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile(["--emit-json"], source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(
                    (records[0]["code"], records[0]["name"],
                     records[0]["severity"], records[0]["original_severity"]),
                    (code, name, "error", "error"),
                )
                self.assertGreater(records[0]["primary_span"]["line"], 0)

    def test_array_and_list_cons_errors_have_distinct_ids(self):
        cases = (
            (
                "array close missing.mon",
                ARRAY_CLOSE_MISSING_SOURCE,
                "MON-00452",
                "array-literal-close-missing",
            ),
            (
                "list cons tail required.mon",
                LIST_CONS_TAIL_REQUIRED_SOURCE,
                "MON-00455",
                "list-cons-shape-invalid",
            ),
        )
        for filename, contents, code, name in cases:
            with self.subTest(code=code):
                source = self.work / filename
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile(["--emit-json"], source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(
                    (records[0]["code"], records[0]["name"],
                     records[0]["severity"], records[0]["original_severity"]),
                    (code, name, "error", "error"),
                )
                self.assertGreater(records[0]["primary_span"]["line"], 0)

    def test_brace_and_map_parser_errors_have_distinct_ids(self):
        cases = (
            (
                "refinement separator.mon",
                REFINEMENT_SEPARATOR_REQUIRED_SOURCE,
                "MON-00462",
                "refinement-predicate-separator-required",
            ),
            (
                "binding set close.mon",
                BINDING_SET_CLOSE_MISSING_SOURCE,
                "MON-00467",
                "binding-set-close-missing",
            ),
            (
                "comprehension operand.mon",
                COMPREHENSION_OPERAND_REQUIRED_SOURCE,
                "MON-00456",
                "comprehension-predicate-operand-required",
            ),
            (
                "relation value.mon",
                RELATION_VALUE_REQUIRED_SOURCE,
                "MON-00471",
                "relation-entry-value-required",
            ),
            (
                "map value.mon",
                MAP_VALUE_REQUIRED_SOURCE,
                "MON-00473",
                "map-entry-value-required",
            ),
            (
                "set close.mon",
                SET_CLOSE_MISSING_SOURCE,
                "MON-00470",
                "set-literal-close-missing",
            ),
            (
                "map close.mon",
                MAP_CLOSE_MISSING_SOURCE,
                "MON-00474",
                "map-literal-close-missing",
            ),
        )
        for filename, contents, code, name in cases:
            with self.subTest(code=code):
                source = self.work / filename
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile(["--emit-json"], source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(
                    (records[0]["code"], records[0]["name"],
                     records[0]["severity"], records[0]["original_severity"]),
                    (code, name, "error", "error"),
                )
                self.assertGreater(records[0]["primary_span"]["line"], 0)

    def test_quasiquote_and_feature_errors_have_distinct_ids(self):
        cases = (
            (
                "empty unquote.mon",
                EMPTY_UNQUOTE_SOURCE,
                "MON-00480",
                "empty-unquote-expression",
            ),
            (
                "parenthesized unquote.mon",
                PARENTHESIZED_UNQUOTE_SOURCE,
                "MON-00481",
                "unquote-parenthesized-expression-invalid",
            ),
            (
                "unquote close missing.mon",
                UNQUOTE_CLOSE_MISSING_SOURCE,
                "MON-00482",
                "unquote-close-missing",
            ),
            (
                "quasiquote close missing.mon",
                QUASIQUOTE_CLOSE_MISSING_SOURCE,
                "MON-00484",
                "quasiquote-close-missing",
            ),
            (
                "unquote outside quasiquote.mon",
                UNQUOTE_OUTSIDE_QUASIQUOTE_SOURCE,
                "MON-00485",
                "unquote-outside-quasiquote",
            ),
            (
                "unexpected quasiquote close.mon",
                UNEXPECTED_QUASIQUOTE_CLOSE_SOURCE,
                "MON-00486",
                "unexpected-quasiquote-close",
            ),
            (
                "feature name required.mon",
                FEATURE_NAME_REQUIRED_SOURCE,
                "MON-00491",
                "feature-name-required",
            ),
            (
                "feature close missing.mon",
                FEATURE_CLOSE_MISSING_SOURCE,
                "MON-00492",
                "feature-block-close-missing",
            ),
        )
        for filename, contents, code, name in cases:
            with self.subTest(code=code):
                source = self.work / filename
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile(["--emit-json"], source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(
                    (records[0]["code"], records[0]["name"],
                     records[0]["severity"], records[0]["original_severity"]),
                    (code, name, "error", "error"),
                )
                self.assertGreater(records[0]["primary_span"]["line"], 0)

    def test_binding_assembly_and_postfix_errors_have_distinct_ids(self):
        cases = (
            (
                "define name required.mon",
                DEFINE_BINDING_NAME_REQUIRED_SOURCE,
                "MON-00477",
                "define-binding-name-required",
            ),
            (
                "assembly close missing.mon",
                ASM_BLOCK_CLOSE_MISSING_SOURCE,
                "MON-00478",
                "asm-block-close-missing",
            ),
            (
                "postfix index close missing.mon",
                POSTFIX_INDEX_CLOSE_MISSING_SOURCE,
                "MON-00489",
                "postfix-index-close-missing",
            ),
            (
                "postfix call close missing.mon",
                POSTFIX_CALL_CLOSE_MISSING_SOURCE,
                "MON-00490",
                "postfix-call-close-missing",
            ),
        )
        for filename, contents, code, name in cases:
            with self.subTest(code=code):
                source = self.work / filename
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile(["--emit-json"], source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(
                    (records[0]["code"], records[0]["name"],
                     records[0]["severity"], records[0]["original_severity"]),
                    (code, name, "error", "error"),
                )
                self.assertGreater(records[0]["primary_span"]["line"], 0)

    def test_warning_groups_and_category_suppression(self):
        for flags in (
            ["-Wunreachable-patterns"],
            ["-Wall"],
            ["-Wextra"],
            ["-Weverything"],
        ):
            with self.subTest(flags=flags):
                result, records, _ = self.compile(flags)
                self.assertEqual(result.returncode, 0, result.stderr)
                pattern_warnings = [
                    item for item in records if item["code"] == "MON-02002"
                ]
                self.assertEqual(len(pattern_warnings), 1, result.stderr)
                if flags == ["-Weverything"]:
                    self.assertTrue(records, result.stderr)
                    self.assertTrue(all(
                        item["code"] in {"MON-02002", "MON-02017"}
                        for item in records
                    ))
                else:
                    self.assertEqual(len(records), 1, result.stderr)
                warning = pattern_warnings[0]
                self.assertEqual(warning["code"], "MON-02002")
                self.assertEqual(warning["severity"], "warning")
                self.assertEqual(warning["original_severity"], "warning")
                self.assertEqual(warning["warning_flag"],
                                 "-Wunreachable-patterns")
                span = warning["primary_span"]
                self.assertEqual(span["line"], 2)
                self.assertGreaterEqual(span["column"], 1)
                self.assertEqual(span["end_line"], 2)
                self.assertGreater(span["end_column"], span["column"])
                self.assertIn("unreachable pattern.mon", span["file"])
                self.assertNotIn("\x1b", result.stderr)

        for flags in (
            ["-Wno-unreachable-patterns"],
            ["-Wall", "-Wno-unreachable-patterns"],
            ["-Wdefault"],
            ["-Wcompat"],
            ["-Wpedantic"],
        ):
            with self.subTest(flags=flags):
                result, records, _ = self.compile(flags)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(records, [])

    def test_warning_identity_survives_promotion_and_category_exemption(self):
        for flags, expected_status, expected_severity in (
            (["-Werror=unreachable-patterns"], 1, "error"),
            (["-Wall", "-Werror"], 1, "error"),
            (["-Wall", "-Werror", "-Wno-error=unreachable-patterns"],
             0, "warning"),
        ):
            with self.subTest(flags=flags):
                result, records, _ = self.compile(flags)
                self.assertEqual(result.returncode, expected_status,
                                 result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                warning = records[0]
                self.assertEqual(warning["code"], "MON-02002")
                self.assertEqual(warning["severity"], expected_severity)
                self.assertEqual(warning["original_severity"], "warning")

    def test_user_flags_file_applies_before_cli_policy(self):
        config = self.home / ".config" / "monad" / "flags"
        config.parent.mkdir(parents=True)
        config.write_text("-Wunreachable-patterns\n", encoding="utf-8")

        result, records, _ = self.compile([])
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual([record["code"] for record in records], ["MON-02002"])

        result, records, _ = self.compile(["-Wno-unreachable-patterns"])
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(records, [])

    def test_codegen_deriving_warnings_share_registry_and_policy(self):
        result, records, _ = self.compile([], self.deriving_source)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(
            [(item["code"], item["severity"]) for item in records],
            [("MON-02006", "warning")],
        )

        result, records, _ = self.compile(
            ["-Wno-default"], self.deriving_source
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(records, [])

        result, records, _ = self.compile(["-Wextra"], self.deriving_source)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(
            {(item["code"], item["severity"]) for item in records},
            {("MON-02004", "warning"), ("MON-02006", "warning")},
        )

        result, records, _ = self.compile(
            ["-Werror=deriving"], self.deriving_source
        )
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(
            {(item["code"], item["severity"], item["original_severity"])
             for item in records},
            {
                ("MON-02004", "error", "warning"),
                ("MON-02006", "error", "warning"),
            },
        )

        result, records, _ = self.compile(
            ["-Wno-deriving"], self.deriving_source
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(records, [])

    def test_unknown_warning_option_is_a_json_compiler_error(self):
        result = subprocess.run(
            [
                str(MONAD),
                "--diagnostic-format=json",
                "-Wnot-registered",
            ],
            cwd=ROOT,
            env=self.env,
            text=True,
            capture_output=True,
            timeout=30,
        )
        self.assertEqual(result.returncode, 1)
        records = [json.loads(line) for line in result.stderr.splitlines()]
        self.assertEqual(len(records), 1)
        self.assertEqual(records[0]["code"], "MON-00001")
        self.assertEqual(records[0]["severity"], "error")
        self.assertIsNone(records[0]["warning_flag"])

    def test_unknown_cli_option_is_a_single_json_compiler_error(self):
        result = subprocess.run(
            [
                str(MONAD),
                str(self.source),
                "--diagnostic-format=json",
                "--not-a-real-option",
            ],
            cwd=ROOT,
            env=self.env,
            text=True,
            capture_output=True,
            timeout=30,
        )
        self.assertNotEqual(result.returncode, 0)
        records = [json.loads(line) for line in result.stderr.splitlines()]
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00003")
        self.assertEqual(records[0]["name"], "unknown-command-line-option")
        self.assertEqual(records[0]["severity"], "error")
        self.assertEqual(records[0]["warning_flag"], None)

    def test_unexpected_positional_argument_has_separate_identity(self):
        result = subprocess.run(
            [
                str(MONAD),
                "--diagnostic-format=json",
                "format",
                str(self.source),
                "unexpected",
            ],
            cwd=ROOT,
            env=self.env,
            text=True,
            capture_output=True,
            timeout=30,
        )
        self.assertNotEqual(result.returncode, 0)
        records = [json.loads(line) for line in result.stderr.splitlines()]
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00006")
        self.assertEqual(records[0]["name"], "unexpected-command-line-argument")
        self.assertEqual(records[0]["severity"], "error")

    def test_cli_invocation_errors_use_structured_diagnostics(self):
        for arguments, expected_code, expected_name in (
            (["eval"], "MON-00022", "invalid-command-invocation"),
            ([str(self.source), "-o"], "MON-00023", "missing-option-argument"),
            (["debug", "file.mon", "--debug-fps"],
             "MON-00023", "missing-option-argument"),
            (["debug", "file.mon", "--debug-fps", "zero"],
             "MON-00024", "invalid-option-value"),
            (["repl", "--attach", "0"], "MON-00025", "invalid-process-id"),
        ):
            with self.subTest(arguments=arguments):
                result = subprocess.run(
                    [
                        str(MONAD),
                        "--diagnostic-format=json",
                        *arguments,
                    ],
                    cwd=ROOT,
                    env=self.env,
                    text=True,
                    capture_output=True,
                    timeout=30,
                )
                self.assertNotEqual(result.returncode, 0)
                records = [
                    json.loads(line)
                    for line in result.stderr.splitlines()
                    if line.strip()
                ]
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(records[0]["code"], expected_code)
                self.assertEqual(records[0]["name"], expected_name)
                self.assertEqual(records[0]["severity"], "error")
                self.assertIsNone(records[0]["primary_span"]["file"])
                self.assertEqual(records[0]["primary_span"]["line"], 0)

    def test_native_emitter_failures_use_registered_json_diagnostics(self):
        missing_input = self.work / "missing native input.mdir"
        invalid_input = self.work / "invalid native input.mdir"
        invalid_input.write_bytes(b"not an MDIR file")
        for input_path, expected_code, expected_name in (
            (missing_input, "MON-00028", "native-input-open-failed"),
            (invalid_input, "MON-00029", "native-input-load-failed"),
        ):
            with self.subTest(input_path=input_path):
                result = subprocess.run(
                    [
                        str(MONAD),
                        "--diagnostic-format=json",
                        "emit-x86-64",
                        str(input_path),
                    ],
                    cwd=ROOT,
                    env=self.env,
                    text=True,
                    capture_output=True,
                    timeout=30,
                )
                self.assertNotEqual(result.returncode, 0)
                records = [
                    json.loads(line)
                    for line in result.stderr.splitlines()
                    if line.strip()
                ]
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(records[0]["code"], expected_code)
                self.assertEqual(records[0]["name"], expected_name)
                self.assertEqual(records[0]["severity"], "error")
                self.assertIsNone(records[0]["primary_span"]["file"])

    def test_ffi_debug_output_does_not_pollute_json_or_program_output(self):
        for debug_enabled in (False, True):
            with self.subTest(debug_enabled=debug_enabled):
                env = self.env.copy()
                env["MONAD_FFI_DEBUG"] = "1" if debug_enabled else "0"
                result = subprocess.run(
                    [
                        str(MONAD),
                        "--diagnostic-format=json",
                        "eval",
                        '(begin (include "signal.h") 42)',
                    ],
                    cwd=ROOT,
                    env=env,
                    text=True,
                    capture_output=True,
                    timeout=120,
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stdout, "42\n")
                self.assertEqual(result.stderr, "")

    def test_codegen_ast_debug_output_is_suppressed_in_json_mode(self):
        env = self.env.copy()
        env["MONAD_CODEGEN_AST_DEBUG"] = "1"
        result = subprocess.run(
            [
                str(MONAD),
                "--diagnostic-format=json",
                "eval",
                "(+ 1 2)",
            ],
            cwd=ROOT,
            env=env,
            text=True,
            capture_output=True,
            timeout=120,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, "3\n")
        self.assertEqual(result.stderr, "")

    def test_codegen_debug_output_is_suppressed_in_json_mode(self):
        cases = (
            ("MONAD_DATA_DEBUG", self.deriving_source, "Constructor:"),
            (
                "MONAD_COLL_DEBUG",
                '(module Main)\n(show ("left" ++ "right"))\n',
                "[codegen ++]",
            ),
            (
                "MONAD_MONO_DEBUG",
                "(module Main)\n"
                "(define identity (lambda (x) x))\n"
                "(show (identity 1))\n",
                "[mono]",
            ),
            ("MONAD_IMPORT_DEBUG", BUILD_SOURCE, "[import-debug]"),
            (
                "MONAD_MODULE_DEBUG",
                "(module Main)\n"
                "(define identity (lambda (x) x))\n"
                "(show (identity 1))\n",
                "[module-export]",
            ),
            (
                "MONAD_DEP_DEBUG",
                "(module Main)\n"
                "(define identity (lambda ([x : Int] -> Int) x))\n"
                "(show (identity 1))\n",
                "[dep-lambda-param]",
            ),
            (
                "MONAD_READER_DEBUG",
                "reader-block block_ expand-block\n"
                "module Main\n"
                "(show 1)\n",
                "[reader-block]",
            ),
            (
                "MONAD_WISP_DEBUG",
                "module Main\nshow 1\n",
                "[wisp] push",
            ),
            ("MONAD_TYPECLASS_DEBUG", BUILD_SOURCE, "Class:"),
        )
        for variable, source_input, expected_trace in cases:
            with self.subTest(variable=variable):
                if isinstance(source_input, Path):
                    source = source_input
                else:
                    source = self.work / f"{variable}.mon"
                    source.write_text(source_input, encoding="utf-8")
                env = self.env.copy()
                env[variable] = "1"
                human_result = subprocess.run(
                    [
                        str(MONAD),
                        str(source),
                        "-o",
                        str(self.work / f"human-{variable}"),
                    ],
                    cwd=ROOT,
                    env=env,
                    text=True,
                    capture_output=True,
                    timeout=120,
                )
                self.assertEqual(human_result.returncode, 0, human_result.stderr)
                self.assertIn(
                    expected_trace,
                    human_result.stdout + human_result.stderr,
                )
                result, _, _ = self.compile([], source, env)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stdout, "")

    def test_package_module_debug_respects_json_output_policy(self):
        project = self.work / "package-module-debug"
        source_dir = project / "src"
        source_dir.mkdir(parents=True)
        (source_dir / "Main.mon").write_text(BUILD_SOURCE, encoding="utf-8")
        (project / "package.yaml").write_text(
            "name: package-module-debug\n"
            "executables:\n"
            "  package-module-debug:\n"
            "    main: Main.mon\n"
            "    source-dirs: src\n",
            encoding="utf-8",
        )
        env = self.env.copy()
        env["MONAD_MODULE_DEBUG"] = "1"
        result = subprocess.run(
            [str(MONAD), "--diagnostic-format=json", "build"],
            cwd=project,
            env=env,
            text=True,
            capture_output=True,
            timeout=120,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn("[module-export]", result.stderr)
        for line in result.stderr.splitlines():
            if line.strip():
                json.loads(line)

    def test_repl_debug_traces_respect_json_output_policy(self):
        env = self.env.copy()
        env["MONAD_CACHE_TRACE"] = "1"
        env["MONAD_PROFILE_REPL_BOOT"] = "1"
        env["REPL_DUMP_IR"] = "1"
        human = subprocess.run(
            [str(MONAD), "repl"],
            cwd=ROOT,
            env=env,
            input="(+ 1 2)\n",
            text=True,
            capture_output=True,
            timeout=180,
        )
        self.assertEqual(human.returncode, 0, human.stderr)
        self.assertIn("[monad-repl-boot]", human.stderr)
        self.assertIn("[monad-cache]", human.stderr)
        self.assertIn("=== IR ===", human.stderr)

        result = subprocess.run(
            [str(MONAD), "--diagnostic-format=json", "repl"],
            cwd=ROOT,
            env=env,
            input="(+ 1 2)\n",
            text=True,
            capture_output=True,
            timeout=180,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        for line in result.stderr.splitlines():
            if line.strip():
                json.loads(line)

    def test_reader_method_debug_respects_json_output_format(self):
        source = self.work / "top level method.mon"
        source.write_text(METHOD_TYPE_FILE_REQUIRED_SOURCE, encoding="utf-8")
        env = self.env.copy()
        env["MONAD_METHOD_DEBUG"] = "1"
        human = subprocess.run(
            [
                str(MONAD),
                str(source),
                "-o",
                str(self.work / "human-method-output"),
            ],
            cwd=ROOT,
            env=env,
            text=True,
            capture_output=True,
            timeout=120,
        )
        self.assertNotEqual(human.returncode, 0)
        self.assertIn("[reader-method]", human.stderr)

        result, records, _ = self.compile([], source, env)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertEqual([item["code"] for item in records], ["MON-00442"])

    def test_compiler_trace_output_is_suppressed_in_json_mode(self):
        env = self.env.copy()
        env["MONAD_QTT_DEBUG"] = "1"
        env["MONAD_QTT_SHADOW"] = "1"
        output_options = [
            "--trace-qtt",
            "--trace-dep",
            "--trace-codegen",
            "--trace-ast",
            "--trace-semantic",
            "--timings",
            "--verbose",
        ]
        human = subprocess.run(
            [
                str(MONAD),
                *output_options,
                str(self.source),
                "-o",
                str(self.work / "human-qtt-output"),
            ],
            cwd=ROOT,
            env=env,
            text=True,
            capture_output=True,
            timeout=120,
        )
        self.assertEqual(human.returncode, 0, human.stderr)
        self.assertIn("[qtt]", human.stdout + human.stderr)
        self.assertIn("[dep]", human.stdout + human.stderr)
        self.assertIn("desugared AST", human.stderr)
        self.assertIn("[timing]", human.stdout)

        result, _, _ = self.compile(output_options, self.source, env)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, "")

    def test_inference_debug_output_is_suppressed_in_json_mode(self):
        env = self.env.copy()
        env.pop("MONAD_CORE", None)
        env.pop("MONAD_CORE_CACHE", None)
        env["MONAD_INFER_CONSTRAINT_DEBUG"] = "1"
        result = subprocess.run(
            [
                str(MONAD),
                "--diagnostic-format=json",
                "eval",
                "(+ 1 2)",
            ],
            cwd=ROOT,
            env=env,
            text=True,
            capture_output=True,
            timeout=120,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, "3\n")
        self.assertEqual(result.stderr, "")

    def test_batch_inference_debug_output_is_suppressed_in_json_mode(self):
        env = self.env.copy()
        env["MONAD_INFER_CONSTRAINT_DEBUG"] = "1"
        result, records, _ = self.compile(["-Wall"], env=env)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual([item["code"] for item in records], ["MON-02002"])

    def test_repl_runtime_crash_uses_json_diagnostic_record(self):
        result = subprocess.run(
            [
                str(MONAD),
                "--diagnostic-format=json",
                "eval",
                '(begin (include "signal.h") (raise 11))',
            ],
            cwd=ROOT,
            env=self.env,
            text=True,
            capture_output=True,
            timeout=120,
        )
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        records = [json.loads(line) for line in result.stderr.splitlines()]
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00262")
        self.assertEqual(records[0]["name"], "runtime-crash")
        self.assertEqual(records[0]["severity"], "error")
        self.assertEqual(records[0]["original_severity"], "error")
        self.assertEqual(records[0]["message"], "runtime crash (SIGSEGV) in JIT code")
        self.assertIsNone(records[0]["primary_span"]["file"])

    def test_invalid_c_header_reports_one_json_ffi_diagnostic(self):
        source = self.work / "invalid C header import.mon"
        source.write_text(
            "(module Main)\n"
            '(include "missing-monad-diagnostic-header.h")\n',
            encoding="utf-8",
        )
        result, records, _ = self.compile([], source=source)
        self.assertNotEqual(result.returncode, 0, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00296", records[0])
        self.assertEqual(records[0]["name"], "ffi-header-parse-failed")
        self.assertEqual(records[0]["severity"], "error")
        self.assertEqual(records[0]["original_severity"], "error")
        self.assertNotIn("\x1b", result.stderr)

    def test_unknown_effect_in_handler_profile_has_specific_diagnostic(self):
        source = self.work / "unknown handled effect.mon"
        source.write_text(
            "(module Main)\n"
            "(effect-handler Demo.Bad Missing.effect 0 True)\n",
            encoding="utf-8",
        )
        result, records, _ = self.compile([], source=source)
        self.assertNotEqual(result.returncode, 0, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00522", records[0])
        self.assertEqual(records[0]["name"], "unknown-handled-effect")
        self.assertEqual(records[0]["severity"], "error")
        self.assertEqual(records[0]["original_severity"], "error")
        self.assertEqual(records[0]["primary_span"]["line"], 2)

    def test_builtin_cannot_be_used_as_mutable_storage(self):
        source = self.work / "builtin assignment.mon"
        source.write_text(
            "(module Main)\n"
            "(set! show 1)\n",
            encoding="utf-8",
        )
        result, records, _ = self.compile([], source=source)
        self.assertNotEqual(result.returncode, 0, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00547", records[0])
        self.assertEqual(records[0]["name"], "builtin-value-not-addressable")
        self.assertEqual(records[0]["severity"], "error")
        self.assertEqual(records[0]["primary_span"]["line"], 2)

    def test_empty_array_without_annotation_has_specific_diagnostic(self):
        source = self.work / "empty array without annotation.mon"
        source.write_text(
            "(module Main)\n"
            "(define xs [])\n",
            encoding="utf-8",
        )
        result, records, _ = self.compile([], source=source)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00565", records[0])
        self.assertEqual(records[0]["name"], "empty-array-needs-type")
        self.assertEqual(records[0]["severity"], "error")

    def test_calling_a_non_function_variable_has_a_stable_diagnostic(self):
        source = self.work / "call non-function variable.mon"
        source.write_text(
            "(module Main)\n"
            "(define value 1)\n"
            "(show (value))\n",
            encoding="utf-8",
        )
        result, records, _ = self.compile([], source=source)
        self.assertNotEqual(result.returncode, 0, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00549", records[0])
        self.assertEqual(records[0]["name"], "value-not-callable")
        self.assertEqual(records[0]["severity"], "error")
        self.assertEqual(records[0]["primary_span"]["line"], 3)

    def test_inline_assembly_expression_has_specific_diagnostic(self):
        source = self.work / "inline assembly expression.mon"
        source.write_text(
            "(module Main)\n"
            "(show (asm nop))\n",
            encoding="utf-8",
        )
        result, records, _ = self.compile([], source=source)
        self.assertNotEqual(result.returncode, 0, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00548", records[0])
        self.assertEqual(records[0]["name"], "inline-asm-outside-function-body")
        self.assertEqual(records[0]["severity"], "error")
        span = records[0]["primary_span"]
        self.assertEqual(span["line"], 2)
        self.assertGreater(span["column"], 0)

        human = subprocess.run(
            [
                str(MONAD),
                "--diagnostic-format=human",
                str(source),
                "-o",
                str(self.work / "human-inline-assembly"),
            ],
            cwd=ROOT,
            env=self.env,
            text=True,
            capture_output=True,
            timeout=120,
        )
        self.assertNotEqual(human.returncode, 0)
        self.assertIn("error[MON-00548]", human.stderr)
        self.assertIn("2 | (show (asm nop))", human.stderr)
        self.assertIn("^", human.stderr)
        self.assertNotIn("\x1b", human.stderr)

    def test_loop_form_errors_have_distinct_diagnostic_ids(self):
        cases = (
            (
                "(module Main)\n(for item in [1] (show item))\n",
                "MON-00555",
                "unsupported-for-iterator-syntax",
            ),
            (
                "(module Main)\n(with [name] name)\n",
                "MON-00553",
                "invalid-with-bindings",
            ),
        )
        for index, (contents, code, name) in enumerate(cases):
            with self.subTest(code=code):
                source = self.work / f"loop-form-{index}.mon"
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile([], source=source)
                self.assertNotEqual(result.returncode, 0, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(
                    (records[0]["code"], records[0]["name"]), (code, name)
                )
                self.assertEqual(records[0]["severity"], "error")

    def test_codegen_form_validation_has_stable_diagnostic_ids(self):
        cases = (
            ("(module Main)\n(code 1)\n", "MON-00571",
             "invalid-code-introspection-name"),
            ("(module Main)\n(undefined)\n", "MON-00574",
             "undefined-outside-function"),
        )
        for index, (contents, code, name) in enumerate(cases):
            with self.subTest(code=code):
                source = self.work / f"codegen-form-{index}.mon"
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile([], source=source)
                self.assertNotEqual(result.returncode, 0, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(
                    (records[0]["code"], records[0]["name"]), (code, name)
                )
                self.assertEqual(records[0]["severity"], "error")

    def test_configuration_warning_obeys_final_cli_policy_and_format(self):
        broken_home = self.work / "broken configuration home"
        broken_home.mkdir()
        (broken_home / ".config").write_text("not a directory",
                                              encoding="utf-8")
        env = self.env.copy()
        env["HOME"] = str(broken_home)
        for options, expected_status, expected_severity in (
            ([], 0, "warning"),
            (["-Wno-configuration"], 0, None),
            (["-Werror=configuration"], 1, "error"),
        ):
            with self.subTest(options=options):
                result = subprocess.run(
                    [
                        str(MONAD),
                        "--diagnostic-format=json",
                        *options,
                        "eval",
                        "1",
                    ],
                    cwd=ROOT,
                    env=env,
                    text=True,
                    capture_output=True,
                    timeout=30,
                )
                self.assertEqual(result.returncode, expected_status,
                                 result.stderr)
                records = [
                    json.loads(line)
                    for line in result.stderr.splitlines()
                    if line.strip()
                ]
                if expected_severity is None:
                    self.assertEqual(records, [])
                else:
                    self.assertEqual(len(records), 1, result.stderr)
                    self.assertEqual(records[0]["code"], "MON-02014")
                    self.assertEqual(records[0]["name"],
                                     "config-directory-create-failed")
                    self.assertEqual(records[0]["severity"], expected_severity)
                    self.assertEqual(records[0]["original_severity"], "warning")
                    self.assertEqual(records[0]["warning_flag"],
                                     "-Wconfiguration")

    def test_incremental_state_warnings_have_category_policy(self):
        for index, (options, expected_count, expected_severity) in enumerate((
            (["-Wextra"], 1, "warning"),
            (["-Wextra", "-Wno-incremental-state"], 0, None),
            (["-Werror=incremental-state"], 1, "error"),
        )):
            with self.subTest(options=options):
                project = self.work / f"incremental-state-{index}"
                source_dir = project / "src"
                build_dir = project / "build"
                source_dir.mkdir(parents=True)
                build_dir.mkdir()
                (source_dir / "Main.mon").write_text(
                    BUILD_SOURCE, encoding="utf-8"
                )
                (project / "package.yaml").write_text(
                    "name: incremental-state-test\n"
                    "executables:\n"
                    "  incremental-state-test:\n"
                    "    main: Main.mon\n"
                    "    source-dirs: src\n",
                    encoding="utf-8",
                )
                (build_dir / ".monad_cache").mkdir()
                result = subprocess.run(
                    [
                        str(MONAD),
                        "--diagnostic-format=json",
                        *options,
                        "build",
                    ],
                    cwd=project,
                    env=self.env,
                    text=True,
                    capture_output=True,
                    timeout=120,
                )
                self.assertEqual(result.returncode, 0 if expected_severity ==
                                 "warning" or expected_severity is None else 1,
                                 result.stderr)
                records = [
                    json.loads(line)
                    for line in result.stderr.splitlines()
                    if line.strip()
                ]
                if expected_count == 0:
                    self.assertEqual(records, [])
                else:
                    self.assertTrue(records, result.stderr)
                    self.assertTrue(all(
                        item["code"] == "MON-02015" for item in records
                    ))
                    self.assertEqual(records[0]["severity"], expected_severity)

    def test_dependent_unsolved_metavariable_warning_obeys_policy(self):
        env = self.env.copy()
        env["MONAD_DEP_WARNINGS"] = "1"

        result, records, _ = self.compile(
            [], source=ROOT / "tests/parser/parser-multiline-adt-constructors.mon",
            env=env,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(records, result.stderr)
        for record in records:
            self.assertEqual(record["code"], "MON-02017")
            self.assertEqual(record["name"], "unsolved-metavariables")
            self.assertEqual(record["severity"], "warning")
            self.assertEqual(record["original_severity"], "warning")
            self.assertEqual(record["warning_flag"], "-Wunsolved-metavariables")
            self.assertIn("unsolved metavariable(s) remain", record["message"])
            self.assertEqual(record["primary_span"]["line"], 0)
            self.assertEqual(record["primary_span"]["column"], 0)
        self.assertNotIn("\x1b", result.stderr)

        result, records, _ = self.compile(
            ["-Wno-unsolved-metavariables"],
            source=ROOT / "tests/parser/parser-multiline-adt-constructors.mon",
            env=env,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(records, [])

        result, records, _ = self.compile(
            ["-Werror=unsolved-metavariables"],
            source=ROOT / "tests/parser/parser-multiline-adt-constructors.mon",
        )
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertTrue(records, result.stderr)
        for record in records:
            self.assertEqual(record["code"], "MON-02017")
            self.assertEqual(record["name"], "unsolved-metavariables")
            self.assertEqual(record["severity"], "error")
            self.assertEqual(record["original_severity"], "warning")
            self.assertEqual(record["warning_flag"], "-Wunsolved-metavariables")
            self.assertIn("unsolved metavariable(s) remain", record["message"])
            self.assertEqual(record["primary_span"]["line"], 0)
        self.assertNotIn("\x1b", result.stderr)

    def test_typeclass_superclass_failure_uses_structured_error(self):
        result, records, _ = self.compile([], source=self.unknown_superclass_source)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        diagnostic = records[0]
        self.assertEqual(diagnostic["code"], "MON-00034")
        self.assertEqual(diagnostic["name"], "unknown-typeclass-superclass")
        self.assertEqual(diagnostic["severity"], "error")
        self.assertEqual(diagnostic["original_severity"], "error")
        self.assertIsNone(diagnostic["warning_flag"])
        self.assertIn("unknown superclass 'Missing'", diagnostic["message"])
        self.assertEqual(diagnostic["primary_span"]["line"], 3)

        result, records, _ = self.compile([], source=self.unknown_instance_source)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        diagnostic = records[0]
        self.assertEqual(diagnostic["code"], "MON-00043")
        self.assertEqual(diagnostic["name"], "unknown-typeclass-instance")
        self.assertEqual(diagnostic["severity"], "error")
        self.assertIn("unknown class 'Missing'", diagnostic["message"])

    def test_dependent_constructor_validation_uses_stable_error_ids(self):
        cases = (
            (
                ROOT
                / "tests/codegen/errors/adt-pattern-coverage/"
                "atom.type.dep.indexed-gadt.negative-recursion/"
                "indexed-gadt-negative-recursion.mon",
                "MON-00044",
                "non-strictly-positive-constructor",
                "not strictly positive",
            ),
            (
                self.invalid_indexed_constructor_source,
                "MON-00045",
                "invalid-indexed-constructor-result",
                "must return Wrong applied to 1 indices",
            ),
        )
        for source, code, name, message in cases:
            with self.subTest(code=code):
                result, records, _ = self.compile([], source=source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                diagnostic = records[0]
                self.assertEqual(diagnostic["code"], code)
                self.assertEqual(diagnostic["name"], name)
                self.assertEqual(diagnostic["severity"], "error")
                self.assertEqual(diagnostic["original_severity"], "error")
                self.assertIn(message, diagnostic["message"])

    def test_explicit_judgment_preserves_dependent_error_identity(self):
        source = self.work / "dependent-judgment-type-mismatch.mon"
        source.write_text(
            "(module Main)\n"
            "x = 3\n"
            "proof = {x: Int} ⊢ x + 3 : Bool\n",
            encoding="utf-8",
        )
        result, records, _ = self.compile([], source=source)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00092", records[0])
        self.assertEqual(records[0]["name"], "dependent-type-mismatch")
        self.assertEqual(records[0]["primary_span"]["line"], 3)

    def test_codegen_unresolved_name_uses_structured_error(self):
        result, records, _ = self.compile([], source=self.unbound_name_source)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        diagnostic = records[0]
        self.assertEqual(diagnostic["code"], "MON-00046")
        self.assertEqual(diagnostic["name"], "unresolved-name")
        self.assertEqual(diagnostic["severity"], "error")
        self.assertIn("unbound variable: missing", diagnostic["message"])
        self.assertEqual(diagnostic["primary_span"]["line"], 2)

    def test_unknown_function_uses_unresolved_name_identity(self):
        source = self.work / "unknown-function-call.mon"
        source.write_text(
            "(module Main)\n"
            "(missing 1)\n",
            encoding="utf-8",
        )
        result, records, _ = self.compile([], source=source)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00046", records[0])
        self.assertEqual(records[0]["name"], "unresolved-name")
        self.assertEqual(records[0]["primary_span"]["line"], 2)
        self.assertIn("missing", records[0]["message"])

    def test_codegen_missing_members_have_distinct_diagnostic_ids(self):
        cases = (
            (
                NO_METHOD_SOURCE,
                "MON-00493",
                "no-method-for-type",
                3,
                "has no method 'absent'",
            ),
            (
                UNKNOWN_LAYOUT_FIELD_SOURCE,
                "MON-00494",
                "unknown-layout-field",
                4,
                "layout 'Point' has no field 'y'",
            ),
        )
        for index, (contents, code, name, line, message) in enumerate(cases):
            with self.subTest(code=code):
                source = self.work / f"missing-member-{index}.mon"
                source.write_text(contents, encoding="utf-8")
                result, records, _ = self.compile([], source=source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                diagnostic = records[0]
                self.assertEqual((diagnostic["code"], diagnostic["name"]),
                                 (code, name))
                self.assertEqual(
                    (diagnostic["severity"], diagnostic["original_severity"]),
                    ("error", "error"),
                )
                self.assertEqual(diagnostic["primary_span"]["line"], line)
                self.assertIn(message, diagnostic["message"])

    def test_builtin_arity_uses_a_stable_diagnostic_identity(self):
        cases = (
            "(not)\n",
            "(append [1])\n",
            '(starts-with? "prefix")\n',
            "(__index [1])\n",
            "(pair?)\n",
            "(set! x)\n",
            "(Set?)\n",
            "(collection?)\n",
            "(Map?)\n",
            "(mod 1)\n",
            "(quote)\n",
            "(quasiquote)\n",
            "(do)\n",
            "(if True)\n",
            "(with)\n",
            "(when True)\n",
            "(unless True)\n",
            "(while True)\n",
            "(for)\n",
            "(doc)\n",
            "(??)\n",
            "(~)\n",
            "(<:)\n",
            "(cons)\n",
            "(Int)\n",
            "((lambda ([x : Int]) x))\n",
        )
        for index, text in enumerate(cases):
            with self.subTest(index=index):
                source = self.work / f"bad-builtin-arity-{index}.mon"
                source.write_text(text, encoding="utf-8")
                result, records, _ = self.compile([], source=source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(records[0]["code"], "MON-00500", records[0])
                self.assertEqual(records[0]["name"], "builtin-arity-mismatch")
                self.assertEqual(
                    records[0]["primary_span"]["line"], 1, records[0]
                )

    def test_define_without_binding_uses_specific_diagnostic(self):
        source = self.work / "define-without-binding.mon"
        source.write_text("(define)\n", encoding="utf-8")
        result, records, _ = self.compile([], source=source)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00477")
        self.assertEqual(records[0]["name"], "define-binding-name-required")
        self.assertEqual(records[0]["primary_span"]["line"], 1)

    def test_string_suffix_type_mismatch_has_specific_diagnostic(self):
        expressions = (
            '(__rt_starts_with? "abc" 1)',
            '(starts-with? "abc" 1)',
        )
        for index, expression in enumerate(expressions):
            with self.subTest(expression=expression):
                source = self.work / f"string-suffix-type-mismatch-{index}.mon"
                source.write_text(
                    f"(module Main)\n(show {expression})\n",
                    encoding="utf-8",
                )
                result, records, _ = self.compile([], source=source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(records[0]["code"], "MON-00495", records[0])
                self.assertEqual(records[0]["name"], "incompatible-types")
                self.assertEqual(records[0]["primary_span"]["line"], 2)

    def test_missing_typeclass_instance_has_specific_diagnostic(self):
        source = self.work / "missing-typeclass-instance.mon"
        source.write_text(
            "(module Main)\n"
            "(data Wrapped Wrap Int)\n"
            "(show (= (Wrap 1) (Wrap 1)))\n",
            encoding="utf-8",
        )
        result, records, _ = self.compile([], source=source)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00508", records[0])
        self.assertEqual(records[0]["name"], "typeclass-instance-not-found")
        self.assertEqual(records[0]["primary_span"]["line"], 3)

    def test_field_access_on_non_layout_has_specific_diagnostic(self):
        source = self.work / "field-access-on-nested-scalar.mon"
        source.write_text(
            "(module Main)\n"
            "(layout Point [x :: Int])\n"
            "(layout Other [y :: Int])\n"
            "(define p (Point 42))\n"
            "(show p.x.y)\n",
            encoding="utf-8",
        )
        result, records, _ = self.compile([], source=source)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00511", records[0])
        self.assertEqual(records[0]["name"], "invalid-field-access")
        self.assertEqual(records[0]["primary_span"]["line"], 5)

    def test_unknown_layout_field_type_has_specific_diagnostic(self):
        source = self.work / "unknown-layout-field-type.mon"
        source.write_text(
            "(module Main)\n"
            "(layout Point [x :: MissingType])\n",
            encoding="utf-8",
        )
        result, records, _ = self.compile([], source=source)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00512", records[0])
        self.assertEqual(records[0]["name"], "unknown-type-name")
        self.assertEqual(records[0]["primary_span"]["line"], 2)

    def test_local_generic_method_value_has_specific_diagnostic(self):
        source = self.work / "local-generic-method-value.mon"
        source.write_text(
            "(module Main)\n"
            "(class Inspect a where (inspect) :: a -> Int)\n"
            "(define f inspect)\n",
            encoding="utf-8",
        )
        result, records, _ = self.compile([], source=source)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00510", records[0])
        self.assertEqual(
            records[0]["name"], "generic-typeclass-method-used-as-value"
        )
        self.assertEqual(records[0]["primary_span"]["line"], 3)



    def test_hm_call_type_mismatch_uses_incompatible_types(self):
        source = self.work / "hm-call-type-mismatch.mon"
        source.write_text(
            "(module Main)\n"
            "(define (inc [x : Int] -> Int) (+ x 1))\n"
            '(inc "not an integer")\n',
            encoding="utf-8",
        )
        result, records, _ = self.compile([], source=source)
        errors = [record for record in records
                  if record["severity"] in ("error", "fatal")]
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(errors), 1, result.stderr)
        self.assertEqual(errors[0]["code"], "MON-00495")
        self.assertEqual(errors[0]["name"], "incompatible-types")
        self.assertIn("expected type", errors[0]["message"].lower())

    def test_assignment_requires_a_mutable_location(self):
        source = self.work / "bad-assignment-target.mon"
        source.write_text("(set! 42 3)\n", encoding="utf-8")
        result, records, _ = self.compile([], source=source)
        errors = [record for record in records
                  if record["severity"] in ("error", "fatal")]
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(errors), 1, result.stderr)
        self.assertEqual(errors[0]["code"], "MON-00501")
        self.assertEqual(errors[0]["name"], "non-lvalue-assignment-target")
        self.assertEqual(errors[0]["primary_span"]["line"], 1)

    def test_finite_literal_membership_uses_its_existing_diagnostic_id(self):
        source = (ROOT / "tests/codegen/errors/finite-type-set/"
                  "atom.type.dep.finite-type-set.non-member-literal/"
                  "finite-type-set-non-member-literal.mon")
        result, records, _ = self.compile([], source=source)
        errors = [record for record in records
                  if record["severity"] in ("error", "fatal")]
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(errors), 1, result.stderr)
        self.assertEqual(errors[0]["code"], "MON-00091")
        self.assertEqual(errors[0]["name"], "finite-literal-not-member")
        self.assertIn("is not an inhabitant of finite type",
                      errors[0]["message"])

    def test_bounded_array_length_violation_uses_structured_error(self):
        source = (ROOT / "tests/codegen/types/hm/collections/"
                  "shape-type-sugar/atom.type.hm.collections."
                  "shape-type-sugar.001/bounded_array_overflow.mon")
        result, records, _ = self.compile([], source=source)
        errors = [record for record in records
                  if record["severity"] in ("error", "fatal")]
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(errors), 1, result.stderr)
        self.assertEqual(errors[0]["code"], "MON-00502")
        self.assertEqual(errors[0]["name"], "array-length-out-of-bounds")
        self.assertEqual(errors[0]["primary_span"]["line"], 19)

    def test_fixed_array_length_mismatch_uses_structured_error(self):
        source = (ROOT / "tests/codegen/errors/compile-fail/"
                  "atom.codegen.90.diagnostics.compile.fail.rt.codegen.err."
                  "array.size.mismatch/rt_codegen_err_array_size_mismatch.mon")
        result, records, _ = self.compile([], source=source)
        errors = [record for record in records
                  if record["severity"] in ("error", "fatal")]
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(errors), 1, result.stderr)
        self.assertEqual(errors[0]["code"], "MON-00502")
        self.assertEqual(errors[0]["name"], "array-length-out-of-bounds")
        self.assertEqual(errors[0]["primary_span"]["line"], 22)
        self.assertIn("array size mismatch", errors[0]["message"])

    def test_array_call_arity_uses_structured_error(self):
        source = (ROOT / "tests/codegen/errors/precise-arity/"
                  "atom.codegen.diagnostic.codegen.branch.array.call.too."
                  "many.args.connected/"
                  "codegen-branch-array-call-too-many-args-connected.mon")
        result, records, _ = self.compile([], source=source)
        errors = [record for record in records
                  if record["severity"] in ("error", "fatal")]
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(errors), 1, result.stderr)
        self.assertEqual(errors[0]["code"], "MON-00505")
        self.assertEqual(errors[0]["name"], "array-call-arity-mismatch")
        self.assertGreater(errors[0]["primary_span"]["line"], 0)

    def test_count_on_scalar_uses_non_collection_diagnostic(self):
        source = (ROOT / "tests/codegen/errors/compile-fail/"
                  "atom.codegen.90.diagnostics.compile.fail.rt.codegen.err."
                  "count.unsupported/rt_codegen_err_count_unsupported.mon")
        result, records, _ = self.compile([], source=source)
        errors = [record for record in records
                  if record["severity"] in ("error", "fatal")]
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(errors), 1, result.stderr)
        self.assertEqual(errors[0]["code"], "MON-00498")
        self.assertEqual(errors[0]["name"], "not-a-collection")
        self.assertIn("count", errors[0]["message"])

    def test_unhandled_effect_operation_uses_structured_error(self):
        source = self.work / "unhandled-effect.mon"
        source.write_text(
            "(effect Demo.Unhandled.raise exception raise 0 False)\n"
            "(define value (perform Demo.Unhandled.raise 7))\n",
            encoding="utf-8",
        )
        result, records, _ = self.compile([], source=source)
        errors = [record for record in records
                  if record["severity"] in ("error", "fatal")]
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(errors), 1, result.stderr)
        self.assertEqual(errors[0]["code"], "MON-00503")
        self.assertEqual(errors[0]["name"], "unhandled-effect-operation")
        self.assertEqual(errors[0]["primary_span"]["line"], 2)
        self.assertIn("unhandled effect operation", errors[0]["message"])

    def test_unknown_module_prefix_uses_structured_error(self):
        result, records, _ = self.compile(
            [], source=self.unknown_module_prefix_source
        )
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00065")
        self.assertEqual(records[0]["name"], "unknown-module-prefix")
        self.assertEqual(records[0]["severity"], "error")
        self.assertEqual(records[0]["primary_span"]["line"], 2)

    def test_dependent_type_mismatch_uses_structured_error(self):
        result, records, _ = self.compile(
            [], source=self.dependent_type_mismatch_source
        )
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        diagnostic = records[0]
        self.assertEqual(diagnostic["code"], "MON-00092")
        self.assertEqual(diagnostic["name"], "dependent-type-mismatch")
        self.assertEqual(diagnostic["severity"], "error")
        self.assertEqual(diagnostic["original_severity"], "error")
        self.assertIn("Couldn't match expected type", diagnostic["message"])
        self.assertEqual(diagnostic["primary_span"]["line"], 2)

    def test_dependent_pattern_coverage_keeps_semantic_ids(self):
        cases = (
            (
                ROOT
                / "tests/codegen/errors/adt-pattern-coverage/"
                "atom.type.dep.adt-pattern-coverage.non-exhaustive/"
                "adt-pattern-coverage-non-exhaustive.mon",
                "MON-00094",
                "non-exhaustive-dependent-adt-patterns",
            ),
            (
                ROOT
                / "tests/codegen/errors/adt-pattern-coverage/"
                "atom.type.dep.adt-pattern-coverage.product/"
                "adt-pattern-coverage-product.mon",
                "MON-00099",
                "non-exhaustive-finite-product-patterns",
            ),
        )
        for source, code, name in cases:
            with self.subTest(name=name):
                result, records, _ = self.compile([], source=source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(records[0]["code"], code)
                self.assertEqual(records[0]["name"], name)
                self.assertEqual(records[0]["severity"], "error")

    def test_nat_literal_equations_preserve_the_infinite_tail_in_coverage(self):
        source = self.work / "Nat literal pattern coverage.mon"
        source.write_text(NAT_LITERAL_PATTERN_SOURCE, encoding="utf-8")
        result = subprocess.run(
            [str(MONAD), "test", str(source)],
            cwd=ROOT,
            env=self.env,
            text=True,
            capture_output=True,
            timeout=120,
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_source_open_failure_uses_structured_error(self):
        missing = self.work / "absent source.mon"
        result, records, _ = self.compile([], source=missing)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00063")
        self.assertEqual(records[0]["name"], "source-file-open-failed")
        self.assertEqual(records[0]["severity"], "error")
        self.assertIn(str(missing), records[0]["message"])

    def test_header_command_failures_use_structured_diagnostics(self):
        invalid_input = self.work / "not a Monad source.txt"
        invalid_input.write_text("not source", encoding="utf-8")
        inaccessible_directory = self.work / "header directory link"
        inaccessible_directory.symlink_to(self.home, target_is_directory=True)
        cases = (
            (invalid_input, "MON-00067", "invalid-header-input"),
            (
                inaccessible_directory,
                "MON-00068",
                "header-source-traversal-failed",
            ),
        )
        for path, code, name in cases:
            with self.subTest(name=name):
                result = subprocess.run(
                    [
                        str(MONAD),
                        "--diagnostic-format=json",
                        "header",
                        str(path),
                    ],
                    cwd=ROOT,
                    env=self.env,
                    text=True,
                    capture_output=True,
                    timeout=120,
                )
                records = [
                    json.loads(line)
                    for line in result.stderr.splitlines()
                    if line.strip()
                ]
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(records[0]["code"], code)
                self.assertEqual(records[0]["name"], name)
                self.assertEqual(records[0]["severity"], "error")

    def test_batch_input_failures_use_structured_diagnostics(self):
        cases = (
            (
                "bad input\t\n",
                "MON-00070",
                "invalid-batch-job",
                "line 1",
            ),
            ("", "MON-00072", "empty-batch-input", "no compilation jobs"),
        )
        for batch_input, code, name, message in cases:
            with self.subTest(name=name):
                result = subprocess.run(
                    [str(MONAD), "--diagnostic-format=json", "batch"],
                    cwd=ROOT,
                    env=self.env,
                    input=batch_input,
                    text=True,
                    capture_output=True,
                    timeout=120,
                )
                records = [
                    json.loads(line)
                    for line in result.stderr.splitlines()
                    if line.strip()
                ]
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(records[0]["code"], code)
                self.assertEqual(records[0]["name"], name)
                self.assertEqual(records[0]["severity"], "error")
                self.assertIn(message, records[0]["message"])

    def test_rejected_certified_interface_has_distinct_diagnostic(self):
        source = self.work / "certified importer.mon"
        source.write_text(
            "(module Main)\n(import Missing)\n(show 1)\n", encoding="utf-8"
        )
        (self.work / "Missing.module.o").write_bytes(b"unverified object\n")
        (self.work / "Missing.module.mqti").write_text(
            "not a certified interface\n", encoding="utf-8"
        )
        output = self.work / "certified importer output"
        result = subprocess.run(
            [
                str(MONAD),
                "--diagnostic-format=json",
                str(source),
                "-o",
                str(output),
            ],
            cwd=self.work,
            env=self.env,
            text=True,
            capture_output=True,
            timeout=120,
        )
        records = [
            json.loads(line)
            for line in result.stderr.splitlines()
            if line.strip()
        ]
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00110")
        self.assertEqual(
            records[0]["name"], "certified-module-interface-rejected"
        )
        self.assertIn("interface error=", records[0]["message"])

    def test_module_and_import_declaration_errors_have_stable_ids(self):
        expected = {
            "duplicate-module-declaration": "MON-00047",
            "invalid-module-declaration": "MON-00048",
            "invalid-import-declaration": "MON-00049",
            "invalid-import-alias": "MON-00052",
            "module-declaration-not-first": "MON-00050",
            "import-after-code": "MON-00051",
            "missing-import-module": "MON-00056",
        }
        for name, source in MODULE_IMPORT_ERROR_SOURCES:
            with self.subTest(name=name):
                path = self.work / f"{name}.mon"
                path.write_text(source, encoding="utf-8")
                result, records, _ = self.compile([], source=path)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(records[0]["name"], name)
                self.assertEqual(records[0]["code"], expected[name])
                self.assertEqual(records[0]["severity"], "error")

    def test_keyword_constructor_failures_have_distinct_diagnostic_ids(self):
        cases = (
            ("(Point :z 1 :y 2)\n", "MON-00008",
             "unknown-keyword-constructor-field"),
            ("(Point :x 1 :x 2)\n", "MON-00009",
             "duplicate-keyword-constructor-field"),
            ("(Point :x 1)\n", "MON-00010",
             "missing-keyword-constructor-field"),
            ("(Point :x 1 2 :y 3)\n", "MON-00007",
             "mixed-keyword-constructor-arguments"),
        )
        for expression, code, name in cases:
            with self.subTest(code=code):
                source = self.work / f"{name}.mon"
                source.write_text(
                    KEYWORD_LAYOUT + expression, encoding="utf-8"
                )
                result, records, _ = self.compile([], source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(records[0]["code"], code)
                self.assertEqual(records[0]["name"], name)
                self.assertEqual(records[0]["severity"], "error")
                self.assertEqual(records[0]["original_severity"], "error")
                self.assertIn("primary_span", records[0])

    def test_reader_syntax_failures_use_registry_ids_in_json(self):
        cases = (
            ("reader_syntax_invalid_rule.mon", "MON-00017",
             "invalid-reader-syntax-rule"),
            ("reader_syntax_conflict.mon", "MON-00018",
             "conflicting-reader-syntax-rule"),
        )
        for filename, code, name in cases:
            with self.subTest(code=code):
                source = ROOT / "tests" / "reader" / "syntax" / filename
                result, records, _ = self.compile([], source)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(len(records), 1, result.stderr)
                self.assertEqual(records[0]["code"], code)
                self.assertEqual(records[0]["name"], name)
                self.assertEqual(records[0]["severity"], "error")
                self.assertEqual(records[0]["original_severity"], "error")
                self.assertGreater(records[0]["primary_span"]["line"], 0)

    def test_reader_warnings_follow_category_and_promotion_policy(self):
        result, records, _ = self.compile([], self.type_style_source)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(len(records), 2, result.stderr)
        warning = next(item for item in records
                       if item["code"] == "MON-02013")
        self.assertEqual(warning["code"], "MON-02013")
        self.assertEqual(warning["name"], "lowercase-type-name")
        self.assertEqual(warning["severity"], "warning")
        self.assertEqual(warning["warning_flag"], "-Wtype-name-style")
        self.assertEqual(
            [item["code"] for item in records],
            ["MON-02013", "MON-00021"],
        )

        result, records, _ = self.compile(
            ["-Wno-type-name-style"], self.type_style_source
        )
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual([item["code"] for item in records], ["MON-00021"])

        result, records, _ = self.compile(
            ["-Werror=type-name-style"], self.type_style_source
        )
        self.assertEqual(result.returncode, 1, result.stderr)
        promoted = next(item for item in records
                        if item["code"] == "MON-02013")
        self.assertEqual(
            (promoted["severity"], promoted["original_severity"]),
            ("error", "warning"),
        )
        self.assertEqual(records[-1]["code"], "MON-00021")

    def test_every_registered_kind_is_present_in_the_catalogue(self):
        registry = (ROOT / "src/compiler_diagnostic.def").read_text(
            encoding="utf-8"
        )
        generated = subprocess.run(
            [sys.executable, "-B", "tools/markdoc.py"],
            cwd=ROOT / "mark",
            capture_output=True,
            text=True,
            check=False,
        )
        self.assertEqual(generated.returncode, 0, generated.stdout + generated.stderr)
        catalogue = (ROOT / "mark/build/html/diagnostics.html").read_text(
            encoding="utf-8"
        )
        entries = re.findall(
            r'MON_DIAG\(\s*\w+\s*,\s*(\d+)\s*,\s*"([^"]+)"\s*,'
            r'\s*"([^"]+)"',
            registry,
            re.DOTALL,
        )
        self.assertTrue(entries)
        codes = [code for _, code, _ in entries]
        names = [name for _, _, name in entries]
        duplicate_codes = sorted(
            code for code, count in Counter(codes).items() if count > 1
        )
        duplicate_names = sorted(
            name for name, count in Counter(names).items() if count > 1
        )
        self.assertEqual(duplicate_codes, [], "duplicate registry code IDs")
        self.assertEqual(duplicate_names, [], "duplicate registry names")
        rendered_entries = dict(
            re.findall(
                r"<tr><td><code>(MON-\d{5})</code></td>"
                r"<td><code>([^<]+)</code></td>",
                catalogue,
            )
        )
        self.assertEqual(
            len(rendered_entries),
            len(entries),
            "the Mark diagnostic page must render every registry entry once",
        )
        for number, code, name in entries:
            self.assertEqual(code, f"MON-{int(number):05d}")
            self.assertEqual(
                rendered_entries.get(code),
                name,
                f"{code} ({name}) is missing or mislabeled in the Mark catalogue",
            )


if __name__ == "__main__":
    unittest.main()
