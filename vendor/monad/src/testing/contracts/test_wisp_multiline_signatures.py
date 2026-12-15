#!/usr/bin/env python3
"""Regression coverage for layout-continuation lines in Wisp signatures."""

import os
import subprocess
import tempfile
import textwrap
import unittest
from pathlib import Path


from src.testing.monad_binary import resolve_monad_binary
ROOT = Path(__file__).resolve().parents[3]
MONAD = resolve_monad_binary()


class WispMultilineSignatureTests(unittest.TestCase):
    def test_lowercase_pattern_alias_preserves_nested_arrow_guards(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.Nat
            import Builtin.Bool
            import Data.Nat
            data OptionalNat = EmptyNat | SomeNat Nat
            pattern nothing = EmptyNat
            pattern just x = SomeNat x
            accepted? : OptionalNat -> Bool
            accepted? result =
              result
                | nothing = False
                | just value
                  | value != 0 -> True
                  | otherwise -> False
            show (accepted? (just 2))
            show (accepted? (just 0))
            show (accepted? nothing)
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "True\nFalse\nFalse\n")

    def test_arrow_guard_preserves_not_equal_operator(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.Nat
            import Builtin.Bool
            import Data.Nat
            nonzero? : Nat -> Bool
            nonzero? count
              | count /= 0 -> True
              | otherwise -> False
            show (nonzero? 2)
            show (nonzero? 0)
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "True\nFalse\n")

    def test_wrapped_constructor_equation_preserves_nat_equality(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.Nat
            import Builtin.Int
            import Builtin.List
            import Builtin.Bool
            type SlotId = Nat
            data Home = LocalWord Nat
            data Register = RAX | RCX
            data Instruction = MoveTo Home Register
            data Atom = Existing Instruction
            captures? : SlotId -> List Atom -> Bool
            captures? target
              (Existing (MoveTo (LocalWord slot) RAX) ∷ _) =
                _≡ᵇ_ target slot
            captures? _ _ = False
            show (captures? 2 (Existing (MoveTo (LocalWord 2) RAX) ∷ []))
            show (captures? 2 (Existing (MoveTo (LocalWord 3) RAX) ∷ []))
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "True\nFalse\n")

    def compile_and_run(self, source: str, use_project_core: bool = False):
        with tempfile.TemporaryDirectory(prefix="monad-wisp-signature-") as tmp:
            work = Path(tmp)
            program = work / "Main.mon"
            output = work / "Main"
            core = work / "core"
            core.mkdir()
            program.write_text(textwrap.dedent(source).lstrip(), encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(work / "home")
            env["MONAD_CORE"] = str(ROOT / "core" if use_project_core else core)
            result = subprocess.run(
                [str(MONAD), str(program), "-o", str(output)],
                cwd=work,
                env=env,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
            )
            runtime = None
            if result.returncode == 0:
                runtime = subprocess.run(
                    [str(output)], cwd=work, stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT, text=True,
                )
            return result, runtime

    def test_record_uppercase_field_is_an_associated_type(self):
        result, runtime = self.compile_and_run("""
            module Main
            record HasElement (A : Set) where
              field
                Element : Set
            instance hasElementInt : HasElement Int where
              type Element = Int
            show 42
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n")

    def test_agda_boolean_constructor_names(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.Bool
            show true
            show false
            show (not true)
            show (not false)
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "True\nFalse\nFalse\nTrue\n")

    def test_agda_string_list_arrows_keep_the_collection_domain(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.String
            show (fromList [])
            show (fromList [(Char 65), (Char 66)])
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "\nAB\n")

    def test_typed_empty_collection_binding_executes(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.Nat
            import Builtin.List
            import Data.Nat
            empty-list : List Nat
            empty-list = []
            show (nat-to-int (length empty-list))
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "0\n")

    def test_applied_type_annotation_keeps_all_type_arguments(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.Nat
            import Builtin.List
            numbers : List Int
            numbers = [40, 2]
            first-number : List Int -> Int
            first-number [first|_] = first
            show (first-number numbers)
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "40\n")

    def test_typed_binding_accepts_rhs_on_indented_next_line(self):
        result, runtime = self.compile_and_run("""
            module Main
            answer : Int
            answer =
              40 + 2
            show answer
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n")

    def test_primitive_in_module_is_codegen_visible(self):
        result, runtime = self.compile_and_run("""
            module PrimitiveCodegenContract []
            primitive primFloatPlus : Float -> Float -> Float
            sum-floats : Float -> Float -> Float
            sum-floats left right = primFloatPlus left right
            show (sum-floats 20.0 22.0)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n")

    def test_signature_may_start_on_indented_next_line(self):
        result, runtime = self.compile_and_run("""
            module Main
            define identity ::
              Int -> Int
              value -> value
            show (identity 42)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n")

    def test_signature_may_continue_after_unicode_arrow_into_applied_type(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Data.Either
            wrap : Int →
                   Either Int Int
            wrap value = Right value
            unwrap : Either Int Int -> Int
            unwrap (Left _) = 0
            unwrap (Right value) = value
            show (unwrap (wrap 42))
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n")

    def test_multiline_signature_arity_preserves_all_call_arguments(self):
        result, runtime = self.compile_and_run("""
            module Main
            pack : Int -> Int -> Int ->
                   Int -> Int
            pack a b c d = a + b + c + d
            show (pack 1 2 3 4)
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "10\n")

    def test_result_pattern_branch_accepts_nested_guard_clauses(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.Bool
            import Data.Either
            choose : Either Int Bool -> Int
            choose result =
              result
                | Left value = value
                | Right accepted
                    | accepted -> 42
                    | otherwise -> 0
            show (choose (Right true))
            show (choose (Right false))
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n0\n")

    def test_result_pattern_preserves_a_wrapped_nested_guard(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.Bool
            import Data.Either
            bootstrap-both : Bool -> Bool -> Bool
            bootstrap-both left right = (if left right False)
            bootstrap-choose : Either Int Bool -> Int
            bootstrap-choose result =
              result
                | Left value = value
                | Right accepted
                    | not (bootstrap-both accepted
                        True) ->
                        42
                    | otherwise -> 0
            show (bootstrap-choose (Right False))
            show (bootstrap-choose (Right True))
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n0\n")

    def test_result_binder_preserves_nested_guard_clauses(self):
        result, runtime = self.compile_and_run("""
            module Main
            bootstrap-choose : Int -> Int
            bootstrap-choose input =
              input
                | accepted
                    | accepted < 1 -> 42
                    | otherwise -> 0
            show (bootstrap-choose 0)
            show (bootstrap-choose 1)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n0\n")

    def test_result_list_pattern_preserves_nested_guard_clauses(self):
        result, runtime = self.compile_and_run("""
            module Main
            bootstrap-pick : [Int] -> Int
            bootstrap-pick values =
              values
                | [first, second]
                    | first < second -> first
                    | otherwise -> second
                | _ = 0
            show (bootstrap-pick [2, 3])
            show (bootstrap-pick [5, 4])
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "2\n4\n")

    def test_multiargument_signature_may_break_after_final_arrow(self):
        result, runtime = self.compile_and_run("""
            module Main
            sum-four : Int → Int → Int → Int →
                       Int
            sum-four a b c d = a + b + c + d
            show (sum-four 10 11 9 12)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n")

    def test_signature_with_collection_argument_and_applied_result(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.List
            import Data.Either
            wrap : Int → List Int → Int →
                   Either Int Int
            wrap _ _ value = Right value
            unwrap : Either Int Int -> Int
            unwrap (Left _) = 0
            unwrap (Right value) = value
            show (unwrap (wrap 1 [] 42))
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n")

    def test_typed_array_value_keeps_multiline_literal_elements(self):
        result, runtime = self.compile_and_run("""
            module Main
            values : [Int]
            values = [1 ,
                      2 ,
                      3]
            show (values 0)
            show (values 1)
            show (values 2)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "1\n2\n3\n")

    def test_legacy_equation_groups_multiline_let_and_conditional_body(self):
        result, runtime = self.compile_and_run("""
            module Main
            shifted : Int -> Int
            shifted value =
              let next = value + 1 in
              if next == 42
              then next
              else 0
            show (shifted 41)
            show (shifted 0)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n0\n")

    def test_multiline_let_accepts_unicode_binding_and_next_line_in(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.Bool
            classify : Bool -> Int
            classify True = 0
            classify False =
              let σ = 40
              in σ + 2
            show (classify false)
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n")

    def test_legacy_signature_may_span_indented_unicode_arrow_lines(self):
        result, runtime = self.compile_and_run("""
            module Main
            add-two : Int →
                      Int →
                      Int
            add-two left right = left + right
            show (add-two 20 22)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n")

    def test_legacy_function_signature_can_alias_a_function_value(self):
        result, runtime = self.compile_and_run("""
            module Main
            define increment :: Int -> Int
              value -> value + 1
            increment-again : Int → Int
            increment-again = increment
            show (increment-again 41)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n")

    def test_agda_style_signature_lowers_guarded_equations(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.Bool
            classify : Bool → Int
            classify value
              | value = 10
              _ = 20
            show (classify True)
            show (classify False)
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "10\n20\n")

    def test_multiline_signature_precedes_guarded_equations(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.Bool
            classify : Bool →
                       Int
            classify value
              | value = 10
              _ = 20
            show (classify True)
            show (classify False)
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "10\n20\n")

    def test_equality_suffix_function_name_survives_boolean_parsing(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.Bool
            import Data.Bool
            choose=? : Bool → Bool → Bool
            choose=? left right = left
            accepts? : Bool → Bool
            accepts? value = choose=? value False or False
            show (accepts? True)
            show (accepts? False)
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "True\nFalse\n")

    def test_agda_guarded_equation_accepts_equality_in_guard(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.Bool
            classify : Int → Int
            classify value
              | value = 0 = 1
              _ = 2
            show (classify 0)
            show (classify 3)
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "1\n2\n")

    def test_constrained_signature_may_span_multiple_continuation_lines(self):
        result, runtime = self.compile_and_run("""
            module Main
            class Marker a where
              mark :: a -> a
            instance Marker Int
              mark value -> value
            define select :: Marker a =>
              (a -> a) -> a
              -> a
              function value -> function value
            show (select (lambda (value) value) 42)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n")

    def test_multiline_lambda_remains_one_call_argument(self):
        result, runtime = self.compile_and_run("""
            module Main
            define apply-one :: (Int -> Int) -> Int -> Int
              function value -> function value
            define increment-through :: Int -> Int
              value -> apply-one
                (lambda (item)
                  item + 1)
                value
            show (increment-through 41)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n")

    def test_indented_parenthesized_argument_continues_call(self):
        result, runtime = self.compile_and_run("""
            module Main
            encode : Int -> Int -> Int
            encode left right = left * 10 + right
            increment : Int -> Int
            increment value = value + 1
            apply-continuation : Int -> Int -> Int
            apply-continuation left right = encode left
                (increment right)
            show (apply-continuation 4 1)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n", result.stdout)

    def test_multiline_define_accepts_doc_metadata_before_clause(self):
        result, runtime = self.compile_and_run("""
            module Main
            define cell-at :: [Int] -> Int -> Int
              cells index -> cells index
            define rule-101 :: Int -> Int -> Int -> Int
              left center right -> left + center + right
            define next-cell :: [Int] -> Int -> Int
              :doc "Return the Rule 101 value for the cell at INDEX in the next generation."
              cells index ->
                rule-101 (cell-at cells (index - 1)) (cell-at cells index) (cell-at cells (index + 1))
            show (next-cell [10 20 12] 1)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "3\n")

    def test_parenthesized_multiline_match_is_not_wrapped_twice(self):
        result, runtime = self.compile_and_run("""
            module Main
            define choice-value :: Int -> Int
              value -> (match value with
                | 42 -> value
                | _ -> 0)
            show (choice-value 42)
            show (choice-value 7)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n0\n")

    def test_multiline_match_argument_is_not_reparsed_as_outer_match(self):
        result, runtime = self.compile_and_run("""
            module Main
            identity : Int → Int
            identity value = value
            choice-value : Int → Int
            choice-value value = identity (match value with
              | 42 → value
              | _ → 0)
            show (choice-value 42)
            show (choice-value 7)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n0\n")

    def test_layout_keyword_can_be_a_wisp_value_binder(self):
        result, runtime = self.compile_and_run("""
            module Main
            layout-value : Int → Int
            layout-value layout = (+ layout 1)
            show (layout-value 41)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n")

    def test_optional_match_variable_binds_present_value_and_propagates_nil(self):
        result, runtime = self.compile_and_run("""
            module Main
            increment-maybe : Int? -> Int?
            increment-maybe value = (match value with
              | result -> (+ result 1))
            show (increment-maybe 41)
            show (increment-maybe nil)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\nnil\n")

    def test_optional_match_nil_branch_unwraps_the_fallback_binder(self):
        result, runtime = self.compile_and_run("""
            module Main
            increment-or-zero : Int? -> Int
            increment-or-zero value = (match value with
              | nil -> 0
              | present -> (+ present 1))
            show (increment-or-zero 41)
            show (increment-or-zero nil)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n0\n")

    def test_optional_match_call_result_unwraps_the_fallback_binder(self):
        result, runtime = self.compile_and_run("""
            module Main
            optional-identity : Int? -> Int?
            optional-identity value = value
            increment-or-zero : Int? -> Int
            increment-or-zero value = (match (optional-identity value) with
              | nil -> 0
              | present -> (+ present 1))
            show (increment-or-zero 41)
            show (increment-or-zero nil)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n0\n")

    def test_nominal_optional_match_unwraps_payload_type(self):
        result, runtime = self.compile_and_run("""
            module Main
            data Ty :: Set
              TInt : Ty
            consume-type : Ty -> Int
            consume-type _ = 1
            lookup-type : Int -> Ty?
            lookup-type _ = TInt
            has-int : Int -> Int
            has-int key = (match (lookup-type key) with
              | nil -> 0
              | found -> consume-type found)
            show (has-int 0)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "1\n")

    def test_legacy_equation_keeps_multiline_match_body_open(self):
        result, runtime = self.compile_and_run("""
            module Main
            choice-value : Int → Int
            choice-value value = (match value with
              42 -> value
              _ -> 0)
            show (choice-value 42)
            show (choice-value 7)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n0\n")

    def test_multiline_match_does_not_consume_sibling_equations(self):
        result, runtime = self.compile_and_run("""
            module Main
            data Input :: Type
              Empty : Input
              Lookup : Int -> Input
              Done : Input
            data Outcome :: Type
              Present : Int -> Outcome
              Absent : Outcome
            lookup-result : Int -> Outcome
            lookup-result value = Present value
            classify : Input -> Int
            classify Empty = 0
            classify (Lookup value) =
              lookup-result value
                | Present result = result
                | Absent = 1
            classify Done = 2
            show (classify Empty)
            show (classify (Lookup 42))
            show (classify Done)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "0\n42\n2\n")

    def test_nested_layout_matches_are_lowered_recursively(self):
        result, runtime = self.compile_and_run("""
            module Main
            define nested :: Int -> Int -> Int
              left right -> match left with
                0 -> match right with
                  0 -> 10
                  _ -> 20
                _ -> 30
            show (nested 0 0)
            show (nested 0 1)
            show (nested 1 0)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "10\n20\n30\n")

    def test_nested_implicit_pattern_matches_are_lowered_recursively(self):
        result, runtime = self.compile_and_run("""
            module Main
            import Builtin.Bool
            define nested :: Bool -> Bool -> Int
              left right ->
                left
                  | True ->
                      right
                        | True -> 10
                        | False -> 20
                  | False -> 30
            show (nested True True)
            show (nested True False)
            show (nested False True)
        """, use_project_core=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "10\n20\n30\n")

    def test_indented_result_pattern_match_binds_constructor_fields(self):
        result, runtime = self.compile_and_run("""
            module Main
            data Result :: Type
              Empty : Result
              Value : Int -> Result
            define result-value :: Result -> Int
              result -> result
                | Value value →
                    def incremented (value + 1)
                    incremented
                | Empty → 0
            show (result-value (Value 41))
            show (result-value Empty)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n0\n")

    def test_nested_result_matches_keep_their_scrutinees(self):
        result, runtime = self.compile_and_run("""
            module Main
            data SchemaFamily :: Type
              SchemaClosed : SchemaFamily
              BindContext : SchemaFamily -> SchemaFamily
              BindType : SchemaFamily -> SchemaFamily
            data Instantiation :: Type
              SupplyContext : SchemaFamily -> Instantiation
              Unused : Instantiation
            define evaluate-schema :: Instantiation -> Int
              instantiation -> instantiation
                | SupplyContext family →
                    family
                      | BindContext _ → 1
                      | BindType _ → 2
                      | SchemaClosed → 0
                | Unused → 9
            show (evaluate-schema (SupplyContext (BindContext SchemaClosed)))
            show (evaluate-schema (SupplyContext (BindType SchemaClosed)))
            show (evaluate-schema (SupplyContext SchemaClosed))
            show (evaluate-schema Unused)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "1\n2\n0\n9\n")

    def test_nested_result_pattern_matches_accept_equals_clauses(self):
        result, runtime = self.compile_and_run("""
            module Main
            data Result :: Type
              Empty : Result
              Value : Int -> Result
            classify : Result -> Int
            classify result =
              result
                | Value value = value
                | Empty = 0
            show (classify (Value 42))
            show (classify Empty)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n0\n")

    def test_result_pattern_binder_named_error_is_not_error_sugar(self):
        result, runtime = self.compile_and_run("""
            module Main
            data Outcome :: Type
              Failed : Int -> Outcome
              Passed : Outcome
            define result-code :: Outcome -> Int
              outcome -> outcome
                | Failed error → error
                | Passed → 0
            show (result-code (Failed 7))
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "7\n")

    def test_nested_unicode_result_matches_keep_every_clause(self):
        result, runtime = self.compile_and_run("""
            module Main
            data Outcome :: Type
              Failed : Int -> Outcome
              Succeeded : Int -> Outcome
            preserve-outcome : Outcome → Outcome
            preserve-outcome outcome =
              outcome
                | Failed error → Failed error
                | Succeeded value → Succeeded value
            result-code : Outcome → Int
            result-code outcome =
              outcome
                | Failed error → error
                | Succeeded value →
                    preserve-outcome (Succeeded value)
                      | Failed nested-error → nested-error
                      | Succeeded _ → 1
            show (result-code (Failed 42))
            show (result-code (Succeeded 7))
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "42\n1\n")

    def test_parenthesized_optional_return_is_not_an_extra_parameter(self):
        result, runtime = self.compile_and_run("""
            module Main
            define maybe-pair :: Int -> (Int, Int)?
              _ -> nil
            show (maybe-pair 42)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIsNotNone(runtime)
        self.assertEqual(runtime.returncode, 0, runtime.stdout)
        self.assertEqual(runtime.stdout, "nil\n")


if __name__ == "__main__":
    unittest.main()
