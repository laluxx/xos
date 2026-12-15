import os
import subprocess
import tempfile
import unittest
from pathlib import Path

from src.testing.monad_binary import resolve_monad_binary


ROOT = Path(__file__).resolve().parents[3]
MONAD = resolve_monad_binary()


class WispGroupedInfixTests(unittest.TestCase):
    def compile_source(self, source_text: str):
        tmp = tempfile.TemporaryDirectory(prefix="monadc-wisp-infix-")
        tmpdir = Path(tmp.name)
        source = tmpdir / "Main.mon"
        source.write_text(source_text, encoding="utf-8")
        env = os.environ.copy()
        env["HOME"] = str(tmpdir / "home")
        env["MONAD_CORE"] = str(ROOT / "core")
        result = subprocess.run(
            [str(MONAD), "--trace=ast", str(source)],
            cwd=ROOT,
            env=env,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            check=False,
        )
        tmp.cleanup()
        return result

    def compile_and_run_source(self, source_text: str):
        with tempfile.TemporaryDirectory(prefix="monadc-wisp-run-") as td:
            tmpdir = Path(td)
            source = tmpdir / "Main.mon"
            output = tmpdir / "Main"
            source.write_text(source_text, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(tmpdir / "home")
            env["MONAD_CORE"] = str(ROOT / "core")
            built = subprocess.run(
                [str(MONAD), str(source), "-o", str(output)], cwd=ROOT,
                env=env, text=True, stdout=subprocess.PIPE,
                stderr=subprocess.PIPE, check=False,
            )
            if built.returncode != 0:
                return built, None
            ran = subprocess.run(
                [str(output)], cwd=ROOT, env=env, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
            )
            return built, ran

    def test_data_declaration_equals_is_not_promoted_to_an_expression(self):
        source_text = """\
module Main

data Maybe a
  = Nothing
  | Just a
"""
        with tempfile.TemporaryDirectory(prefix="monadc-wisp-data-") as tmp:
            tmpdir = Path(tmp)
            source = tmpdir / "Main.mon"
            source.write_text(source_text, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(tmpdir / "home")
            env["MONAD_CORE"] = str(ROOT / "core")

            result = subprocess.run(
                [str(MONAD), "--trace=ast", str(source)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                check=False,
            )

        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("(data Maybe Nothing | Just a)", result.stdout)
        self.assertNotIn("(= (data Maybe", result.stdout)

    def test_unguarded_concat_chain_lowers_every_operator(self):
        result = self.compile_source("""\
module Main
define render :: String -> String
  value -> "(" ++ value ++ ")"
""")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('(append "(" (append value ")"))', result.stdout)

    def test_agda_equation_concat_preserves_function_application_operands(self):
        built, ran = self.compile_and_run_source("""\
import Builtin.List
module Main
bootstrap-singleton : Int -> List Int
bootstrap-singleton x = x ∷ []
bootstrap-joined : List Int -> List Int
bootstrap-joined [] = []
bootstrap-joined (head ∷ tail) = bootstrap-singleton head ++ bootstrap-joined tail
show (bootstrap-joined (1 ∷ 2 ∷ []))
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "(1 2)")

    def test_result_match_preserves_wrapped_call_arguments(self):
        built, ran = self.compile_and_run_source("""\
module Main
data BootstrapPair = BootstrapPair Int Int
bootstrap-deliver : Int -> Int -> Int -> Int -> Int
bootstrap-deliver a b c d = a + b + c + d
bootstrap-wrapped : BootstrapPair -> Int
bootstrap-wrapped pair =
  pair
    | BootstrapPair left right =
        bootstrap-deliver (left + 1)
                          right 3 4
show (bootstrap-wrapped (BootstrapPair 10 20))
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "38")

    def test_let_in_nested_result_match_branch_is_preserved(self):
        built, ran = self.compile_and_run_source("""\
module Main
data BootstrapOutcome = BootstrapNo | BootstrapYes Int
data BootstrapTerm = BootstrapGlobal Int
bootstrap-same : Int -> BootstrapTerm -> BootstrapOutcome
bootstrap-same value _ = BootstrapYes value
bootstrap-nested : Int -> BootstrapOutcome -> Int
bootstrap-nested fallback input =
  input
    | BootstrapNo -> fallback
    | BootstrapYes value ->
        let generated = BootstrapGlobal value
        in bootstrap-same value generated
          | BootstrapNo -> fallback
          | BootstrapYes selected -> selected
show (bootstrap-nested 42 (BootstrapYes 23))
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "23")

    def test_result_match_keeps_grouped_signature_arguments(self):
        built, ran = self.compile_and_run_source("""\
module Main
data BootstrapOutcome = BootstrapNo | BootstrapYes Int
bootstrap-make : (n family : Int) -> Int -> BootstrapOutcome
bootstrap-make n family value = BootstrapYes (n + family + value)
bootstrap-use : Int
bootstrap-use =
  bootstrap-make 10 20 12
    | BootstrapNo -> 0
    | BootstrapYes result -> result
show bootstrap-use
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "42")

    def test_forwarding_alias_keeps_every_grouped_signature_argument(self):
        built, ran = self.compile_and_run_source("""\
module Main
bootstrap-sum : (left right : Int) -> Int
bootstrap-sum left right = left + right
bootstrap-forward : (left right : Int) -> Int
bootstrap-forward = bootstrap-sum
show (bootstrap-forward 20 22)
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "42")

    def test_infix_cons_after_a_projection_keeps_the_whole_call(self):
        built, ran = self.compile_and_run_source("""\
import Builtin.List
module Main
data BootstrapItem = BootstrapItem Int
bootstrap-project : BootstrapItem -> Int
bootstrap-project (BootstrapItem value) = value
bootstrap-values : List BootstrapItem -> List Int
bootstrap-values [] = []
bootstrap-values (item ∷ rest) = bootstrap-project item ∷ bootstrap-values rest
show (bootstrap-values (BootstrapItem 1 ∷ (BootstrapItem 2 ∷ [])))
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "(1 2)")

    def test_pattern_synonym_uppercase_identity_parameter_is_a_value(self):
        built, ran = self.compile_and_run_source("""\
module Main
pattern bootstrap-keep A = A
show (bootstrap-keep 42)
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "42")

    def test_agda_mixfix_signature_registers_wisp_binding(self):
        built, ran = self.compile_and_run_source("""\
module Main
_*_ : Int → Int → Int
left * right = left
show (1 * 2)
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "1")

    def test_nested_constructor_guard_patterns_compile_in_producer(self):
        with tempfile.TemporaryDirectory(prefix="monadc-wisp-producer-") as td:
            env = os.environ.copy()
            env["HOME"] = str(Path(td) / "home")
            env["MONAD_CORE"] = str(ROOT / "core")
            result = subprocess.run(
                [
                    str(MONAD),
                    "--trace=ast",
                    str(ROOT / "core/prelude/Data/Sequence/Producer.mon"),
                ],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                check=False,
            )
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_bootstrap_expression_evidence_multiline_result_match_parses(self):
        source = (
            ROOT
            / "core/Compiler/Bootstrap/CoreText/Word/Proof/Expression.mon"
        )
        with tempfile.TemporaryDirectory(prefix="monadc-wisp-bootstrap-proof-") as td:
            env = os.environ.copy()
            env["HOME"] = str(Path(td) / "home")
            env["MONAD_CORE"] = str(ROOT / "core")
            result = subprocess.run(
                [str(MONAD), "--emit-json", str(source)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                check=False,
            )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_postfix_increment_and_decrement_mutate_through_ord_methods(self):
        source = """\
module Main

i = 4
if True
  i++
if (i = 5) i++
i--
i--
show i
"""
        traced = self.compile_source(source)
        self.assertEqual(traced.returncode, 0, traced.stderr)
        self.assertIn("(set! i (inc i))", traced.stdout)
        self.assertIn("(set! i (dec i))", traced.stdout)

        built, ran = self.compile_and_run_source(source)
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "4")

    def test_double_ampersand_is_the_core_and_alias(self):
        source = """\
module Main

value = True && True
show value
show (and True True)
"""
        built, ran = self.compile_and_run_source(source)
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip().splitlines(), ["True", "True"])

    def test_indented_value_define_accepts_an_indexed_type_application(self):
        result = self.compile_source("""\
import Data.Vec

define xs :: Vec 3 Int
  1 . 2 . 3 . []
""")
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_separate_indexed_signature_attaches_to_assignment(self):
        result = self.compile_source("""\
import Data.Vec

xs :: Vec 3 Int
xs = 1 . 2 . 3 . []
""")
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_vec_head_unboxes_its_integer_element(self):
        built, ran = self.compile_and_run_source("""\
import Data.Vec

define xs :: Vec 3 Int
  1 . 2 . 3 . []

show xs.head
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "1")

    def test_missing_vec_import_suggests_the_provider_module(self):
        result = self.compile_source("""\
define xs :: Vec 3 Int
  1 . 2 . 3 . []

show xs.head
""")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("import Data.Vec", result.stderr)

    def test_space_string_pattern_body_stays_a_string_literal(self):
        result = self.compile_source('''\
module Main
define cell-char :: Int -> String
  0 -> " "
  _ -> "#"

show (cell-char 0) ++ (cell-char 1)
''')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('(if (= __p_0 0) " " "#")', result.stdout)
        self.assertNotIn('(" ")', result.stdout)

    def test_unicode_fraction_bar_in_a_string_remains_literal(self):
        built, ran = self.compile_and_run_source("""\
module Main
define unicode-inference-bar :: String
  "─"
show unicode-inference-bar
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "─")

    def test_subject_only_guarded_method_keeps_its_parameters(self):
        result = self.compile_source("""\
module Main
method choose :: Int -> Int -> Int -> Int
  start step end
    | step > 0 -> start
    | step < 0 -> end
  start _ _ -> 0
""")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("(define Main.choose", result.stdout)

    def test_method_clause_allows_a_nested_type_ascription(self):
        built, ran = self.compile_and_run_source("""\
module Main
method typed-value :: Int -> Int
  value -> (value :: Int)
show (typed-value 42)
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "42")

    def test_lambda_parameter_shadows_a_global_function_during_wisp_expansion(self):
        built, ran = self.compile_and_run_source("""\
module Main
define state :: Int -> Int
  value -> value

define sum-tuple-state :: (Int, Int) -> Int
  pair ->
    def (result, _) ((index state ->
      def (sum, power) state
      (sum, power)) 0 pair)
    result
show (sum-tuple-state (10, 20))
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "10")

    def test_subject_only_guarded_class_default_builds_one_method_body(self):
        result = self.compile_source("""\
module Main
class Choose a where
  choose :: a -> a -> a
  choose left right
    | left > right -> left
    | otherwise -> right

instance Choose Int
""")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("(class Choose a where", result.stdout)

    def test_pipe_comments_with_arrows_inside_class_are_ignored(self):
        built, ran = self.compile_and_run_source("""\
module Main
class Commented a where
  echo :: a -> a
  | higher-kinded: arr :: Type -> Type -> Type
  | this arrow is documentation: a -> b
  | plain class documentation without a colon
  echo value -> value

instance Commented Int
show (echo 42)
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "42")

    def test_indented_pipe_comment_inside_function_body_is_ignored(self):
        built, ran = self.compile_and_run_source("""\
module Main
define identity :: Int -> Int
  | local documentation without a colon
  value -> value
show (identity 42)
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "42")

    def test_function_parameter_arrow_is_not_an_inline_clause(self):
        built, ran = self.compile_and_run_source("""\
module Main

define apply-step :: Int -> Bool -> (Int -> Int) -> Int
  count flag step -> step count

define increment :: Int -> Int
  value -> value + 1

show (apply-step 41 True increment)
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "42")

    def test_pipe_match_groups_a_function_application_subject(self):
        built, ran = self.compile_and_run_source("""\
module Main
define increment :: Int -> Int
  value -> value + 1

define match-result :: Int -> Int
  value ->
    increment value
      | 42 -> 100
      | result -> result

show (match-result 41)
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "100")

    def test_clause_body_expands_word_boolean_infix(self):
        built, ran = self.compile_and_run_source("""\
module Main
define positive? :: Int -> Bool
  value -> value > 0
define outside? :: Bool -> Bool
  True -> (positive? 0) or (positive? 1)
  False -> False
show (outside? True)
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "True")

    def test_trailing_infix_operator_continues_on_the_next_line(self):
        built, ran = self.compile_and_run_source("""\
module Main
define ordered? :: Int -> Int -> Bool
  0 _ -> False
  left right ->
    left < right and
    right < 4
show (ordered? 3 2)
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "False")

    def test_unicode_not_equal_is_a_wisp_infix_operator(self):
        built, ran = self.compile_and_run_source("""\
module Main
show (3 ≠ 4)
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "True")

    def test_infix_after_a_saturated_function_call_keeps_the_whole_call(self):
        built, ran = self.compile_and_run_source("""\
module Main
define total :: Int -> Int -> Int -> Int
  left middle right -> left + middle + right
define differs? :: Int -> Bool
  value -> total value 0 1 ≠ 2
show (differs? 1)
show (total 1 0 1 ≠ 2)
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip().splitlines(), ["False", "False"])

    def test_nested_case_arrows_are_not_parsed_as_lambda_parameters(self):
        built, ran = self.compile_and_run_source("""\
module Main
define is-one? :: Int -> Bool
  value ->
    case value of
      0 -> False
      other ->
        def previous (other - 1)
        case previous of
          0 -> True
          _ -> False
show (is-one? 1)
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "True")

    def test_if_expands_when_a_branch_condition_contains_a_type_ascription(self):
        built, ran = self.compile_and_run_source("""\
module Main
define unchanged? :: Int -> Bool
  value -> if value = (value :: Int) then True else False
show (unchanged? 7)
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "True")

    def test_nested_tuple_patterns_bind_all_constructor_fields(self):
        built, ran = self.compile_and_run_source("""\
module Main
import Data.Vec
define pairwise-increasing? :: Vec r (Int, Int) -> Bool
  [(left, _) . [(right, next) . rest]] ->
    (and (< left right) (< right next)
      (pairwise-increasing? ((right, next) . rest)))
  _ -> False
show (pairwise-increasing? ((3, 2) . ((2, 4) . [])))
""")
        self.assertEqual(built.returncode, 0, built.stderr)
        self.assertIsNotNone(ran)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertEqual(ran.stdout.strip(), "False")


if __name__ == "__main__":
    unittest.main()
