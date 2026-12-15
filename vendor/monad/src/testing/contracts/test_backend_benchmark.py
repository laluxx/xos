"""Behavioral contracts for the language backend benchmark matrix."""

from __future__ import annotations

import io
import threading
import time
import unittest

from src.tooling.benchmarks import (
    BackendMatrixResult,
    MATRIX_EXPECTED_OUTPUT,
    MATRIX_REPL_CODE,
    backend_matrix_specs,
    benchmark_env,
    extract_repl_value,
    render_backend_matrix,
    run_parallel_matrix,
)


class BackendBenchmarkTests(unittest.TestCase):
    def test_matrix_environment_can_isolate_core_artifacts(self):
        import tempfile
        from pathlib import Path

        with tempfile.TemporaryDirectory() as td:
            core = Path(td) / "core-copy"
            env = benchmark_env(Path(td) / "home", Path(td) / "cache", core=core)
        self.assertEqual(env["MONAD_CORE"], str(core))

    def test_default_workload_is_a_core_data_list_probe(self):
        self.assertIn("Data.List", MATRIX_REPL_CODE)
        self.assertIn("chunks-of", MATRIX_REPL_CODE)
        self.assertEqual(MATRIX_EXPECTED_OUTPUT, '("a" "b" "c" "d" "e")')

    def test_repl_value_extraction_ignores_import_acknowledgements(self):
        self.assertEqual(
            extract_repl_value(
                "Imported 13 symbol(s) from 'Data.List'.\n"
                '("a" "b" "c" "d" "e")\n'
            ),
            '("a" "b" "c" "d" "e")',
        )

    def test_matrix_keeps_real_backends_and_explicit_future_slots(self):
        specs = backend_matrix_specs()
        self.assertEqual(
            [spec.name for spec in specs],
            ["llvm", "llvm-opt", "bytecode", "x86"],
        )
        self.assertTrue(next(spec for spec in specs if spec.name == "bytecode").available)
        self.assertFalse(next(spec for spec in specs if spec.name == "x86").available)
        self.assertEqual(len(specs[0].checks), 3)

    def test_parallel_runner_executes_available_cases_concurrently(self):
        specs = [spec for spec in backend_matrix_specs() if spec.available]
        barrier = threading.Barrier(len(specs))
        active = 0
        peak = 0
        lock = threading.Lock()

        def runner(spec):
            nonlocal active, peak
            barrier.wait(timeout=2)
            with lock:
                active += 1
                peak = max(peak, active)
            time.sleep(0.01)
            with lock:
                active -= 1
            return BackendMatrixResult(
                name=spec.name, status="ok", checks=(True,) * len(spec.checks),
                elapsed_ns=1,
            )

        results = run_parallel_matrix(specs, runner, max_workers=len(specs))
        self.assertEqual(
            {result.name for result in results}, {"llvm", "llvm-opt", "bytecode"}
        )
        self.assertGreaterEqual(peak, 3)

    def test_matrix_ui_aligns_three_checks_and_marks_planned_backends(self):
        results = [
            BackendMatrixResult("llvm", "ok", (True, True, True), 1),
            BackendMatrixResult("llvm-opt", "ok", (True, True, True), 2),
            BackendMatrixResult("bytecode", "planned", (None, None, None), None,
                                "AST lowering is not wired into the compiler"),
            BackendMatrixResult("x86", "planned", (None, None, None), None,
                                "future native emitter"),
        ]
        output = io.StringIO()
        render_backend_matrix(results, stream=output, color=False, glyphs="ascii")
        text = output.getvalue()
        self.assertIn("backend", text)
        self.assertIn("compile", text)
        self.assertIn("run", text)
        self.assertIn("match", text)
        self.assertIn("OK", text)
        self.assertIn("planned", text)
        self.assertIn("bytecode", text)
        self.assertIn("x86", text)

    def test_failed_compile_does_not_claim_downstream_gates_passed(self):
        output = io.StringIO()
        render_backend_matrix(
            [BackendMatrixResult("llvm-opt", "fail", (False, None, None), None)],
            stream=output,
            color=False,
            glyphs="ascii",
        )
        text = output.getvalue()
        self.assertIn("compile X", text)
        self.assertIn("run -", text)
        self.assertIn("match -", text)


if __name__ == "__main__":
    unittest.main()
