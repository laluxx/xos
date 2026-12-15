import os
import subprocess
import tempfile
import textwrap
import unittest
from pathlib import Path


from src.testing.monad_binary import resolve_monad_binary
ROOT = Path(__file__).resolve().parents[3]
MONAD = resolve_monad_binary()


class TypeclassSuperclassTests(unittest.TestCase):
    def run_monad(
        self,
        source: str,
        output_name: str = "out",
        use_project_core: bool = False,
    ):
        with tempfile.TemporaryDirectory(prefix="monadc-superclass-") as td:
            root = Path(td)
            core = root / "core"
            home = root / "home"
            core.mkdir()
            home.mkdir()
            fixture = root / "case.mon"
            output = root / output_name
            fixture.write_text(textwrap.dedent(source).strip() + "\n", encoding="utf-8")
            env = os.environ.copy()
            env["MONAD_CORE"] = str(ROOT / "core" if use_project_core else core)
            env["HOME"] = str(home)
            result = subprocess.run(
                [str(MONAD), str(fixture), "-o", str(output)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            run_output = ""
            if result.returncode == 0 and output.exists():
                run = subprocess.run(
                    [str(output)],
                    cwd=ROOT,
                    text=True,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT,
                    check=False,
                )
                run_output = run.stdout
                if run.returncode != 0:
                    self.fail(f"compiled program failed with {run.returncode}:\n{run.stdout}")
            elif result.returncode == 0:
                run_output = "<compiler returned success without creating output>\n" + result.stdout
            return result, run_output

    def run_monad_modules(self, modules: dict[str, str], main_source: str):
        with tempfile.TemporaryDirectory(prefix="monadc-typeclass-modules-") as td:
            root = Path(td)
            core = root / "core"
            home = root / "home"
            core.mkdir()
            home.mkdir()
            for module_path, source in modules.items():
                fixture = core / module_path
                fixture.parent.mkdir(parents=True, exist_ok=True)
                fixture.write_text(textwrap.dedent(source).strip() + "\n", encoding="utf-8")
            main = root / "Main.mon"
            output = root / "out"
            main.write_text(textwrap.dedent(main_source).strip() + "\n", encoding="utf-8")
            env = os.environ.copy()
            env["MONAD_CORE"] = str(core)
            env["HOME"] = str(home)
            result = subprocess.run(
                [str(MONAD), str(main), "-o", str(output)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            run_output = ""
            if result.returncode == 0 and output.exists():
                run = subprocess.run(
                    [str(output)], cwd=ROOT, text=True,
                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False,
                )
                run_output = run.stdout
                if run.returncode != 0:
                    self.fail(f"compiled program failed with {run.returncode}:\n{run.stdout}")
            elif result.returncode == 0:
                run_output = "<compiler returned success without creating output>\n" + result.stdout
            return result, run_output

    def test_unknown_superclass_diagnostic_names_missing_class_and_owner(self):
        result, _ = self.run_monad(
            """
            (module Main)
            (class Missing a => Child a where (child) :: a -> a)
            (show 42)
            """
        )

        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertRegex(
            result.stdout,
            r"case\.mon:2:\d+: error\[MON-00034\]:",
        )
        self.assertIn("Missing", result.stdout)
        self.assertIn("Child", result.stdout)

    def test_superclass_instance_requires_parent_instance(self):
        result, _ = self.run_monad(
            """
            (module Main)
            (class Eq a where (eq?) :: a -> a -> Bool)
            (class Eq a => Ord a where (lt?) :: a -> a -> Bool)
            (instance Ord Int where (lt? x y) => (< x y))
            (show 42)
            """
        )

        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("error[MON-00041]", result.stdout)
        self.assertIn(
            "Eq Int",
            result.stdout,
        )
        self.assertIn("Ord Int", result.stdout)

    def test_superclass_instance_accepts_parent_instance(self):
        result, run_output = self.run_monad(
            """
            (module Main)
            (class Eq a where (eq?) :: a -> a -> Bool)
            (class Eq a => Ord a where (lt?) :: a -> a -> Bool)
            (instance Eq Int where (eq? x y) => (= x y))
            (instance Ord Int where (lt? x y) => (< x y))
            (show 42)
            """
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue(run_output.endswith("42\n"), run_output)

    def test_multiple_superclasses_require_all_parent_instances(self):
        result, _ = self.run_monad(
            """
            (module Main)
            (class Functor f where (fmap) :: Fn -> f -> f)
            (class Foldable f where (fold) :: f -> Int)
            (class (Functor f, Foldable f) => Traversable f where (traverse) :: Fn -> f -> f)
            (instance Functor Int where (fmap f x) => x)
            (instance Traversable Int where (traverse f x) => x)
            (show 42)
            """
        )

        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("error[MON-00041]", result.stdout)
        self.assertIn(
            "Foldable Int",
            result.stdout,
        )
        self.assertIn("Traversable Int", result.stdout)

    def test_instance_method_numeric_literal_uses_expected_type(self):
        result, run_output = self.run_monad(
            """
            (module Main)
            (class Num a where (negate) :: a -> a)
            (instance Num Int where (negate x) => (- 0 x))
            (show 42)
            """
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue(run_output.endswith("42\n"), run_output)

    def test_nullary_instance_method_compiles_as_zero_arg_function(self):
        result, run_output = self.run_monad(
            """
            (module Main)
            (class Additive a where (zero) :: a)
            (instance Additive Int where (zero) => 0)
            (show (zero))
            """
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue(run_output.endswith("0\n"), run_output)

    def test_prefix_instance_method_accepts_more_than_two_arguments(self):
        result, run_output = self.run_monad(
            """
            (module Main)
            (class Tri a where (tri) :: a -> a -> a -> a)
            (instance Tri Int where (tri x y z) => (+ (+ x y) z))
            (show (tri 10 12 20))
            """
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue(run_output.endswith("42\n"), run_output)

    def test_subtype_operator_numeric_width_chain(self):
        result, run_output = self.run_monad(
            """
            (module Main)
            (if U8 <: U16
              (show 1)
              (show 0))
            """
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue(run_output.endswith("1\n"), run_output)

    def test_numeric_class_defaults_link_through_imported_int_instance(self):
        result, run_output = self.run_monad(
            """
            module Main
            import Numeric
            show (sub 7 4)
            show (gcd 6 4)
            show (lcm 6 4)
            """,
            use_project_core=True,
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(run_output, "3\n2\n12\n")

    def test_subtype_operator_arbitrary_width_chain(self):
        result, run_output = self.run_monad(
            """
            (module Main)
            (if U4 <: U8
              (if U4 <: U16
                (if U4 <: Int
                  (if U8 <: U4
                    (show 0)
                    (show 1))
                  (show 0))
                (show 0))
              (show 0))
            """
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue(run_output.endswith("1\n"), run_output)

    def test_subtype_operator_refinement_to_base(self):
        result, run_output = self.run_monad(
            """
            (module Main)
            (type Positive { x ∈ Int | (> x 0) })
            (if Positive <: Int
              (show 1)
              (show 0))
            """
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue(run_output.endswith("1\n"), run_output)

    def test_subtype_operator_rejects_reverse_numeric_width(self):
        result, run_output = self.run_monad(
            """
            (module Main)
            (if U16 <: U8
              (show 1)
              (show 0))
            """
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue(run_output.endswith("0\n"), run_output)

    def test_subtype_inherits_parent_typeclass_instance(self):
        result, run_output = self.run_monad(
            """
            (module Main)
            (class Eq a where (eq?) :: a -> a -> Bool)
            (instance Eq Int where (eq? x y) => (= x y))
            (define [x :: U8] 7)
            (if (eq? x 7)
              (show 1)
              (show 0))
            """
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue(run_output.endswith("1\n"), run_output)

    def test_equals_operator_uses_eq_typeclass_instance(self):
        result, run_output = self.run_monad(
            """
            (module Main)
            (class Eq a where (eq?) :: a -> a -> Bool (not-eq?) :: a -> a -> Bool)
            (instance Eq Int where (eq? x y) => False (not-eq? x y) => True)
            (if (= 1 1)
              (show 1)
              (if (!= 1 1)
                (show 0)
                (show 2)))
            """
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue(run_output.endswith("0\n"), run_output)

    def test_deriving_show_for_nullary_adt_constructor(self):
        result, run_output = self.run_monad(
            """
            (module Main)
            (class Show a where (render) :: a -> String)
            (data Color Red | Green | Blue deriving [Show])
            (show (render Red))
            """
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue(run_output.endswith("Red\n"), run_output)

    def test_instance_method_preserves_higher_order_parameter_type(self):
        result, run_output = self.run_monad(
            """
            (module Main)
            (class Transform c where (transform) :: (a -> b) -> a -> b)
            (instance Transform Int where
              (transform f value) => (f value))
            (define (inc x) (+ x 1))
            (show (transform inc 41))
            """
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue(run_output.endswith("42\n"), run_output)

    def test_imported_user_collection_map_instance_preserves_constructor(self):
        result, run_output = self.run_monad_modules(
            {
                "User/Collection.mon": """
                    (module User.Collection [Collection map Optional Empty Present getOr])
                    (data Optional a Empty | Present a)
                    (class Collection c where (map) :: (a -> b) -> c a -> c b)
                    (instance Collection Optional where
                      (map f value) => (match value with | Empty -> Empty | (Present x) -> (Present (f x))))
                    (define (getOr [fallback : Int] [value : Optional Int] -> Int)
                      (match value with | Empty -> fallback | (Present x) -> x))
                """,
            },
            """
                (module Main)
                (import User.Collection)
                (define (inc x) (+ x 1))
                (show (getOr 0 (map inc (Present 41))))
            """,
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue(run_output.endswith("42\n"), run_output)

    def test_imported_scalar_instance_unboxes_adt_fields(self):
        result, run_output = self.run_monad_modules(
            {
                "User/Equality.mon": """
                    (module User.Equality [Eq eq?])
                    (class Eq a where (eq?) :: a -> a -> Int)
                    (instance Eq Int where
                      (eq? x y) => (if (= x y) 1 0))
                """,
                "User/Term.mon": """
                    (module User.Term [Term Empty TInteger term-equal?])
                    (import User.Equality)
                    (data Term Empty | TInteger Int)
                    (define (term-equal? [left : Term] [right : Term] -> Int)
                      (match left with | (TInteger x) -> (match right with | (TInteger y) -> (eq? x y) | _ -> 0) | _ -> 0))
                """,
            },
            """
                (module Main)
                (import User.Term)
                (show (term-equal? (TInteger 3) (TInteger 3)))
            """,
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue(run_output.endswith("1\n"), run_output)


if __name__ == "__main__":
    unittest.main()
