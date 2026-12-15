"""Behavioral contracts for honest three-runtime benchmark reports."""
import subprocess
import unittest
from pathlib import Path
import sys
import hashlib
import contextlib
import io
import json
import tempfile
from unittest import mock

sys.path.insert(0, str(Path(__file__).parent))
import compare


class ComparisonTests(unittest.TestCase):
    def test_canonical_comparison_defaults_to_the_guile_speed_gate(self):
        parser = compare.build_parser()
        args = parser.parse_args([])
        self.assertEqual(args.require_faster_than, "Guile")
        lost_row = {"case": "pair-read", "runtimes": {
            "Monad": {"ok": True, "median_ns_per_op": 2.2},
            "Guile": {"ok": True, "median_ns_per_op": 2.1},
            "Emacs Lisp": {"ok": True, "median_ns_per_op": 75.0},
        }}
        self.assertFalse(compare.evaluate_speed_gates(
            [lost_row], args.require_faster_than)["passed"])

    def test_cli_exits_nonzero_for_a_guile_loss_without_flags(self):
        lost_row = {"case": "pair-read", "runtimes": {
            name: {"ok": True, "median_ns_per_op": value, "error": None,
                   "samples_ns": [value]}
            for name, value in (("Monad", 2.2), ("Guile", 2.1),
                                ("Emacs Lisp", 75.0))}}
        with tempfile.TemporaryDirectory() as temporary:
            report_path = Path(temporary) / "report.json"
            build_dir = Path(temporary) / "drivers"
            build_dir.mkdir()
            for name in ("monad", "guile", "emacs.so"):
                (build_dir / name).write_bytes(b"test driver")
            with contextlib.ExitStack() as stack:
                stack.enter_context(mock.patch.object(
                    compare, "build_drivers", return_value=[]))
                stack.enter_context(mock.patch.object(
                    compare, "measure", return_value=[lost_row]))
                stack.enter_context(mock.patch.object(
                    compare, "run_checked", return_value="mock version"))
                stack.enter_context(mock.patch.object(
                    compare, "hash_provenance_inputs", return_value={}))
                stack.enter_context(mock.patch.object(
                    compare, "cpu_identity", return_value=("test cpu", "fixture")))
                stack.enter_context(mock.patch(
                    "sys.argv", ["compare.py", "--no-build", "--build-dir",
                                 str(build_dir), "--output", str(report_path)]))
                stack.enter_context(contextlib.redirect_stdout(io.StringIO()))
                status = compare.main()
            report = json.loads(report_path.read_text())
        self.assertEqual(status, 1)
        self.assertFalse(report["passed"])
        self.assertEqual(report["speed_gate"]["baseline"], "Guile")
        self.assertFalse(report["speed_gate"]["passed"])

    def test_strict_speed_gate_requires_monad_to_beat_baseline_in_every_row(self):
        def row(case, monad, guile):
            return {"case": case, "runtimes": {
                "Monad": {"ok": True, "median_ns_per_op": monad},
                "Guile": {"ok": True, "median_ns_per_op": guile},
                "Emacs Lisp": {"ok": True, "median_ns_per_op": 9.0},
            }}
        self.assertTrue(compare.speed_gate_passed(
            [row("pair-read", 1.9, 2.1), row("list-walk", 2.0, 3.0)], "Guile"))
        self.assertFalse(compare.speed_gate_passed(
            [row("pair-read", 1.9, 2.1), row("list-walk", 3.0, 3.0)], "Guile"))
        self.assertFalse(compare.speed_gate_passed(
            [row("pair-read", 2.2, 2.1)], "Guile"))
        guile_loss_emacs_win = row("pair-read", 2.2, 2.1)
        guile_loss_emacs_win["runtimes"]["Emacs Lisp"]["median_ns_per_op"] = 99.0
        self.assertFalse(compare.evaluate_speed_gates(
            [guile_loss_emacs_win], "Emacs Lisp")["passed"])

    def test_report_hash_manifest_covers_split_runtime_inputs_and_build_config(self):
        paths = compare.provenance_hash_paths()
        names = {path.name for path in paths}
        self.assertTrue({"runtime.c", "foreign.c", "registry.c", "value.c",
                         "object_space.c", "Makefile", "embed.exports",
                         "CMakeLists.txt", "make", "benchmark.py"} <= names)
        self.assertTrue({"runtime_internal.h", "registry_internal.h",
                         "value_internal.h", "object_space_internal.h", "monad.h",
                         "surface_internal.h", "embed.h", "common.h",
                         "monad.c", "guile.c", "emacs.c", "compare.py"} <= names)
        hashes = compare.hash_provenance_inputs()
        self.assertEqual(set(hashes), {str(path) for path in paths})
        for path in paths:
            with self.subTest(path=path):
                self.assertEqual(hashes[str(path)], hashlib.sha256(path.read_bytes()).hexdigest())

    def test_cpu_identity_reports_value_and_origin_or_explicit_unavailability(self):
        identity, source = compare.cpu_identity()
        if identity is None:
            self.assertEqual(source, "unavailable")
        else:
            self.assertTrue(identity.strip())
            self.assertTrue(source)

    def test_every_benchmark_case_names_its_measured_api_path(self):
        self.assertEqual(set(compare.API_PATHS), set(compare.CASES))
        self.assertIn("monad_find_i64_function", compare.API_PATHS["native-call"])
        self.assertIn("scm_call_1", compare.API_PATHS["native-call"])
        self.assertIn("env->funcall", compare.API_PATHS["native-call"])
        self.assertIn("inline tagged i64", compare.API_PATHS["integer-roundtrip"])
        self.assertIn("pair_borrowed", compare.API_PATHS["list-walk"])
        self.assertIn("car+tail", compare.API_PATHS["pair-read"])
        self.assertIn("scm_cdr", compare.API_PATHS["pair-read"])
        self.assertIn("Emacs car + cdr", compare.API_PATHS["pair-read"])
        self.assertIn("256 cells", compare.API_PATHS["list-walk-256"])

    def test_checksum_includes_integer_wraparound(self):
        self.assertEqual(compare.expected_checksum("integer-roundtrip", 1025), 523776)
        self.assertEqual(compare.expected_checksum("binding-read", 17),
                         sum((i * 4051) % 8192 for i in range(17)))
        self.assertEqual(compare.expected_checksum("list-walk", 3), 1488)
        self.assertEqual(compare.expected_checksum("list-walk-256", 3), 97920)
        self.assertEqual(compare.expected_checksum("native-call", 3), 6)

    def test_parse_requires_exact_case_count_checksum_and_positive_time(self):
        self.assertEqual(compare.parse_sample("BENCH pair-read 2 100 82\n", "pair-read", 2), 100)
        self.assertEqual(compare.parse_sample(
            "BENCH list-walk-256 2 100 65280\n", "list-walk-256", 2), 100)
        self.assertEqual(compare.parse_sample(
            "BENCH native-call 3 100 6\n", "native-call", 3), 100)
        for output in ("", "BENCH pair-read 2 100 81", "BENCH pair-read 3 100 123",
                       "BENCH list-walk 2 100 82", "BENCH pair-read 2 0 82",
                       "BENCH pair-read 2 -1 82", "noise\nBENCH pair-read 2 100 82",
                       "BENCH pair-read 2 100 82\nBENCH pair-read 2 100 82"):
            with self.subTest(output=output), self.assertRaises(ValueError):
                compare.parse_sample(output, "pair-read", 2)

    def test_three_checked_cells_require_execution_and_correctness(self):
        def execute(command, **kwargs):
            runtime, case, count = command
            return subprocess.CompletedProcess(command, 0,
                f"BENCH {case} {count} 100 {compare.expected_checksum(case, int(count))}", "")
        commands = {name: lambda case, n, name=name: [name, case, str(n)]
                    for name in compare.RUNTIMES}
        rows = compare.measure(["pair-read"], commands, 2, 2, 1, execute=execute)
        self.assertTrue(compare.report_passed(rows))
        self.assertEqual(len(rows[0]["runtimes"]), 3)
        self.assertTrue(all(len(cell["samples_ns"]) == 2
                            for cell in rows[0]["runtimes"].values()))
        self.assertIn("[✓ ✓ ✓]", compare.format_row(rows[0]))

    def test_failed_cell_does_not_hide_other_runtimes(self):
        for failure in ("crash", "checksum", "missing", "timeout"):
            visited = []
            def execute(command, **kwargs):
                runtime, case, count = command
                visited.append(runtime)
                if runtime == "Guile":
                    if failure == "missing":
                        raise FileNotFoundError("missing guile")
                    if failure == "timeout":
                        raise subprocess.TimeoutExpired(command, 1)
                    return subprocess.CompletedProcess(command,
                        -11 if failure == "crash" else 0,
                        f"BENCH {case} {count} 100 0", "failure detail")
                return subprocess.CompletedProcess(command, 0,
                    f"BENCH {case} {count} 100 82", "")
            commands = {name: lambda case, n, name=name: [name, case, str(n)]
                        for name in compare.RUNTIMES}
            with self.subTest(failure=failure):
                rows = compare.measure(["pair-read"], commands, 2, 1, 0, execute=execute)
                self.assertFalse(compare.report_passed(rows))
                self.assertEqual(set(visited), set(compare.RUNTIMES))
                self.assertIn("[✓ ✗ ✓]", compare.format_row(rows[0]))
                self.assertTrue(rows[0]["runtimes"]["Guile"]["error"])

    def test_incomplete_report_cannot_pass(self):
        self.assertFalse(compare.report_passed([]))
        self.assertFalse(compare.report_passed([{"runtimes": {"Monad": {"ok": True}}}]))


if __name__ == "__main__":
    unittest.main()
