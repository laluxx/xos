"""Reusable benchmark primitives for Monad tooling.

The module deliberately knows nothing about the Monad compiler.  A benchmark is
just a named session factory returning repeatable samples.  Project-specific
catalogues can therefore reuse the same statistics, JSON schema, baseline
comparison, and regression policy for compiler, runtime, or library workloads.
"""

from __future__ import annotations

import json
import math
import statistics
from dataclasses import asdict, dataclass, field
from pathlib import Path
from typing import Callable, Mapping, Protocol, Sequence


REPORT_VERSION = 1


@dataclass(frozen=True, slots=True)
class BenchmarkSample:
    elapsed_ns: int
    returncode: int = 0
    output: str = ""
    metrics_ns: Mapping[str, int] = field(default_factory=dict)


class BenchmarkSession(Protocol):
    def run(self) -> BenchmarkSample: ...

    def close(self) -> None: ...


SessionFactory = Callable[[Path], BenchmarkSession]


@dataclass(frozen=True, slots=True)
class BenchmarkSpec:
    name: str
    description: str
    tags: tuple[str, ...]
    session_factory: SessionFactory
    default: bool = False


@dataclass(frozen=True, slots=True)
class BenchmarkStats:
    count: int
    median_ns: int
    mean_ns: int
    min_ns: int
    max_ns: int
    p95_ns: int
    stdev_ns: int


@dataclass(frozen=True, slots=True)
class BenchmarkResult:
    name: str
    description: str
    tags: tuple[str, ...]
    samples_ns: tuple[int, ...]
    stats: BenchmarkStats
    phase_totals_ns: Mapping[str, int] = field(default_factory=dict)


@dataclass(frozen=True, slots=True)
class BenchmarkComparison:
    name: str
    baseline_ns: int | None
    current_ns: int
    change_percent: float | None
    regression: bool


class BenchmarkError(RuntimeError):
    pass


def percentile(values: Sequence[int], fraction: float) -> int:
    """Return a linearly interpolated percentile for a non-empty sequence."""
    if not values:
        raise ValueError("percentile requires at least one value")
    if not 0.0 <= fraction <= 1.0:
        raise ValueError("percentile fraction must be in [0, 1]")
    ordered = sorted(int(value) for value in values)
    if len(ordered) == 1:
        return ordered[0]
    position = (len(ordered) - 1) * fraction
    lower = math.floor(position)
    upper = math.ceil(position)
    if lower == upper:
        return ordered[lower]
    weight = position - lower
    return int(round(ordered[lower] * (1.0 - weight) + ordered[upper] * weight))


def summarize(samples_ns: Sequence[int]) -> BenchmarkStats:
    if not samples_ns:
        raise ValueError("benchmark requires at least one measured sample")
    values = [int(value) for value in samples_ns]
    return BenchmarkStats(
        count=len(values),
        median_ns=int(round(statistics.median(values))),
        mean_ns=int(round(statistics.fmean(values))),
        min_ns=min(values),
        max_ns=max(values),
        p95_ns=percentile(values, 0.95),
        stdev_ns=int(round(statistics.pstdev(values))) if len(values) > 1 else 0,
    )


def _merge_metrics(target: dict[str, int], metrics: Mapping[str, int]) -> None:
    for name, elapsed_ns in metrics.items():
        target[name] = target.get(name, 0) + int(elapsed_ns)


def run_benchmark(spec: BenchmarkSpec, *, repeat: int, warmup: int, workdir: Path) -> BenchmarkResult:
    if repeat <= 0:
        raise ValueError("repeat must be positive")
    if warmup < 0:
        raise ValueError("warmup cannot be negative")
    workdir.mkdir(parents=True, exist_ok=True)
    session = spec.session_factory(workdir)
    samples: list[int] = []
    phase_totals: dict[str, int] = {}
    try:
        for index in range(warmup + repeat):
            sample = session.run()
            if sample.returncode != 0:
                detail = sample.output.strip()
                suffix = f"\n{detail}" if detail else ""
                raise BenchmarkError(
                    f"benchmark {spec.name!r} failed with status {sample.returncode}{suffix}"
                )
            if index < warmup:
                continue
            samples.append(int(sample.elapsed_ns))
            _merge_metrics(phase_totals, sample.metrics_ns)
    finally:
        session.close()
    return BenchmarkResult(
        name=spec.name,
        description=spec.description,
        tags=spec.tags,
        samples_ns=tuple(samples),
        stats=summarize(samples),
        phase_totals_ns=dict(sorted(phase_totals.items())),
    )


def result_to_dict(result: BenchmarkResult) -> dict[str, object]:
    return {
        "name": result.name,
        "description": result.description,
        "tags": list(result.tags),
        "samples_ns": list(result.samples_ns),
        "stats": asdict(result.stats),
        "phase_totals_ns": dict(result.phase_totals_ns),
    }


def make_report(
    results: Sequence[BenchmarkResult],
    *,
    repeat: int,
    warmup: int,
    environment: Mapping[str, object],
    created_utc: str,
) -> dict[str, object]:
    return {
        "version": REPORT_VERSION,
        "created_utc": created_utc,
        "repeat": repeat,
        "warmup": warmup,
        "environment": dict(environment),
        "benchmarks": [result_to_dict(result) for result in results],
    }


def write_report(path: Path, report: Mapping[str, object]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def load_report(path: Path) -> dict[str, object]:
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except OSError as exc:
        raise BenchmarkError(f"cannot read benchmark report {path}: {exc}") from exc
    except json.JSONDecodeError as exc:
        raise BenchmarkError(f"invalid benchmark JSON in {path}: {exc}") from exc
    if not isinstance(data, dict) or data.get("version") != REPORT_VERSION:
        raise BenchmarkError(f"unsupported benchmark report in {path}")
    if not isinstance(data.get("benchmarks"), list):
        raise BenchmarkError(f"benchmark report {path} has no benchmark list")
    return data


def _report_medians(report: Mapping[str, object]) -> dict[str, int]:
    medians: dict[str, int] = {}
    rows = report.get("benchmarks", [])
    if not isinstance(rows, list):
        return medians
    for row in rows:
        if not isinstance(row, dict):
            continue
        name = row.get("name")
        stats = row.get("stats")
        if not isinstance(name, str) or not isinstance(stats, dict):
            continue
        median = stats.get("median_ns")
        if isinstance(median, (int, float)):
            medians[name] = int(median)
    return medians


def compare_results(
    results: Sequence[BenchmarkResult],
    baseline_report: Mapping[str, object],
    *,
    fail_over_percent: float | None = None,
) -> list[BenchmarkComparison]:
    baseline = _report_medians(baseline_report)
    comparisons: list[BenchmarkComparison] = []
    for result in results:
        current = result.stats.median_ns
        previous = baseline.get(result.name)
        if previous is None or previous <= 0:
            comparisons.append(BenchmarkComparison(result.name, previous, current, None, False))
            continue
        change = ((current - previous) / previous) * 100.0
        regression = fail_over_percent is not None and change > fail_over_percent
        comparisons.append(BenchmarkComparison(result.name, previous, current, change, regression))
    return comparisons
