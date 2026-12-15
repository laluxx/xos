"""Contracts for the Csmith differential oracle's compiler-result classification."""

from __future__ import annotations

import unittest

from src.testing.contracts.fuzzing.csmith import (
    FuzzError,
    ProcessResult,
    classify_compile_pair,
    classify_execution_pair,
    compare_reports,
    csmith_mode,
    unsafe_csmith_options,
    validate_csmith_arguments,
)


def process_result(
    *, returncode: int | None = 0, timed_out: bool = False, launch_error: str | None = None
) -> ProcessResult:
    return ProcessResult(["cc"], returncode, timed_out, launch_error, 0.01)


class CsmithOutcomeTests(unittest.TestCase):
    def test_both_compile_failures_are_inconclusive(self) -> None:
        self.assertEqual(
            classify_compile_pair(process_result(returncode=1), process_result(returncode=1))[0],
            "inconclusive",
        )
        self.assertEqual(
            classify_compile_pair(
                process_result(returncode=None, timed_out=True),
                process_result(returncode=None, timed_out=True),
            )[0],
            "inconclusive",
        )

    def test_one_sided_compile_failure_is_a_mismatch(self) -> None:
        status, detail = classify_compile_pair(process_result(returncode=1), process_result())
        self.assertEqual(status, "mismatch")
        self.assertIn("subject compiler", detail)

    def test_compiler_launch_error_is_a_runner_error(self) -> None:
        status, detail = classify_compile_pair(
            process_result(launch_error="permission denied"), process_result()
        )
        self.assertEqual(status, "error")
        self.assertIn("permission denied", detail)

    def test_both_execution_timeouts_are_inconclusive(self) -> None:
        timed_out = process_result(returncode=None, timed_out=True)
        status, detail = classify_execution_pair(timed_out, timed_out, stdout_equal=False, timeout=3.0)
        self.assertEqual(status, "inconclusive")
        self.assertIn("3s timeout", detail)

    def test_one_sided_execution_timeout_is_not_an_output_mismatch(self) -> None:
        timed_out = process_result(returncode=None, timed_out=True)
        status, detail = classify_execution_pair(
            timed_out, process_result(), stdout_equal=True, timeout=3.0
        )
        self.assertEqual(status, "timeout")
        self.assertIn("subject execution exceeded the 3s timeout", detail)
        self.assertIn("not an output mismatch", detail)

    def test_exit_status_and_stdout_are_both_part_of_the_oracle(self) -> None:
        status, detail = classify_execution_pair(
            process_result(returncode=1), process_result(), stdout_equal=True, timeout=3.0
        )
        self.assertEqual((status, detail), ("mismatch", "exit status differs: subject=1, reference=0"))

        status, detail = classify_execution_pair(
            process_result(), process_result(), stdout_equal=False, timeout=3.0
        )
        self.assertEqual((status, detail), ("mismatch", "stdout differs"))

    def test_matching_completed_runs_pass(self) -> None:
        self.assertEqual(
            classify_execution_pair(
                process_result(returncode=7), process_result(returncode=7), stdout_equal=True, timeout=3.0
            ),
            ("pass", ""),
        )

    def test_csmith_modes_select_cpp_and_compile_only_paths(self) -> None:
        self.assertEqual(csmith_mode([]), ("c", "c99", False))
        self.assertEqual(csmith_mode(["--lang-cpp"]), ("c++", "gnu++17", False))
        self.assertEqual(csmith_mode(["--cpp11"]), ("c", "c99", False))
        self.assertEqual(csmith_mode(["--lang-cpp", "--cpp11"]), ("c++", "gnu++17", False))
        self.assertEqual(csmith_mode(["--nomain"]), ("c", "c99", True))
        self.assertEqual(csmith_mode(["--nomain", "--main"]), ("c", "c99", False))

    def test_undefined_behavior_options_are_detected_in_both_argument_forms(self) -> None:
        self.assertEqual(
            set(unsafe_csmith_options([
                "--null-ptr-deref-prob", "5",
                "--dangling-ptr-deref-prob=0",
                "--no-safe-math",
                "--no-dangling-global-pointers",
                "--safe-math-wrappers", "0,2",
            ])),
            {
                "--no-dangling-global-pointers",
                "--no-safe-math",
                "--safe-math-wrappers=0,2",
                "--null-ptr-deref-prob=5",
            },
        )
        self.assertEqual(
            unsafe_csmith_options(["--no-safe-math", "--safe-math", "--null-ptr-deref-prob=0"]),
            [],
        )

    def test_campaign_controlled_seed_and_output_cannot_be_overridden(self) -> None:
        for arguments in (["--seed"], ["--seed=12"], ["-s12"], ["--output=elsewhere.c"], ["-oelsewhere.c"]):
            with self.subTest(arguments=arguments), self.assertRaisesRegex(FuzzError, "campaign-controlled"):
                validate_csmith_arguments(arguments)

    def test_split_output_directory_must_be_isolated_per_case(self) -> None:
        validate_csmith_arguments(["--split-files-dir", "out"])
        validate_csmith_arguments(["--split-files-dir=out"])
        for arguments in (
            ["--split-files-dir", "/tmp/shared"],
            ["--split-files-dir=../shared"],
        ):
            with self.subTest(arguments=arguments), self.assertRaisesRegex(FuzzError, "per-seed workspace"):
                validate_csmith_arguments(arguments)

    def test_standalone_reduction_modes_do_not_run_as_seeded_generators(self) -> None:
        for arguments in (
            ["--go-delta"],
            ["--delta-input", "case.c"],
            ["--reduce=config"],
        ):
            with self.subTest(arguments=arguments), self.assertRaisesRegex(FuzzError, "standalone Csmith reduction"):
                validate_csmith_arguments(arguments)

    def test_report_comparison_only_attributes_identical_inputs_and_settings(self) -> None:
        baseline = {
            "comparison_signature": "same",
            "created_at": "before",
            "results": [
                {"seed": 10, "source_sha256": "a", "status": "mismatch"},
                {"seed": 11, "source_sha256": "b", "status": "pass"},
                {"seed": 12, "source_sha256": "old", "status": "pass"},
                {"seed": 13, "source_sha256": "d", "status": "inconclusive"},
            ],
        }
        current = {
            "comparison_signature": "same",
            "results": [
                {"seed": 10, "source_sha256": "a", "status": "pass"},
                {"seed": 11, "source_sha256": "b", "status": "mismatch"},
                {"seed": 12, "source_sha256": "new", "status": "mismatch"},
                {"seed": 13, "source_sha256": "d", "status": "pass"},
                {"seed": 14, "source_sha256": "e", "status": "pass"},
            ],
        }
        comparison = compare_reports(baseline, current)
        self.assertTrue(comparison["same_configuration"])
        self.assertEqual(comparison["comparable_inputs"], 3)
        self.assertEqual([row["seed"] for row in comparison["improvements"]], [10])
        self.assertEqual([row["seed"] for row in comparison["regressions"]], [11])
        self.assertEqual([row["seed"] for row in comparison["resolved"]], [13])
        self.assertEqual([row["seed"] for row in comparison["changed_inputs"]], [12])
        self.assertEqual(comparison["added_seeds"], [14])

    def test_timeout_transitions_are_separate_from_output_regressions(self) -> None:
        baseline = {
            "comparison_signature": "same",
            "results": [
                {"seed": 20, "source_sha256": "a", "status": "timeout"},
                {"seed": 21, "source_sha256": "b", "status": "pass"},
            ],
        }
        current = {
            "comparison_signature": "same",
            "results": [
                {"seed": 20, "source_sha256": "a", "status": "pass"},
                {"seed": 21, "source_sha256": "b", "status": "timeout"},
            ],
        }

        comparison = compare_reports(baseline, current)

        self.assertEqual([row["seed"] for row in comparison["timeout_resolved"]], [20])
        self.assertEqual([row["seed"] for row in comparison["performance_regressions"]], [21])
        self.assertEqual(comparison["regressions"], [])

    def test_changed_comparison_settings_withhold_attribution(self) -> None:
        baseline = {
            "comparison_signature": "old-settings",
            "results": [{"seed": 4, "source_sha256": "same", "status": "pass"}],
        }
        current = {
            "comparison_signature": "new-settings",
            "results": [{"seed": 4, "source_sha256": "same", "status": "mismatch"}],
        }
        comparison = compare_reports(baseline, current)
        self.assertFalse(comparison["same_configuration"])
        self.assertEqual(comparison["regressions"][0]["seed"], 4)


if __name__ == "__main__":
    unittest.main()
