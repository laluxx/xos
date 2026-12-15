#!/usr/bin/env python3
"""Monad compiler benchmark catalogue and command-line frontend."""

from __future__ import annotations

import argparse
import concurrent.futures
import hashlib
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import time
from dataclasses import dataclass
from pathlib import Path
from typing import Callable, Sequence, TextIO

from src.tooling.benchmark import (
    BenchmarkComparison,
    BenchmarkError,
    BenchmarkSample,
    BenchmarkSpec,
    compare_results,
    load_report,
    make_report,
    run_benchmark,
    write_report,
)
from src.tooling.console import Console, color_enabled


ROOT = Path(__file__).resolve().parents[2]
BENCH_ROOT = ROOT / "build" / "bench"
BASELINE_ROOT = BENCH_ROOT / "baselines"
UI = Console(color=color_enabled("always"), project="monad")
TIMING_RE = re.compile(r"^\[timing\]\t([^\t]+)\t([^\t]+)\t([0-9]+)$")


@dataclass(frozen=True)
class BackendMatrixSpec:
    """One implementation slot in the language backend comparison."""

    name: str
    description: str
    checks: tuple[str, ...]
    available: bool = True


@dataclass(frozen=True)
class BackendMatrixResult:
    """A correctness-gated result for one backend, including planned slots."""

    name: str
    status: str
    checks: tuple[bool | None, ...]
    elapsed_ns: int | None
    detail: str = ""


BACKEND_MATRIX_CHECKS = ("compile", "run", "match")
REPL_MATRIX_CHECKS = ("start", "evaluate", "value", "diagnostics", "stable")
MATRIX_REPL_CODE = (
    'import Data.List\n'
    '(show (chunks-of 3 (list "a" "b" "c" "d" "e")))'
)
MATRIX_EXPECTED_OUTPUT = '("a" "b" "c" "d" "e")'


def extract_repl_value(output: str) -> str:
    """Return the last value line, excluding REPL import acknowledgements."""
    lines = [
        line.strip()
        for line in output.splitlines()
        if line.strip() and not line.lstrip().startswith("Imported ")
    ]
    return lines[-1] if lines else ""


def backend_matrix_specs() -> tuple[BackendMatrixSpec, ...]:
    """Return the stable matrix order used by both the UI and JSON reports.

    Bytecode and the native emitter are deliberately represented as explicit
    unavailable slots until their lowering/code-generation contracts exist.
    A benchmark must never turn a missing backend into a misleading pass.
    """
    return (
        BackendMatrixSpec("llvm", "Current LLVM backend", BACKEND_MATRIX_CHECKS),
        BackendMatrixSpec("llvm-opt", "LLVM backend with -O2", BACKEND_MATRIX_CHECKS),
        BackendMatrixSpec(
            "bytecode", "Bytecode VM/source backend probe", BACKEND_MATRIX_CHECKS
        ),
        BackendMatrixSpec(
            "x86", "Future direct x86 emitter", BACKEND_MATRIX_CHECKS, available=False
        ),
    )


def repl_matrix_spec() -> BackendMatrixSpec:
    return BackendMatrixSpec("repl", "One-shot REPL evaluator", REPL_MATRIX_CHECKS)


def run_parallel_matrix(
    specs: Sequence[BackendMatrixSpec],
    runner: Callable[[BackendMatrixSpec], BackendMatrixResult],
    *,
    max_workers: int | None = None,
) -> list[BackendMatrixResult]:
    """Run backend cases concurrently while returning deterministic ordering."""
    if not specs:
        return []
    workers = max_workers or min(len(specs), max(1, os.cpu_count() or 1))
    workers = max(1, min(workers, len(specs)))
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
        futures = [pool.submit(runner, spec) for spec in specs]
        return [future.result() for future in futures]


def _matrix_check(value: bool, label: str, console: Console) -> str:
    mark = console.paint(
        console.theme.success if value else console.theme.error,
        console.mark("ok" if value else "fail"),
    )
    return f"{label} {mark}"


