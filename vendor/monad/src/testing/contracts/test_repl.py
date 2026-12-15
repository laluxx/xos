import json
import os
import pty
import re
import select
import subprocess
import tempfile
import time
import unittest
from pathlib import Path

from src.testing.monad_binary import resolve_monad_binary


MONAD = resolve_monad_binary()
ROOT = Path(__file__).resolve().parents[3]


ANSI_RE = re.compile(r"\x1b\[[0-9;]*m")


def clean_output(value: str) -> str:
    return ANSI_RE.sub("", value).strip()


class ReplTests(unittest.TestCase):
    def run_repl(
        self, source: str, timeout: int = 15
    ) -> subprocess.CompletedProcess[str]:
        with tempfile.TemporaryDirectory(prefix="monadc-repl-") as td:
            env = os.environ.copy()
            env["HOME"] = td
            env["MONAD_NO_PROMPT"] = "1"
            return subprocess.run(
                [str(MONAD), "repl"],
                input=source,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=timeout,
            )

    def test_repl_evaluates_piped_one_line_wisp(self):
        result = self.run_repl("show 42\n")

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(clean_output(result.stdout), "42")

    def test_immediately_invoked_rest_lambdas_use_closure_abi(self):
        source = (
            "(begin "
            "(define (collect . args) args) "
            "(list (collect 1 2) "
            "((lambda (. args) args) 3 4) "
            "((lambda (head . args) (list head args)) 9 1 2)))"
        )
        with tempfile.TemporaryDirectory(prefix="monadc-rest-lambda-") as td:
            env = os.environ.copy()
            env["HOME"] = td
            result = subprocess.run(
                [str(MONAD), "--eval", source],
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=15,
            )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(
            clean_output(result.stdout).splitlines()[-1],
            "((1 2) (3 4) (9 (1 2)))",
        )

    def test_tail_position_is_not_inherited_by_let_star_initializers(self):
        source = (
            "(begin "
            "(define (if-bound-body value) "
            "  (let* ([empty (quote ())] "
            "         [entry (if (nil? empty) "
            "                    (list value value) "
            "                    (quote ()))]) "
            "    (list entry (cons value entry)))) "
            "(if-bound-body (quote input)))"
        )
        with tempfile.TemporaryDirectory(prefix="monadc-let-star-tail-") as td:
            env = os.environ.copy()
            env["HOME"] = td
            result = subprocess.run(
                [str(MONAD), "--eval", source],
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=15,
            )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(
            clean_output(result.stdout).splitlines()[-1],
            "((input input) (input input input))",
        )

    def test_repl_accepts_a_complete_compilable_module_source_unit(self):
        source = (
            ";;; PasteParity.mon --- complete source-unit REPL parity\n\n"
            ":Author Regression\n\n"
            ";;; Commentary:\n\n"
            "                       #\n"
            "  Documentation and Unicode such as 101₂ are not code.\n\n"
            ";;; Code:\n\n"
            "module PasteParity [answer later]\n\n"
            "define answer :: Int -> Int\n"
            "  x -> later x\n\n"
            "define later :: Int -> Int\n"
            "  x -> x + 1\n\n"
            "show (answer 41)\n"
        )

        with tempfile.TemporaryDirectory(prefix="monadc-repl-parity-") as td:
            path = Path(td) / "PasteParity.mon"
            path.write_text(source, encoding="utf-8")
            compiled = subprocess.run(
                [str(MONAD), str(path), "-o", str(Path(td) / "PasteParity")],
                text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                check=False, timeout=30,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)

        result = self.run_repl(source, timeout=30)
        output = clean_output(result.stdout)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("42", output.splitlines())
        self.assertNotIn("unexpected character", output)
        self.assertNotIn("unbound variable", output)
        self.assertNotIn("ORC lookup failed", output)

    def test_repl_accepts_the_complete_relations_how_to_source_unit(self):
        source = (ROOT / "how_to" / "Relations.mon").read_text(
            encoding="utf-8"
        )
        result = self.run_repl(source, timeout=60)
        output = clean_output(result.stdout)

        self.assertEqual(result.returncode, 0, result.stdout)
        for expected in [
            "(alice carol)", "(pizza sushi)", "4", "False", "True"
        ]:
            self.assertIn(expected, output.splitlines())
        self.assertNotIn("REPL source-unit input requires", output)

    def test_repl_and_compiler_accept_mat4_type_file_wisp_methods(self):
        source = (ROOT / "core/Mat4.mon").read_text(encoding="utf-8")
        with tempfile.TemporaryDirectory(prefix="monadc-mat4-source-unit-") as td:
            path = Path(td) / "Mat4.mon"
            path.write_text(source, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = td
            env["MONAD_CORE"] = str(ROOT / "core")
            compiled = subprocess.run(
                [str(MONAD), "test", str(path)],
                cwd=td,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=30,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            self.assertIn("rotate then translate", compiled.stdout)

            result = self.run_repl(
                f",load {path}\n"
                "(define [matrix-point :: HomogeneousPoint] "
                "(Mat4.transform-point (Mat4.translation 5.0 6.0 7.0) 2.0 3.0 4.0))\n"
                "show matrix-point.x\n", timeout=30
            )
        output = clean_output(result.stdout)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("Mat4", output)
        self.assertNotIn("Expected module name after 'module'", output)
        self.assertNotIn("unbound variable", output)
        self.assertNotIn("ORC lookup failed", output)
        self.assertRegex(output.splitlines()[-1], r"^7(?:\.0+)?$", output)

    def test_repl_recognizes_an_interactively_pasted_source_unit(self):
        source = (
            ";;; InteractivePaste.mon --- source-unit paste\n\n"
            ";;; Commentary:\n"
            "             ### raw documentation\n"
            ";;; Code:\n"
            "module InteractivePaste [answer later]\n"
            "define answer :: Int -> Int\n"
            "  x -> later x\n"
            "define later :: Int -> Int\n"
            "  x -> x + 1\n"
            "show (answer 41)\n"
        )
        with tempfile.TemporaryDirectory(prefix="monadc-repl-paste-") as td:
            env = os.environ.copy()
            env["HOME"] = td
            env["INSIDE_EMACS"] = "1"
            env["MONAD_NO_PROMPT"] = "1"
            master, slave = pty.openpty()
            repl = subprocess.Popen(
                [str(MONAD), "repl"], env=env, stdin=slave, stdout=slave,
                stderr=slave, close_fds=True,
            )
            os.close(slave)
            chunks = []
            try:
                os.write(master, source.encode())
                deadline = time.monotonic() + 15
                output = ""
                while time.monotonic() < deadline and "42" not in output:
                    ready, _, _ = select.select([master], [], [], 0.2)
                    if not ready:
                        continue
                    chunks.append(os.read(master, 8192))
                    output = b"".join(chunks).decode(errors="replace")
                self.assertIn("42", output, output)
                self.assertNotIn("unexpected character", output)
                self.assertNotIn("ORC lookup failed", output)
                os.write(master, b"show (answer 1)\n")
                deadline = time.monotonic() + 8
                while time.monotonic() < deadline and "\r\n2\r\n" not in output:
                    ready, _, _ = select.select([master], [], [], 0.2)
                    if ready:
                        chunks.append(os.read(master, 8192))
                        output = b"".join(chunks).decode(errors="replace")
                self.assertIn("\r\n2\r\n", output, output)
            finally:
                try:
                    os.write(master, b"\x04")
                except OSError:
                    pass
                try:
                    repl.wait(timeout=8)
                except subprocess.TimeoutExpired:
                    repl.terminate()
                    repl.wait(timeout=3)
                os.close(master)

    def test_repl_bare_integer_expression_prints_one_line(self):
        result = self.run_repl("3 + 3\n")

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(clean_output(result.stdout), "6")

    def test_repl_type_commands_infer_names_and_expressions(self):
        result = self.run_repl("answer = 42\n:t answer\n:type answer + 1\n")

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertIn("answer :: Int", output)
        self.assertIn("answer + 1 :: Int", output)

    def test_repl_applies_core_identity_function_in_wisp_syntax(self):
        result = self.run_repl("id 3\n")

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(clean_output(result.stdout), "3")

    def test_repl_applies_implicit_sequence_take_in_wisp_syntax(self):
        result = self.run_repl(
            'take 5 [1..20]\ntake 3 "monad"\ndrop 3 "porcodio"\n'
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(
            clean_output(result.stdout).splitlines(),
            ["[1 2 3 4 5]", '"mon"', '"codio"'],
        )

    def test_repl_prints_builtin_features_without_crashing(self):
        result = self.run_repl("show *features*\n")

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertNotIn("runtime crash", output)
        self.assertNotIn("SIGSEGV", output)
        self.assertNotIn("JIT session error", output)
        self.assertRegex(output, r"[\[(].*:[A-Za-z0-9_-]+.*[\])]")

    def test_repl_builtin_features_remain_valid_across_many_jit_modules(self):
        result = self.run_repl(("show *features*\nshow 1\n" * 40))

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertNotIn("runtime crash", output)
        self.assertNotIn("IR verification failed", output)
        self.assertEqual(output.splitlines().count("1"), 40)

    def test_repl_recovers_after_a_codegen_error_in_the_same_process(self):
        result = self.run_repl("show missing-name\nshow 42\n")

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertIn("unbound variable: missing-name", output)
        self.assertEqual(output.splitlines()[-1], "42")
        self.assertNotIn("runtime crash", output)

    def test_repl_command_protocol_is_machine_readable(self):
        result = self.run_repl(":help\n:complete sho\n")

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertIn("REPL commands:", output)
        self.assertIn("__COMPLETIONS__", output)
        self.assertIn("show\tbuiltin", output)
        self.assertTrue(output.endswith("__END__"), output)

    def test_unregistered_colon_form_evaluates_as_a_keyword(self):
        result = self.run_repl(":keyword\n")

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(clean_output(result.stdout), ":keyword")

    def test_repl_loads_an_indented_wisp_module_before_importing_it(self):
        vec = ROOT / "core/prelude/Data/Vec.mon"
        result = self.run_repl(
            f",load {vec}\n\nVec\n\n,complete Vec.\n",
            timeout=30,
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertIn("Loading module 'Data.Vec'", output)
        self.assertNotIn("Expected ']'", output)
        self.assertNotIn("0 ok, 6 skipped", output)
        self.assertIn("Vec : data type", output)
        self.assertNotIn("__field0 :: Int", output)
        self.assertIn("Vec.head", output)

    def test_repl_persists_heap_values_across_jit_modules(self):
        result = self.run_repl(
            "define values (list 1 2 3)\n"
            "show 0\n"
            "show values\n"
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertNotIn("runtime crash", output)
        self.assertEqual(output.splitlines()[-1], "(1 2 3)")

    def test_repl_handles_a_long_lived_session_without_jit_corruption(self):
        source = "".join(f"show ({index} + 1)\n" for index in range(150))
        result = self.run_repl(source)

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertNotIn("runtime crash", output)
        self.assertNotIn("IR verification failed", output)
        self.assertEqual(output.splitlines(), [str(index + 1) for index in range(150)])

    def test_repl_persists_top_level_value_definitions(self):
        result = self.run_repl(
            "define x 30\n"
            "x\n"
            "show (x + 12)\n"
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        lines = clean_output(result.stdout).splitlines()
        self.assertNotIn("runtime crash", result.stdout)
        self.assertNotIn("JIT session error", result.stdout)
        self.assertNotIn("ORC lookup failed", result.stdout)
        self.assertEqual(lines[0], "30")
        self.assertEqual(lines[-1], "42")

    def test_repl_persists_a_composite_value_without_duplicate_orc_symbol(self):
        result = self.run_repl(
            "x = 3\n"
            "y = 2\n"
            "xs = [x y x]\n"
            "xs\n"
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertNotIn("duplicate definition of symbol", output)
        self.assertEqual(output.splitlines(), ["[3 2 3]"])

    def test_repl_evaluates_multiline_wisp_typed_function_then_call(self):
        result = self.run_repl(
            "define add2 :: Int -> Int\n"
            "  x -> x + 2\n"
            "\n"
            "show (add2 40)\n"
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("42", clean_output(result.stdout).splitlines())

    def test_repl_waits_for_an_indented_typed_value_body(self):
        source = (
            "define shades :: [Char]\n"
            "  list '.' ',' '-' '~' ':' ';' '=' '!' '*' '#' '$' '@'\n"
            "\n"
            "define inline-value :: Int 7\n"
            "show (count shades)\n"
            "show inline-value\n"
        )
        result = self.run_repl(source)

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertEqual(output.splitlines(), ["12", "7"])
        self.assertNotIn("function body cannot be empty", output)
        self.assertNotIn("runtime crash", output)

    def test_repl_function_redefinition_shadows_the_previous_jit_symbol(self):
        result = self.run_repl(
            "define double x -> (x * 2)\n"
            "double 3\n"
            "double double 3\n"
            "define double x -> (x * 3)\n"
            "double 3\n"
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertNotIn("duplicate definition of symbol", output)
        self.assertEqual(output.splitlines(), ["6", "12", "9"])

    def test_repl_where_helpers_are_private_to_each_jit_module(self):
        definition = (
            "define double :: Num a => a -> a\n"
            "  n -> double double n\n"
            "  where\n"
            "    double x -> (x * 2)\n"
            "\n"
        )
        result = self.run_repl(definition + definition + "double 3\n")

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertNotIn("duplicate definition of symbol", output)
        self.assertRegex(output.splitlines()[-1], r"^-?[0-9]+$")

    def test_repl_polymorphic_where_body_returns_its_computed_value(self):
        result = self.run_repl(
            "define quadruple :: Num a => a -> a\n"
            "  n -> double double n\n"
            "  where\n"
            "    double x -> (x * 2)\n"
            "\n"
            "quadruple 1\n"
            "quadruple 2\n"
            "quadruple 3\n"
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(clean_output(result.stdout).splitlines(), ["4", "8", "12"])

    def test_ir_command_prints_the_named_repl_definition(self):
        result = self.run_repl(
            "define quadruple :: Num a => a -> a\n"
            "  n -> n * 4\n\n"
            ":ir quadruple\n"
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertIn("define", output)
        self.assertIn("quadruple", output)
        self.assertIn("mul", output)

    def test_closed_live_calls_use_native_bodies_and_keep_first_class_generations(self):
        result = self.run_repl(
            "(define (raw-answer) 42)\n"
            "(define (raw-step [x : Int]) (+ x 1))\n"
            "(define saved-answer raw-answer)\n"
            "(define [raw-caller :: Int -> Int] "
            "(lambda ([x : Int]) (+ (raw-answer) (raw-step x))))\n"
            ":ir raw-caller\n"
            "(raw-caller 3)\n"
            "show saved-answer\n"
            "(define (raw-answer) 100)\n"
            "show saved-answer\n"
            "(raw-caller 3)\n"
            "(define [new-caller :: Int -> Int] "
            "(lambda ([x : Int]) (+ (raw-answer) (raw-step x))))\n"
            "(new-caller 3)\n"
        )
        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        native_ir = output[output.index("define i64"):output.index("}\n") + 1]
        self.assertRegex(native_ir, r"call i64 @[^ ]*raw-answer")
        self.assertRegex(native_ir, r"call i64 @[^ ]*raw-step\(i64")
        for erased_boundary in ("@rt_closure_calln", "@malloc", "@free", "call ptr"):
            self.assertNotIn(erased_boundary, native_ir)
        self.assertEqual(output.splitlines()[-5:], ["46", "42", "42", "46", "104"])

    def test_repl_evaluates_general_indented_wisp_application(self):
        result = self.run_repl(
            "show\n"
            "  id 42\n"
            "\n"
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(clean_output(result.stdout), "42")

    def test_repl_evaluates_multiline_parenthesized_expression_at_eof(self):
        result = self.run_repl(
            "show (\n"
            "  id 42)\n"
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(clean_output(result.stdout), "42")

    def test_repl_evaluates_multiline_wisp_pattern_clauses(self):
        result = self.run_repl(
            "define choose :: Int -> Int\n"
            "  0 -> 10\n"
            "  x -> x + 1\n"
            "\n"
            "show (choose 0)\n"
            "show (choose 4)\n"
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(clean_output(result.stdout).splitlines(), ["10", "5"])

    def test_repl_redefines_question_mark_pattern_function_with_integer_patterns(self):
        result = self.run_repl(
            "define is? :: Int -> Int\n"
            "  1 -> 420\n"
            "  2 -> 69\n"
            "\n"
            "is? 1\n"
            "is? 2\n"
            "define is? :: Int -> Int\n"
            "  0 + 1 -> 421\n"
            "  2 -> 69\n"
            "\n"
            "is? 1\n"
            "is? 2\n"
            "define is? :: Int -> Int\n"
            "  (1 + 1) -> 422\n"
            "  1 -> 421\n"
            "\n"
            "is? 2\n"
            "is? 1\n"
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertNotIn("runtime crash", output)
        self.assertNotIn("called undefined function", output)
        self.assertEqual(
            output.splitlines(), ["420", "69", "421", "69", "422", "421"]
        )

    def test_repl_implicitly_imports_nat_for_typed_pattern_functions(self):
        result = self.run_repl(
            "define nat-id :: Nat -> Nat\n"
            "  n -> n\n"
            "\n"
            "show (nat-to-int (nat-id (S (S Z))))\n"
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertNotIn("unknown input parameter type 'Nat'", output)
        self.assertEqual(output.splitlines(), ["2"])

    def test_repl_evaluates_polymorphic_list_pattern_clauses(self):
        result = self.run_repl(
            "define last :: [a] -> a?\n"
            "  []     -> nil\n"
            "  [x]    -> x\n"
            "  [_|xs] -> last xs\n"
            "\n"
            "show (last (list 1 2 3))\n"
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertNotIn("expected one complete form", output)
        self.assertEqual(output.splitlines(), ["3"])

    def test_repl_auto_prints_polymorphic_adt_result_without_show(self):
        result = self.run_repl(
            "define last :: [a] -> a?\n"
            "  [] -> nil\n"
            "  [x] -> x\n"
            "  [_|xs] -> last xs\n"
            "\n"
            "last [1 2 3]\n"
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(clean_output(result.stdout).splitlines(), ["3"])

    def test_repl_list_patterns_treat_string_as_character_collection(self):
        result = self.run_repl(
            "define last :: [a] -> a?\n"
            "  [] -> nil\n"
            "  [x] -> x\n"
            "  [_|xs] -> last xs\n\n"
            'last "ciao"\n'
        )
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(clean_output(result.stdout).splitlines(), ["'o'"])

    def test_repl_prints_bare_and_bracketed_ranges_as_values(self):
        result = self.run_repl("1..5\n[1..5]\n")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(
            clean_output(result.stdout).splitlines(),
            ["(1 2 3 4 5)", "[1 2 3 4 5]"],
        )

    def test_repl_calls_constrained_polymorphic_numeric_function(self):
        result = self.run_repl(
            "define double :: Num a => a -> a\n"
            "  n -> (* 2 n)\n\n"
            "double 3\n"
        )
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(clean_output(result.stdout).splitlines(), ["6"])

    def test_repl_variadic_prefix_operator_is_one_form(self):
        result = self.run_repl("+ 3 3 3 3 3 3 3 3 3 3 3 3 3\n")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(clean_output(result.stdout).splitlines(), ["39"])

    def test_repl_reports_invalid_input_then_recovers_for_the_next_form(self):
        result = self.run_repl("]\nid 9\n")

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertIn("MON-00198", output)
        self.assertNotIn("DEBUG", output)
        self.assertEqual(output.splitlines()[-1], "9")

    def test_repl_imported_core_method_runs_without_debug_noise(self):
        with tempfile.TemporaryDirectory(prefix="monadc-repl-import-") as td:
            env = os.environ.copy()
            env["HOME"] = td
            env["MONAD_NO_PROMPT"] = "1"
            result = subprocess.run(
                [str(MONAD), "repl"],
                input="import Data.Bool\nnot True\n",
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=15,
            )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertNotIn("DEBUG nm:", result.stdout)
        self.assertNotIn("[dep] Warning:", result.stdout)
        self.assertNotIn("Class:", result.stdout)
        self.assertTrue(clean_output(result.stdout).endswith("False"), result.stdout)

    def test_repl_missing_module_uses_structured_diagnostic(self):
        with tempfile.TemporaryDirectory(prefix="monadc-repl-missing-") as td:
            env = os.environ.copy()
            env["HOME"] = td
            env["MONAD_NO_PROMPT"] = "1"
            result = subprocess.run(
                [str(MONAD), "--diagnostic-format=json", "repl"],
                input="import Definitely.Missing\n",
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                check=False,
                timeout=30,
            )

        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        records = [
            json.loads(line)
            for line in result.stderr.splitlines()
            if line.strip()
        ]
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00056")
        self.assertEqual(records[0]["name"], "missing-import-module")
        self.assertIn("Definitely.Missing", records[0]["message"])

    def test_connect_failures_emit_registered_json_diagnostics(self):
        with tempfile.TemporaryDirectory(prefix="monadc-connect-") as td:
            root = Path(td)
            empty_runtime = root / "runtime"
            empty_runtime.mkdir()
            cases = (
                (
                    str(empty_runtime),
                    "MON-00120",
                    "repl-process-name-not-found",
                ),
                (
                    str(root / "missing-runtime"),
                    "MON-00119",
                    "repl-control-directory-open-failed",
                ),
                (
                    "x" * 600,
                    "MON-00118",
                    "repl-control-directory-too-long",
                ),
            )
            for runtime_directory, code, name in cases:
                with self.subTest(name=name):
                    env = os.environ.copy()
                    env["HOME"] = td
                    env["MONAD_RUNTIME_DIR"] = runtime_directory
                    result = subprocess.run(
                        [
                            str(MONAD),
                            "--diagnostic-format=json",
                            "connect",
                            "DefinitelyNotRunning",
                        ],
                        env=env,
                        text=True,
                        stdout=subprocess.PIPE,
                        stderr=subprocess.PIPE,
                        check=False,
                        timeout=30,
                    )
                    self.assertEqual(result.returncode, 1, result.stderr)
                    records = [
                        json.loads(line)
                        for line in result.stderr.splitlines()
                        if line.strip()
                    ]
                    self.assertEqual(len(records), 1, result.stderr)
                    self.assertEqual(records[0]["code"], code)
                    self.assertEqual(records[0]["name"], name)

    def test_attach_failure_uses_registered_json_diagnostic(self):
        with tempfile.TemporaryDirectory(prefix="monadc-attach-") as td:
            env = os.environ.copy()
            env["HOME"] = td
            env["MONAD_RUNTIME_DIR"] = str(Path(td) / "empty-runtime")
            Path(env["MONAD_RUNTIME_DIR"]).mkdir()
            result = subprocess.run(
                [
                    str(MONAD),
                    "--diagnostic-format=json",
                    "repl",
                    "--attach",
                    "99999999",
                ],
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                check=False,
                timeout=30,
            )

        self.assertEqual(result.returncode, 1, result.stderr)
        records = [
            json.loads(line)
            for line in result.stderr.splitlines()
            if line.strip()
        ]
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00122")
        self.assertEqual(records[0]["name"], "repl-process-attach-failed")

    def test_repl_load_missing_source_uses_compiler_diagnostic(self):
        with tempfile.TemporaryDirectory(prefix="monadc-repl-load-") as td:
            env = os.environ.copy()
            env["HOME"] = td
            env["MONAD_NO_PROMPT"] = "1"
            missing = Path(td) / "absent source.mon"
            result = subprocess.run(
                [str(MONAD), "--diagnostic-format=json", "repl"],
                input=f":load {missing}\n",
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                check=False,
                timeout=30,
            )

        records = [
            json.loads(line)
            for line in result.stderr.splitlines()
            if line.strip()
        ]
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(len(records), 1, result.stderr)
        self.assertEqual(records[0]["code"], "MON-00063")
        self.assertEqual(records[0]["name"], "source-file-open-failed")
        self.assertIn(str(missing), records[0]["message"])

    def test_repl_imported_values_work_qualified_and_unqualified(self):
        result = self.run_repl(
            "import Math\n"
            "Math.e\n"
            "show Math.e\n"
            "e\n",
            timeout=30,
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        output = clean_output(result.stdout)
        self.assertNotIn("no module context", output)
        self.assertNotIn("JIT session error", output)
        self.assertNotIn("ORC lookup failed", output)
        self.assertGreaterEqual(output.count("2.71828"), 3, output)

    def test_eval_runs_import_then_expression_in_one_source_argument(self):
        with tempfile.TemporaryDirectory(prefix="monadc-eval-import-") as td:
            env = os.environ.copy()
            env["HOME"] = td
            result = subprocess.run(
                [str(MONAD), "eval", "import Data.Bool\nnot True"],
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=15,
            )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue(clean_output(result.stdout).endswith("False"), result.stdout)

    def test_parallel_eval_imports_use_independent_shared_modules(self):
        with tempfile.TemporaryDirectory(prefix="monadc-eval-parallel-") as td:
            processes = []
            for index in range(6):
                home = os.path.join(td, str(index))
                os.mkdir(home)
                env = os.environ.copy()
                env["HOME"] = home
                processes.append(subprocess.Popen(
                    [str(MONAD), "eval", "import Data.Bool\nnot True"],
                    env=env,
                    text=True,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT,
                ))

            results = [process.communicate(timeout=20) for process in processes]

        for process, (output, _) in zip(processes, results):
            self.assertEqual(process.returncode, 0, output)
            self.assertTrue(clean_output(output).endswith("False"), output)

    def test_eval_data_list_import_hides_codegen_diagnostics(self):
        with tempfile.TemporaryDirectory(prefix="monadc-eval-list-") as td:
            env = os.environ.copy()
            env["HOME"] = td
            result = subprocess.run(
                [str(MONAD), "eval", "import Data.List\n1"],
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=20,
            )

        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertNotIn("MONO [", result.stdout)
        self.assertNotIn("Constructor:", result.stdout)
        self.assertNotIn("Data type:", result.stdout)
        self.assertTrue(clean_output(result.stdout).endswith("1"), result.stdout)

    def test_repl_imports_every_core_module(self):
        core_root = ROOT / "core"
        sources = sorted(core_root.rglob("*.mon"))
        module_names = []
        module_pattern = re.compile(
            r"^module[ \t]+([A-Za-z_][A-Za-z0-9_.]*)", re.MULTILINE
        )
        for path in sources:
            relative = path.relative_to(core_root)
            if any(part.startswith(".") or part == "tests"
                   for part in relative.parts):
                continue
            match = module_pattern.search(path.read_text(encoding="utf-8"))
            if match:
                module_names.append(match.group(1))

        self.assertGreater(len(module_names), 20)
        for name in module_names:
            with self.subTest(module=name):
                result = self.run_repl(
                    f"import {name}\nshow 4242\n", timeout=60
                )
                self.assertEqual(result.returncode, 0, result.stdout)
                output = clean_output(result.stdout)
                self.assertNotIn("runtime crash", output)
                self.assertNotIn("failed to compile module", output)
                self.assertNotIn("IR verification failed", output)
                self.assertNotIn("error:", output.lower())
                self.assertEqual(output.splitlines()[-1], "4242")


if __name__ == "__main__":
    unittest.main()
