"""Phase-1 contracts for associated type-class strategy resolution."""
import unittest

from src.testing.contracts import test_typeclass_superclasses as superclass_tests


class AssociatedStrategyTests(unittest.TestCase):
    run_monad = superclass_tests.TypeclassSuperclassTests.run_monad

    def test_associated_superclass_uses_strategy_not_state(self):
        for owner in ("Cursor", "Sequence", "BinaryTree", "Producer"):
            with self.subTest(owner=owner):
                result, output = self.run_monad(f"""
                (module Main)
                (class Evaluation e where)
                (instance Evaluation Bool where)
                (class Evaluation (Strategy s) => {owner} s where
                  type Strategy s
                  (observe) :: s -> s)
                (instance {owner} Int where
                  type Strategy Int = Bool
                  (observe x) => x)
                (show (observe 42))
                """)
                self.assertEqual(result.returncode, 0, result.stdout)
                self.assertEqual(output, "42\n")

    def test_wisp_associated_strategy_and_element_specialize(self):
        result, output = self.run_monad("""
        module Main
        class Evaluation e where
        instance Evaluation Float
        class Evaluation (Strategy s) => Cursor s where
          type Element s
          type Strategy s
          observe :: s -> Element s
        instance Cursor Int
          type Element Int = Int
          type Strategy Int = Float
          observe x -> x
        show (observe 42)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42\n")

    def test_strategy_superclass_reduces_chained_associated_equations(self):
        result, output = self.run_monad("""
        (module Main)
        (class Evaluation e where)
        (instance Evaluation Float where)
        (class Evaluation (Strategy s) => Cursor s where
          type Intermediate s
          type Strategy s)
        (instance Cursor Int where
          type Intermediate Int = Float
          type Strategy Int = (Intermediate s))
        (show 42)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42\n")

    def test_multiple_superclasses_reduce_independently(self):
        result, output = self.run_monad("""
        (module Main)
        (class Evaluation e where)
        (class Tagged s where)
        (instance Evaluation Float where)
        (instance Tagged Int where)
        (class (Tagged s, Evaluation (Strategy s)) => Cursor s where
          type Strategy s)
        (instance Cursor Int where type Strategy Int = Float)
        (show 42)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42\n")

    def test_unowned_associated_superclass_is_rejected(self):
        result, _ = self.run_monad("""
        (module Main)
        (class Evaluation e where)
        (class Evaluation (Foreign s) => Cursor s where type Strategy s)
        """)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("Foreign s", result.stdout)
        self.assertIn("owned associated type", result.stdout)

    def test_missing_strategy_instance_names_associated_owner(self):
        result, _ = self.run_monad("""
        (module Main)
        (class Evaluation e where)
        (instance Evaluation Int where)
        (class Evaluation (Strategy s) => Cursor s where type Strategy s)
        (instance Cursor Int where type Strategy Int = Bool)
        """)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("Evaluation Bool", result.stdout)
        self.assertIn("Strategy", result.stdout)
        self.assertIn("Cursor Int", result.stdout)

    def test_missing_associated_equation_is_rejected(self):
        result, _ = self.run_monad("""
        (module Main)
        (class Evaluation e where)
        (instance Evaluation Int where)
        (class Evaluation (Strategy s) => Cursor s where type Strategy s)
        (instance Cursor Int where)
        """)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("Strategy", result.stdout)
        self.assertIn("Cursor Int", result.stdout)

    def test_compound_instance_equations(self):
        for head in ("[Int]", "[a]", "(Box Int)", "(Box [Int])", "(Machine e a)"):
            with self.subTest(head=head):
                result, output = self.run_monad(f"""
                (module Main)
                (class Evaluation e where)
                (instance Evaluation Float where)
                (class Evaluation (Strategy s) => Cursor s where
                  type Strategy s)
                (instance Cursor {head} where type Strategy {head} = Float)
                (show 42)
                """)
                self.assertEqual(result.returncode, 0, result.stdout)
                self.assertEqual(output, "42\n")

    def test_compound_strategy_equation_value(self):
        result, output = self.run_monad("""
        (module Main)
        (class Evaluation e where)
        (instance Evaluation (Box Float) where)
        (class Evaluation (Strategy s) => Cursor s where type Strategy s)
        (instance Cursor Int where type Strategy Int = (Box Float))
        (show 42)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42\n")

    def test_equation_head_must_match_instance(self):
        result, _ = self.run_monad("""
        (module Main)
        (class Cursor s where type Element s)
        (instance Cursor Int where type Element Float = Int)
        """)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("associated type 'Element'", result.stdout)
        self.assertIn("instance head 'Int'", result.stdout)

    def test_equation_requires_equals(self):
        result, _ = self.run_monad("""
        (module Main)
        (class Cursor s where type Element s)
        (instance Cursor Int where type Element Int Float)
        """)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("associated type 'Element'", result.stdout)
        self.assertIn("Expected '='", result.stdout)

    def test_compound_element_method_specializes(self):
        result, output = self.run_monad("""
        module Main
        class Cursor s where
          type Element s
          observe :: s -> Element s
        instance Cursor Int
          type Element Int = (Int, Int)
          observe x -> (x, x)
        show (observe 21)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "(21 21)\n")

    def test_wisp_compound_equation_and_omitted_owner(self):
        result, output = self.run_monad("""
        module Main
        class Evaluation e where
        instance Evaluation (Box Float)
        class Evaluation (Strategy s) => Cursor s where
          type Strategy s
        instance Cursor [Int]
          type Strategy = (Box Float)
        show 42
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42\n")

    def test_equations_are_owned_and_unique(self):
        for equations, expected in (
            ("type Foreign Int = Float", "unknown associated type 'Foreign'"),
            ("type Element Int = Int type Element Int = Float",
             "duplicate associated type 'Element'"),
        ):
            with self.subTest(equations=equations):
                result, _ = self.run_monad(f"""
                (module Main)
                (class Cursor s where type Element s)
                (instance Cursor Int where {equations})
                """)
                self.assertNotEqual(result.returncode, 0, result.stdout)
                self.assertIn(expected, result.stdout)
                self.assertIn("Cursor Int", result.stdout)

    def test_overlapping_associated_names_reduce_structurally(self):
        result, output = self.run_monad("""
        module Main
        class Cursor s where
          type Element s
          type TailElement s
          tail :: s -> TailElement s
        instance Cursor Int
          type Element Int = Int
          type TailElement Int = Float
          tail x -> 42.5
        show (tail 1)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42.5\n")

    def test_associated_reduction_does_not_rewrite_nominal_substrings(self):
        result, output = self.run_monad("""
        module Main
        data Elemental = Elemental Int
        class Cursor s where
          type Element s
          keep :: s -> Elemental
        instance Cursor Int
          type Element Int = Float
          keep x -> Elemental 42
        show 42
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42\n")

    def test_chained_associated_reduction_is_equation_order_independent(self):
        result, output = self.run_monad("""
        module Main
        class Cursor s where
          type First s
          type Second s
          observe :: s -> First s
        instance Cursor Int
          type Second Int = Float
          type First Int = (Second s)
          observe x -> 42.5
        show (observe 1)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42.5\n")

    def test_concrete_nullary_call_uses_associated_result(self):
        result, output = self.run_monad("""
        module Main
        class Cell s where
          type Value s
          value :: Value s
        instance Cell Int
          type Value Int = Float
          value -> 42.5
        show (value)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42.5\n")

    def test_concrete_nullary_call_checks_associated_result_in_hm(self):
        result, _ = self.run_monad("""
        module Main
        class Cell s where
          type Value s
          value :: Value s
        instance Cell Int
          type Value Int = Float
          value -> 42.5
        define expect-string :: String -> String
          x -> x
        define bad :: Int -> String
          _ -> expect-string (value)
        show (bad 0)
        """)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("actual type 'float'", result.stdout.lower())

    def test_concrete_argument_selects_associated_method_type_per_instance(self):
        result, output = self.run_monad("""
        module Main
        class Cell s where
          type Value s
          value :: s -> Value s
        instance Cell Int
          type Value Int = Float
          value x -> 42.5
        instance Cell Float
          type Value Float = String
          value x -> "ready"
        define get-float :: Int -> Float
          _ -> value 1
        define get-string :: Float -> String
          _ -> value 1.5
        show (get-float 0)
        show (get-string 0.0)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42.5\nready\n")


    def test_constrained_generic_method_call_specializes_at_call_site(self):
        result, output = self.run_monad("""
        module Main
        class Convert a where
          convert :: a -> a
        instance Convert Int
          convert x -> x + 1
        define twice :: Convert a => a -> a
          x -> convert (convert x)
        show (twice 40)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42\n")

    def test_associated_method_result_reduces_after_generic_instantiation(self):
        result, output = self.run_monad("""
        module Main
        class Cell s where
          type Value s
          value :: s -> Value s
        instance Cell Int
          type Value Int = Float
          value _ -> 42.5
        instance Cell Float
          type Value Float = String
          value _ -> "ready"
        define get :: Cell a => a -> Value a
          x -> value x
        show (get 1)
        show (get 1.5)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42.5\nready\n")

    def test_imported_generic_associated_result_specializes_per_instance(self):
        result, output = superclass_tests.TypeclassSuperclassTests.run_monad_modules(
            self,
            {"Lib.mon": """
                module Lib [Cell get]
                class Cell s where
                  type Value s
                  value :: s -> Value s
                define get :: Cell a => a -> Value a
                  x -> value x
            """},
            """
                module Main
                import Lib
                instance Cell Int
                  type Value Int = Float
                  value _ -> 42.5
                instance Cell Float
                  type Value Float = String
                  value _ -> "ready"
                show (get 1)
                show (get 1.5)
            """,
        )
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42.5\nready\n")

    def test_non_associated_polymorphic_returns_keep_their_existing_abis(self):
        result, output = self.run_monad("""
        module Main
        define const (lambda (x y) x)
        show (const 7 "ignored")
        show (const "left" 99)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "7\nleft\n")

    def test_constrained_module_compiles_before_instances_exist(self):
        result, output = superclass_tests.TypeclassSuperclassTests.run_monad_modules(
            self,
            {"Lib.mon": """
                module Lib [Convert convert twice]
                class Convert a where
                  convert :: a -> a
                define twice :: Convert a => a -> a
                  x -> convert (convert x)
            """},
            """
                module Main
                import Lib
                instance Convert Int
                  convert x -> x + 1
                show (twice 40)
            """,
        )
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42\n")

    def test_multiline_constrained_signature_is_one_define(self):
        result, output = self.run_monad("""
        module Main
        class Marker a where
          mark :: a -> a
        instance Marker Int
          mark x -> x
        define choose :: Marker a =>
          a -> a
          x -> x
        show (choose 42)
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42\n")

    def test_recursive_two_parameter_adt_preserves_constructor_arguments(self):
        result, output = self.run_monad("""
        module Main
        data Binary e a
          = Empty
          | Node a (e (Binary e a)) (e (Binary e a))
        class Eval e where
          defer :: (() -> a) -> e a
        define branch :: Eval e =>
          a -> (() -> Binary e a) -> (() -> Binary e a) -> Binary e a
          value left right -> Node value (defer left) (defer right)
        define repeat-binary :: Eval e => a -> Binary e a
          value ->
            branch value
              (lambda (_) (repeat-binary value))
              (lambda (_) (repeat-binary value))
        show 42
        """)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(output, "42\n")


if __name__ == "__main__":
    unittest.main()