def render_backend_matrix(
    results: Sequence[BackendMatrixResult],
    *,
    stream: TextIO | None = None,
    color: bool = True,
    glyphs: str | None = None,
) -> None:
    """Render an aligned, make-style backend matrix.

    The stream argument keeps this presentational contract testable without
    coupling tests to terminal dimensions or ANSI escape sequences.
    """
    stream = stream or sys.stdout
    console = Console(color=color, project="monad")
    if glyphs:
        console.glyph_style = glyphs
    spec_map = {
        spec.name: spec for spec in (*backend_matrix_specs(), repl_matrix_spec())
    }
    rows: list[tuple[str, str, str, str]] = []
    for result in results:
        spec = spec_map.get(result.name)
        labels = (
            spec.checks
            if spec
            else tuple(f"gate{i + 1}" for i in range(len(result.checks)))
        )
        gates = " · ".join(
            _matrix_check(value, label, console)
            if value is not None
            else f"{label} {console.glyph('·', '-')}"
            for label, value in zip(labels, result.checks)
        )
        if result.status == "ok":
            status = console.paint(console.theme.success, console.mark("ok"))
        elif result.status in {"planned", "blocked"}:
            status = console.paint(console.theme.warning, console.mark("warn"))
        else:
            status = console.paint(console.theme.error, console.mark("fail"))
        elapsed = format_duration(result.elapsed_ns) if result.elapsed_ns is not None else "—"
        rows.append((result.name, gates, elapsed, f"{status} {result.status}"))

    name_width = max(7, max((len(row[0]) for row in rows), default=7))
    heading = f"{'backend':<{name_width}}  {'gates':<58}  {'median':>10}  status"
    print("  " + console.strong(heading), file=stream)
    print(
        "  " + console.dim(console.rule(min(console.width() - 2, name_width + 82))),
        file=stream,
    )
    for name, gates, elapsed, status in rows:
        print(
            f"  {name:<{name_width}}  {gates:<58}  {elapsed:>10}  {status}",
            file=stream,
        )
        result = next(item for item in results if item.name == name)
        if result.detail:
            print(f"  {''.ljust(name_width)}  {console.dim(result.detail)}", file=stream)


def _matrix_source(path: Path) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists():
        path.write_text(
            "import Data.List\n"
            "module BackendMatrix []\n\n"
            '(show (chunks-of 3 (list "a" "b" "c" "d" "e")))\n',
            encoding="utf-8",
        )
    return path


