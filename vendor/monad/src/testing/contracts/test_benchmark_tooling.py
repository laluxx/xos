"""Contracts for the reusable benchmark/performance tooling."""

from __future__ import annotations

import json
import tempfile
import unittest
from pathlib import Path

from src.tooling.benchmark import (
    BenchmarkResult,
    BenchmarkSample,
    BenchmarkSpec,
    compare_results,
    load_report,
    make_report,
    run_benchmark,
    summarize,
    write_report,
)


class FakeSession:
    def __init__(self, samples: list[int]) -> None:
        self.samples = iter(samples)
        self.closed = False

    def run(self) -> BenchmarkSample:
        value = next(self.samples)
        return BenchmarkSample(value, metrics_ns={"reader": value // 2})

    def close(self) -> None:
        self.closed = True


class BenchmarkToolingTests(unittest.TestCase):
    def test_statistics_are_stable_and_include_p95(self):
        stats = summarize([10, 20, 30, 40, 50])
        self.assertEqual(stats.count, 5)
        self.assertEqual(stats.median_ns, 30)
        self.assertEqual(stats.mean_ns, 30)
        self.assertEqual(stats.min_ns, 10)
        self.assertEqual(stats.max_ns, 50)
        self.assertEqual(stats.p95_ns, 48)

    def test_warmups_are_discarded_and_phase_metrics_are_aggregated(self):
        session = FakeSession([999, 10, 20, 30])
        spec = BenchmarkSpec(
            "compiler/fake", "fake benchmark", ("compiler",), lambda _work: session
        )
        with tempfile.TemporaryDirectory() as td:
            result = run_benchmark(spec, repeat=3, warmup=1, workdir=Path(td))
        self.assertEqual(result.samples_ns, (10, 20, 30))
        self.assertEqual(result.stats.median_ns, 20)
        self.assertEqual(result.phase_totals_ns["reader"], 30)
        self.assertTrue(session.closed)

    def test_report_round_trip_and_regression_gate_use_medians(self):
        baseline_result = BenchmarkResult(
            name="compiler/fake",
            description="fake benchmark",
            tags=("compiler",),
            samples_ns=(100, 100, 100),
            stats=summarize([100, 100, 100]),
        )
        current_result = BenchmarkResult(
            name="compiler/fake",
            description="fake benchmark",
            tags=("compiler",),
            samples_ns=(110, 110, 110),
            stats=summarize([110, 110, 110]),
        )
        report = make_report(
            [baseline_result], repeat=3, warmup=1,
            environment={"machine": "test"}, created_utc="2026-09-15T00:00:00Z",
        )
        with tempfile.TemporaryDirectory() as td:
            path = Path(td) / "baseline.json"
            write_report(path, report)
            loaded = load_report(path)
            self.assertEqual(json.loads(path.read_text())["version"], 1)
        comparisons = compare_results([current_result], loaded, fail_over_percent=5.0)
        self.assertEqual(len(comparisons), 1)
        self.assertAlmostEqual(comparisons[0].change_percent or 0.0, 10.0)
        self.assertTrue(comparisons[0].regression)


if __name__ == "__main__":
    unittest.main()