def _isolate_core(path: Path) -> Path:
    """Give each concurrent backend its own writable Core artifact namespace."""
    if path.exists():
        shutil.rmtree(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    shutil.copytree(
        ROOT / "core",
        path,
        ignore=shutil.ignore_patterns(
            "*.o", "*.mqti", "*.mo", "*.mldstate", "*.msem"
        ),
    )
    return path


def _run_backend_case(
    spec: BackendMatrixSpec,
    *,
    binary: Path,
    source: Path,
    workdir: Path,
    repeat: int,
    warmup: int,
    expected: str,
    core: Path | None = None,
) -> BackendMatrixResult:
    if not spec.available:
        detail = (
            "AST-to-bytecode lowering is not wired into compile yet"
            if spec.name == "bytecode"
            else "direct native emitter is not implemented yet"
        )
        return BackendMatrixResult(
            spec.name, "planned", (None,) * len(spec.checks), None, detail
        )

    workdir.mkdir(parents=True, exist_ok=True)
    compile_flags = (
        []
        if spec.name == "llvm"
        else ["--emit-bytecode"]
        if spec.name == "bytecode"
        else ["-O2"]
    )
    samples: list[int] = []
    compile_ok = run_ok = output_match = True
    details: list[str] = []
    for iteration in range(warmup + repeat):
        output = workdir / f"probe-{iteration:03d}"
        command = [str(binary), str(source), "-q", *compile_flags, "-o", str(output)]
        started = time.perf_counter_ns()
        compiled = subprocess.run(
            command,
            cwd=str(ROOT),
            env=benchmark_env(workdir / "home", workdir / "cache", core=core),
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            check=False,
        )
        diagnostic = (
            compiled.stdout.decode("utf-8", errors="replace")
            + compiled.stderr.decode("utf-8", errors="replace")
        )
        if spec.name == "bytecode" and "AST-to-bytecode lowering is not wired" in diagnostic:
            return BackendMatrixResult(
                spec.name,
                "blocked",
                (False, None, None),
                None,
                "VM substrate is present, but Monad AST-to-bytecode lowering is not wired",
            )
        if compiled.returncode != 0 or not output.is_file():
            compile_ok = False
            details.append(
                compiled.stderr.decode("utf-8", errors="replace").strip()[-240:]
            )
            continue
        executed = subprocess.run(
            [str(output)],
            cwd=str(ROOT),
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            check=False,
        )
        elapsed = time.perf_counter_ns() - started
        if iteration >= warmup:
            samples.append(elapsed)
        run_ok &= executed.returncode == 0
        actual = executed.stdout.decode("utf-8", errors="replace").strip()
        output_match &= actual == expected
        if executed.returncode != 0:
            details.append(
                executed.stderr.decode("utf-8", errors="replace").strip()[-240:]
            )
    status = "ok" if compile_ok and run_ok and output_match else "fail"
    checks = (
        (False, None, None)
        if not compile_ok
        else (True, run_ok, output_match if run_ok else None)
    )
    elapsed_ns = sorted(samples)[len(samples) // 2] if samples else None
    return BackendMatrixResult(
        spec.name, status, checks, elapsed_ns, "; ".join(filter(None, details))
    )


def _run_repl_case(
    *,
    binary: Path,
    workdir: Path,
    repeat: int,
    warmup: int,
    expected: str,
    core: Path | None = None,
) -> BackendMatrixResult:
    spec = repl_matrix_spec()
    samples: list[int] = []
    outputs: list[str] = []
    details: list[str] = []
    starts = evaluates = values = diagnostics = True
    for iteration in range(warmup + repeat):
        started = time.perf_counter_ns()
        proc = subprocess.run(
            [str(binary), "eval", MATRIX_REPL_CODE],
            cwd=str(ROOT),
            env=benchmark_env(workdir / "home", workdir / "cache", core=core),
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            check=False,
        )
        elapsed = time.perf_counter_ns() - started
        stdout = proc.stdout.decode("utf-8", errors="replace")
        stderr = proc.stderr.decode("utf-8", errors="replace")
        starts &= proc.returncode == 0
        value = extract_repl_value(stdout)
        evaluates &= bool(value)
        values &= value == expected
        diagnostics &= proc.returncode == 0 and "error" not in stderr.lower()
        if proc.returncode != 0:
            detail = f"exit status {proc.returncode}"
            if stderr.strip():
                detail += f": {stderr.strip()[-240:]}"
            details.append(detail)
        if iteration >= warmup:
            samples.append(elapsed)
            outputs.append(value)
    stable = bool(outputs) and len(set(outputs)) == 1
    checks = (starts, evaluates, values, diagnostics, stable)
    status = "ok" if all(checks) else "fail"
    elapsed_ns = sorted(samples)[len(samples) // 2] if samples else None
    return BackendMatrixResult(spec.name, status, checks, elapsed_ns, "; ".join(details))


def run_backend_matrix(
    *,
    binary: Path,
    source: Path,
    repeat: int,
    warmup: int,
    workdir: Path,
    expected: str = MATRIX_EXPECTED_OUTPUT,
    workers: int | None = None,
) -> list[BackendMatrixResult]:
    """Run LLVM/REPL cases in parallel and report planned backend slots."""
    available = [spec for spec in backend_matrix_specs() if spec.available]
    all_specs = [*backend_matrix_specs(), repl_matrix_spec()]
    executable_specs = [*available, repl_matrix_spec()]
    core_roots = {
        spec.name: _isolate_core(workdir / spec.name / "core")
        for spec in executable_specs
    }

    def runner(spec: BackendMatrixSpec) -> BackendMatrixResult:
        if spec.name == "repl":
            return _run_repl_case(
                binary=binary,
                workdir=workdir / spec.name,
                repeat=repeat,
                warmup=warmup,
                expected=expected,
                core=core_roots[spec.name],
            )
        return _run_backend_case(
            spec,
            binary=binary,
            source=source,
            workdir=workdir / spec.name,
            repeat=repeat,
            warmup=warmup,
            expected=expected,
            core=core_roots[spec.name],
        )

    results = run_parallel_matrix(
        [*available, repl_matrix_spec()], runner, max_workers=workers
    )
    by_name = {result.name: result for result in results}
    # Planned slots are inserted in the documented order without executing
    # them, so a future backend can become available without changing reports.
    return [
        by_name.get(
            spec.name,
            BackendMatrixResult(
                spec.name,
                "planned",
                (None,) * len(spec.checks),
                None,
                "backend slot is reserved but unavailable",
            ),
        )
        for spec in all_specs
    ]


def format_duration(elapsed_ns: int) -> str:
    if elapsed_ns < 1_000:
        return f"{elapsed_ns}ns"
    if elapsed_ns < 1_000_000:
        return f"{elapsed_ns / 1_000:.1f}us"
    if elapsed_ns < 1_000_000_000:
        return f"{elapsed_ns / 1_000_000:.2f}ms"
    return f"{elapsed_ns / 1_000_000_000:.3f}s"


def parse_timings(output: str) -> dict[str, int]:
    totals: dict[str, int] = {}
    for raw in output.splitlines():
        match = TIMING_RE.match(raw.strip())
        if not match:
            continue
        _module, phase, elapsed = match.groups()
        totals[phase] = totals.get(phase, 0) + int(elapsed)
    return totals


def clean_timing_lines(output: str) -> str:
    return "\n".join(line for line in output.splitlines() if not TIMING_RE.match(line.strip()))


def benchmark_env(
    home: Path, cache: Path, *, core: Path | None = None
) -> dict[str, str]:
    home.mkdir(parents=True, exist_ok=True)
    cache.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env["HOME"] = str(home)
    env["MONAD_CORE"] = str(core or (ROOT / "core"))
    env["MONAD_CORE_CACHE"] = str(cache)
    env["LC_ALL"] = "C"
    return env


@dataclass
class CompileSession:
    binary: Path
    source: Path
    workdir: Path
    cold: bool
    phases: bool
    index: int = 0

    def run(self) -> BenchmarkSample:
        self.index += 1
        run_dir = self.workdir / f"run-{self.index:04d}"
        if run_dir.exists():
            shutil.rmtree(run_dir)
        run_dir.mkdir(parents=True)
        if self.cold:
            state = run_dir / "state"
        else:
            state = self.workdir / "state"
        output = run_dir / ("probe.exe" if os.name == "nt" else "probe")
        env = benchmark_env(state / "home", state / "core-cache")
        command = [str(self.binary), str(self.source), "-q", "-o", str(output)]
        if self.phases:
            command.append("--timings")
        started = time.perf_counter_ns()
        proc = subprocess.run(
            command,
            cwd=str(ROOT),
            env=env,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            check=False,
        )
        elapsed_ns = time.perf_counter_ns() - started
        text = proc.stdout.decode("utf-8", errors="replace")
        return BenchmarkSample(
            elapsed_ns=elapsed_ns,
            returncode=proc.returncode,
            output=clean_timing_lines(text),
            metrics_ns=parse_timings(text),
        )

    def close(self) -> None:
        return None


@dataclass
class BatchCompileSession:
    binary: Path
    source: Path
    workdir: Path
    phases: bool

    def __post_init__(self) -> None:
        self.index = 0
        state = self.workdir / "state"
        self.home = state / "home"
        env = benchmark_env(self.home, state / "core-cache")
        command = [str(self.binary), "batch", "-q"]
        if self.phases:
            command.append("--timings")
        self.process = subprocess.Popen(
            command,
            cwd=str(ROOT),
            env=env,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            bufsize=1,
        )

    def run(self) -> BenchmarkSample:
        self.index += 1
        run_dir = self.workdir / f"run-{self.index:04d}"
        if run_dir.exists():
            shutil.rmtree(run_dir)
        run_dir.mkdir(parents=True)
        output = run_dir / ("probe.exe" if os.name == "nt" else "probe")
        captured: list[str] = []
        status = 1
        started = time.perf_counter_ns()
        try:
            assert self.process.stdin is not None
            assert self.process.stdout is not None
            self.process.stdin.write(f"{self.source}\t{output}\t{self.home}\n")
            self.process.stdin.flush()
            ok = f"BATCH OK {output}"
            fail = f"BATCH FAIL {output}"
            while True:
                line = self.process.stdout.readline()
                if line == "":
                    break
                marker = line.rstrip("\r\n")
                if marker == ok:
                    status = 0
                    break
                if marker == fail:
                    status = 1
                    break
                captured.append(line)
        except (BrokenPipeError, OSError) as exc:
            captured.append(f"batch compiler transport failed: {exc}\n")
        elapsed_ns = time.perf_counter_ns() - started
        text = "".join(captured)
        return BenchmarkSample(
            elapsed_ns=elapsed_ns,
            returncode=status,
            output=clean_timing_lines(text),
            metrics_ns=parse_timings(text),
        )

    def close(self) -> None:
        if self.process.poll() is None:
            try:
                if self.process.stdin is not None:
                    self.process.stdin.close()
                self.process.wait(timeout=5)
            except (BrokenPipeError, OSError, subprocess.TimeoutExpired):
                self.process.terminate()
                try:
                    self.process.wait(timeout=1)
                except subprocess.TimeoutExpired:
                    self.process.kill()
                    self.process.wait()
        if self.process.stdout is not None:
            self.process.stdout.close()


def _source(relative: str) -> Path:
    path = ROOT / relative
    if not path.is_file():
        raise BenchmarkError(f"benchmark source is missing: {relative}")
    return path


def compile_spec(
    name: str,
    description: str,
    source: str,
    *,
    policy: str = "warm",
    tags: tuple[str, ...] = (),
    default: bool = False,
    binary: Path,
    phases: bool,
) -> BenchmarkSpec:
    source_path = _source(source)

    def factory(workdir: Path):
        if policy == "batch":
            return BatchCompileSession(binary, source_path, workdir, phases)
        return CompileSession(binary, source_path, workdir, policy == "cold", phases)

    return BenchmarkSpec(
        name=name,
        description=description,
        tags=("compiler", policy, *tags),
        session_factory=factory,
        default=default,
    )


def catalogue(binary: Path, *, phases: bool) -> list[BenchmarkSpec]:
    """Registered benchmark data; selection/reporting stays independent."""
    return [
        compile_spec(
            "compiler/cold/core",
            "Fresh process and fresh Core cache compiling a representative Core-heavy fixture.",
            "tests/core/core_data_list_algorithms.mon",
            policy="cold", tags=("core",), default=True, binary=binary, phases=phases,
        ),
        compile_spec(
            "compiler/warm/core",
            "Fresh process with a reused Core cache compiling the same Core-heavy fixture.",
            "tests/core/core_data_list_algorithms.mon",
            policy="warm", tags=("core",), default=True, binary=binary, phases=phases,
        ),
        compile_spec(
            "compiler/batch/core",
            "Persistent compiler worker compiling the same Core-heavy fixture.",
            "tests/core/core_data_list_algorithms.mon",
            policy="batch", tags=("core",), default=True, binary=binary, phases=phases,
        ),
        compile_spec(
            "workload/reader",
            "Reader-syntax-heavy compile workload with a warm Core cache.",
            "tests/reader/syntax/reader_syntax_dynamic_capacity.mon",
            policy="warm", tags=("workload", "reader"), binary=binary, phases=phases,
        ),
        compile_spec(
            "workload/inference",
            "Polymorphic recursive inference workload with a warm Core cache.",
            "tests/type-system/polymorphic_recursive_filter.mon",
            policy="warm", tags=("workload", "inference"), binary=binary, phases=phases,
        ),
        compile_spec(
            "workload/qtt",
            "QTT ownership/elaboration compile workload with a warm Core cache.",
            "tests/inbox/qtt_projected_mutation.mon",
            policy="warm", tags=("workload", "qtt"), binary=binary, phases=phases,
        ),
        compile_spec(
            "workload/codegen",
            "Recursive collection/pattern code-generation workload with a warm Core cache.",
            "tests/inbox/recursive_collection_match.mon",
            policy="warm", tags=("workload", "codegen"), binary=binary, phases=phases,
        ),
    ]


def select_specs(
    specs: Sequence[BenchmarkSpec], filters: Sequence[str], names: Sequence[str], *, all_cases: bool
) -> list[BenchmarkSpec]:
    selected = list(specs if (all_cases or filters or names) else [spec for spec in specs if spec.default])
    if filters:
        tokens = [token.lower() for token in filters]
        selected = [
            spec for spec in selected
            if all(token in spec.name.lower() or token in {tag.lower() for tag in spec.tags} for token in tokens)
        ]
    if names:
        try:
            patterns = [re.compile(pattern) for pattern in names]
        except re.error as exc:
            raise BenchmarkError(f"invalid --name regular expression: {exc}") from exc
        selected = [spec for spec in selected if any(pattern.search(spec.name) for pattern in patterns)]
    return selected


def baseline_path(value: str) -> Path:
    candidate = Path(value).expanduser()
    if candidate.is_absolute() or candidate.parent != Path(".") or candidate.suffix:
        return candidate if candidate.is_absolute() else ROOT / candidate
    if not re.fullmatch(r"[A-Za-z0-9_.-]+", value):
        raise BenchmarkError("baseline names may contain only letters, digits, '.', '_' and '-'")
    return BASELINE_ROOT / f"{value}.json"


def binary_sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def git_value(*args: str) -> str | None:
    proc = subprocess.run(
        ["git", *args], cwd=str(ROOT), text=True,
        stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, check=False,
    )
    value = proc.stdout.strip()
    return value if proc.returncode == 0 and value else None


def environment(binary: Path) -> dict[str, object]:
    return {
        "system": platform.system().lower(),
        "release": platform.release(),
        "machine": platform.machine(),
        "python": platform.python_version(),
        "cpu_count": os.cpu_count(),
        "binary": str(binary),
        "binary_sha256": binary_sha256(binary),
        "build_mode": os.environ.get("MONAD_BENCH_BUILD_MODE", "unknown"),
        "git_commit": git_value("rev-parse", "HEAD"),
        "git_dirty": bool(git_value("status", "--porcelain")),
    }


def print_catalogue(specs: Sequence[BenchmarkSpec]) -> None:
    UI.header("bench", "Registered compiler performance workloads")
    UI.section("Benchmarks")
    for spec in specs:
        marker = UI.paint(UI.theme.success, UI.mark("ok")) if spec.default else UI.dim(UI.glyph("·", "-"))
        UI.row(spec.name, spec.description, marker)
    print()
    UI.hint(
        "default-marked cases run with './make benchmark language'; "
        "use './make benchmark language --matrix' for the parallel backend/REPL matrix"
    )


def print_results(results, *, limit: int) -> None:
    UI.section("Results")
    ordered = sorted(results, key=lambda result: (-result.stats.median_ns, result.name))
    if limit > 0:
        ordered = ordered[:limit]
    name_width = min(max(len(result.name) for result in ordered), 34) if ordered else 20
    header = f"  {'benchmark':<{name_width}}  {'median':>10}  {'min':>10}  {'p95':>10}  {'stdev':>10}  {'runs':>4}"
    print(UI.strong(header))
    print(UI.dim("  " + UI.rule(min(UI.width() - 2, len(header) - 2))))
    for result in ordered:
        stats = result.stats
        print(
            f"  {result.name:<{name_width}}  {format_duration(stats.median_ns):>10}  "
            f"{format_duration(stats.min_ns):>10}  {format_duration(stats.p95_ns):>10}  "
            f"{format_duration(stats.stdev_ns):>10}  {stats.count:>4}"
        )


def print_phases(results) -> None:
    phase_totals: dict[str, int] = {}
    measured_samples = 0
    for result in results:
        measured_samples += result.stats.count
        if result.phase_totals_ns:
            UI.section(f"Compiler phases · {result.name}")
            for name, elapsed in sorted(
                result.phase_totals_ns.items(), key=lambda item: (-item[1], item[0])
            ):
                average = int(elapsed) // max(1, result.stats.count)
                UI.row(name, f"{format_duration(average)} average · inclusive")
        for name, elapsed in result.phase_totals_ns.items():
            phase_totals[name] = phase_totals.get(name, 0) + int(elapsed)
    if not phase_totals:
        UI.warn("the selected compiler produced no structured phase timings")
        return
    UI.section("Compiler phases · aggregate")
    for name, elapsed in sorted(phase_totals.items(), key=lambda item: (-item[1], item[0])):
        average = elapsed // max(1, measured_samples)
        UI.row(name, f"{format_duration(average)} average · inclusive · cross-workload")
    UI.hint("phase spans may nest; inclusive phase values are not additive")


def print_comparisons(comparisons: Sequence[BenchmarkComparison], *, threshold: float | None) -> None:
    UI.section("Baseline comparison")
    for row in comparisons:
        if row.baseline_ns is None or row.change_percent is None:
            UI.row(row.name, "new benchmark (no baseline)", UI.dim(UI.glyph("·", "-")))
            continue
        change = row.change_percent
        if row.regression:
            status = UI.paint(UI.theme.error, UI.mark("fail"))
        elif change < 0:
            status = UI.paint(UI.theme.success, UI.mark("ok"))
        else:
            status = UI.dim(UI.glyph("·", "-"))
        UI.row(
            row.name,
            f"{format_duration(row.baseline_ns)} -> {format_duration(row.current_ns)}  {change:+.2f}%",
            status,
        )
    if threshold is not None:
        UI.hint(f"regression gate: fail when median exceeds baseline by more than {threshold:g}%")


def run_backend_matrix_command(args: argparse.Namespace, binary: Path) -> int:
    """Run the parallel backend/repl matrix and publish a small JSON report."""
    if args.matrix_repeat <= 0:
        raise BenchmarkError("--matrix-repeat must be a positive integer")
    if args.matrix_warmup < 0:
        raise BenchmarkError("--matrix-warmup cannot be negative")
    if args.matrix_workers is not None and args.matrix_workers <= 0:
        raise BenchmarkError("--matrix-workers must be positive")

    BENCH_ROOT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="matrix-", dir=BENCH_ROOT) as temporary:
        workdir = Path(temporary)
        if args.matrix_source:
            source = Path(args.matrix_source).expanduser().resolve()
            if not source.is_file():
                raise BenchmarkError(f"matrix source does not exist: {source}")
            source_display = str(source)
        else:
            source = _matrix_source(workdir / "backend_matrix.mon")
            source_display = "<generated temporary workload>"
        results = run_backend_matrix(
            binary=binary,
            source=source,
            repeat=args.matrix_repeat,
            warmup=args.matrix_warmup,
            workdir=workdir,
            expected=args.matrix_expected,
            workers=args.matrix_workers,
        )

    UI.header(
        "backend matrix",
        "One workload, parallel backend runs, and correctness gates. "
        "Unavailable rows are visible but never reported as passes.",
    )
    UI.section("Selection")
    UI.row("source", source_display)
    UI.row("warmup", str(args.matrix_warmup))
    UI.row("repeat", str(args.matrix_repeat))
    UI.row("workers", str(args.matrix_workers or "auto"))
    print()
    render_backend_matrix(
        results,
        color=UI.color,
        glyphs=UI.glyph_style,
    )

    payload = {
        "version": 1,
        "source": source_display,
        "repeat": args.matrix_repeat,
        "warmup": args.matrix_warmup,
        "results": [
            {
                "backend": result.name,
                "status": result.status,
                "checks": list(result.checks),
                "elapsed_ns": result.elapsed_ns,
                "detail": result.detail,
            }
            for result in results
        ],
    }
    if args.matrix_json:
        target = Path(args.matrix_json).expanduser()
        if not target.is_absolute():
            target = ROOT / target
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
        print()
        UI.row("report", str(target), UI.paint(UI.theme.success, UI.mark("ok")))

    failures = [result for result in results if result.status == "fail"]
    print()
    if failures:
        UI.fail(f"backend matrix failed · {len(failures)} correctness case(s)")
        return 1
    UI.ok(
        f"backend matrix completed · {len(results)} rows · "
        f"{sum(result.status == 'ok' for result in results)} executable"
    )
    return 0


def parse_args(argv: Sequence[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(prog="./make benchmark language", description="Run Monad language compilation benchmarks.")
    parser.add_argument("filters", nargs="*", help="select by path/tag, e.g. compiler cold, workload reader")
    parser.add_argument("--name", action="append", default=[], metavar="REGEX", help="select benchmark names by regex; repeatable")
    parser.add_argument("--all", action="store_true", help="run the full registered benchmark catalogue")
    parser.add_argument("--list", action="store_true", help="list registered benchmarks without running them")
    parser.add_argument("--repeat", type=int, default=5, help="measured iterations per benchmark (default: 5)")
    parser.add_argument("--warmup", type=int, default=1, help="discarded warmup iterations per benchmark (default: 1)")
    parser.add_argument("--json", metavar="PATH", help="write the complete machine-readable report to PATH")
    parser.add_argument("--save", metavar="NAME|PATH", help="save this run as a named/path baseline")
    parser.add_argument("--compare", metavar="NAME|PATH", help="compare medians against a saved report")
    parser.add_argument("--fail-over", type=float, metavar="PERCENT", help="with --compare, fail on regressions larger than PERCENT")
    parser.add_argument("--phases", action="store_true", help="collect structured compiler phase timings")
    parser.add_argument("--limit", type=int, default=20, help="maximum result rows printed; 0 means unlimited")
    parser.add_argument(
        "--matrix", action="store_true",
        help="run LLVM/LLVM-optimized/bytecode/x86 and REPL backend matrix in parallel",
    )
    parser.add_argument("--matrix-source", metavar="PATH", help="source workload for --matrix")
    parser.add_argument("--matrix-expected", default=MATRIX_EXPECTED_OUTPUT, metavar="TEXT", help="expected stdout for --matrix (default: Core Data.List probe)")
    parser.add_argument("--matrix-repeat", type=int, default=3, help="measured matrix iterations (default: 3)")
    parser.add_argument("--matrix-warmup", type=int, default=1, help="discarded matrix warmups (default: 1)")
    parser.add_argument("--matrix-workers", type=int, metavar="N", help="parallel matrix workers (default: automatic)")
    parser.add_argument("--matrix-json", metavar="PATH", help="write the matrix report to PATH")
    parser.add_argument("--binary", default=os.environ.get("MONAD_BINARY"), metavar="PATH", help=argparse.SUPPRESS)
    parser.add_argument("--no-color", action="store_true", help="disable ANSI color")
    parser.add_argument("--glyphs", choices=("unicode", "ascii"), default=None, help="terminal glyph policy")
    return parser.parse_args(argv)


def main(argv: Sequence[str] | None = None) -> int:
    args = parse_args(sys.argv[1:] if argv is None else argv)
    if args.repeat <= 0:
        raise BenchmarkError("--repeat must be a positive integer")
    if args.warmup < 0:
        raise BenchmarkError("--warmup cannot be negative")
    if args.limit < 0:
        raise BenchmarkError("--limit cannot be negative")
    if args.fail_over is not None and args.fail_over < 0:
        raise BenchmarkError("--fail-over cannot be negative")
    if args.fail_over is not None and not args.compare:
        raise BenchmarkError("--fail-over requires --compare")
    if args.no_color:
        UI.color = False
    if args.glyphs:
        UI.glyph_style = args.glyphs

    if args.binary:
        binary = Path(args.binary).expanduser().resolve()
    elif args.list:
        binary = (ROOT / "build" / "bin" / ("monad.exe" if os.name == "nt" else "monad")).resolve()
    else:
        raise BenchmarkError("compiler binary is not set; run through './make bench' or pass --binary")

    if args.matrix:
        if not binary.is_file():
            raise BenchmarkError(f"compiler binary does not exist: {binary}")
        return run_backend_matrix_command(args, binary)

    specs = catalogue(binary, phases=args.phases)
    if args.list:
        print_catalogue(specs)
        return 0
    if not binary.is_file():
        raise BenchmarkError(f"compiler binary does not exist: {binary}")

    selected = select_specs(specs, args.filters, args.name, all_cases=args.all)
    if not selected:
        raise BenchmarkError("no benchmarks matched the current selection")

    UI.header("bench", "Repeatable compiler performance measurements with baseline regression detection")
    UI.section("Selection")
    UI.row("benchmarks", str(len(selected)))
    UI.row("warmup", str(args.warmup))
    UI.row("repeat", str(args.repeat))
    UI.row("binary", str(binary))
    UI.row("phases", "enabled" if args.phases else "disabled")
    print()

    results = []
    BENCH_ROOT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="run-", dir=BENCH_ROOT) as temporary:
        work_root = Path(temporary)
        for index, spec in enumerate(selected, 1):
            UI.step(f"[{index}/{len(selected)}] {spec.name}")
            safe = re.sub(r"[^A-Za-z0-9_.-]+", "_", spec.name)
            results.append(run_benchmark(spec, repeat=args.repeat, warmup=args.warmup, workdir=work_root / safe))

    report = make_report(
        results,
        repeat=args.repeat,
        warmup=args.warmup,
        environment=environment(binary),
        created_utc=time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
    )
    print()
    print_results(results, limit=args.limit)
    if args.phases:
        print()
        print_phases(results)

    comparisons: list[BenchmarkComparison] = []
    if args.compare:
        compare_path = baseline_path(args.compare)
        comparisons = compare_results(results, load_report(compare_path), fail_over_percent=args.fail_over)
        print()
        print_comparisons(comparisons, threshold=args.fail_over)
        UI.hint(f"baseline: {compare_path.relative_to(ROOT) if compare_path.is_relative_to(ROOT) else compare_path}")

    written: list[Path] = []
    if args.json:
        target = Path(args.json).expanduser()
        if not target.is_absolute():
            target = ROOT / target
        write_report(target, report)
        written.append(target)
    if args.save:
        target = baseline_path(args.save)
        write_report(target, report)
        written.append(target)
    if written:
        print()
        UI.section("Artifacts")
        for path in written:
            display = path.relative_to(ROOT) if path.is_relative_to(ROOT) else path
            UI.row("report", str(display), UI.paint(UI.theme.success, UI.mark("ok")))

    regressions = [row for row in comparisons if row.regression]
    print()
    if regressions:
        UI.fail(f"benchmark regression gate failed: {len(regressions)} benchmark(s) exceeded the threshold")
        return 1
    UI.ok(f"benchmarks completed · {len(results)} case(s)")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except BenchmarkError as exc:
        UI.fail(str(exc))
        raise SystemExit(2)
    except BrokenPipeError:
        raise SystemExit(0)
