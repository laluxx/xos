#!/usr/bin/env python3

import os
import queue
import re
import shutil
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from contextlib import contextmanager
from dataclasses import dataclass
from pathlib import Path
from typing import Iterator

from .monad_binary import resolve_monad_binary
from .core_inventory import audit_core_sources
from .core_manifest import EXPECTED_REJECTIONS
from src.tooling.console import Console, color_enabled, format_duration_ns

ROOT = Path(__file__).resolve().parents[2]
CORE_ROOT = ROOT / os.environ.get("MONAD_CORE_ROOT", "core")
MONAD = resolve_monad_binary()
UI = Console(color=color_enabled("always"), project="monad")
TRACKED_FILES: set[Path] | None = None
MONAD_ERROR_DIAGNOSTIC = re.compile(
    r"(?:^|:\s)(?:internal compiler error|error|fatal)\[MON-\d{5}\]:"
)


@dataclass
class CoreTestWorkspace:
    home: Path
    core: Path
    test_sources: Path
    stripped_sources: Path
    env: dict[str, str]


@dataclass
class ModuleResult:
    path: Path
    passed: bool
    elapsed_ns: int
    output: str
    assertions: int


def discover_modules() -> list[Path]:
    modules = [
        path
        for path in sorted(CORE_ROOT.rglob("*.mon"))
        if path.is_file()
        if not any(part.startswith(".") for part in path.relative_to(CORE_ROOT).parts)
    ]
    selected = os.environ.get("MONAD_CORE_TEST_FILTER")
    return [path for path in modules if selected in str(path)] if selected else modules


def count_assertions(path: Path) -> int:
    count = 0
    in_tests = False
    test_indent = 0
    for line in path.read_text(encoding="utf-8").splitlines():
        stripped = line.lstrip()
        indent = len(line) - len(stripped)
        if not in_tests and parse_tests_heading(stripped):
            in_tests = True
            test_indent = indent
            continue
        if in_tests and stripped and indent <= test_indent and not stripped.startswith(";;"):
            in_tests = False
        if in_tests and re.match(r"^\(?assert-eq(?:\s|\(|$)", stripped):
            count += 1
    return count


@contextmanager
def test_workspace() -> Iterator[CoreTestWorkspace]:
    keep_home = bool(os.environ.get("MONAD_KEEP_CORE_TEST_HOME"))
    home_context = (
        None if keep_home else tempfile.TemporaryDirectory(prefix="monadc-core-home-")
    )
    home = Path(
        home_context.name
        if home_context
        else tempfile.mkdtemp(prefix="monadc-core-home-")
    )
    try:
        core = home / "core"
        test_sources = home / "test-sources"
        stripped_sources = home / "stripped-sources"
        materialize_core_tree(core)
        env = os.environ.copy()
        env["MONAD_CORE"] = str(core)
        env["HOME"] = str(home)
        env.pop("MONAD_CORE_CACHE", None)
        yield CoreTestWorkspace(home, core, test_sources, stripped_sources, env)
    finally:
        if home_context:
            home_context.cleanup()
        else:
            print(f"preserved core test home: {home}")


def run_module(path: Path, workspace: CoreTestWorkspace | None = None) -> ModuleResult:
    if workspace is None:
        with test_workspace() as temporary_workspace:
            return run_module(path, temporary_workspace)

    rel = path.relative_to(CORE_ROOT)
    test_file = workspace.core / rel
    test_source = workspace.test_sources / rel
    stripped_source = workspace.stripped_sources / rel
    stripped_source.parent.mkdir(parents=True, exist_ok=True)
    if not test_source.exists():
        test_source.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, test_source)
    before = artifact_snapshot(test_file)
    start = time.perf_counter_ns()
    os.replace(test_file, stripped_source)
    try:
        shutil.copyfile(test_source, test_file)
        result = subprocess.run(
            [str(MONAD), "test", str(test_file)],
            # Keep compiler outputs and linker state inside the shared
            # per-suite workspace, never beside checkout sources.
            cwd=workspace.home,
            env=workspace.env,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            check=False,
        )
    finally:
        if test_file.exists():
            test_file.unlink()
        os.replace(stripped_source, test_file)
    elapsed_ns = time.perf_counter_ns() - start
    cleanup_artifacts(test_file, before)
    passed = result.returncode == 0
    output = result.stdout
    expected_rejection = EXPECTED_REJECTIONS.get(rel.as_posix())
    if expected_rejection is not None:
        # Only the first compiler error establishes the rejection. Otherwise
        # an import failure or recovery cascade could masquerade as success.
        diagnostic = next(
            (line for line in strip_ansi(output).splitlines()
             if MONAD_ERROR_DIAGNOSTIC.search(line)),
            "",
        )
        location = re.match(r"^(.*?):\d+:\d+:\s", diagnostic)
        in_fixture = location is not None and Path(location.group(1)) == test_file
        passed = (
            result.returncode > 0
            and in_fixture
            and re.search(expected_rejection, diagnostic) is not None
        )
        if not passed:
            output += (
                "\nExpected a semantic rejection in "
                f"{rel.as_posix()} matching {expected_rejection!r}; "
                "successful compilation, crashes, parser failures, and "
                "dependency failures do not satisfy this contract.\n"
            )
    elif passed:
        update_test_cookies(test_file)
    return ModuleResult(path, passed, elapsed_ns, output, count_assertions(path))


def run_modules(
    modules: list[Path],
    jobs: int,
    name_width: int,
) -> list[ModuleResult]:
    if not modules:
        return []

    worker_count = min(max(1, jobs), len(modules))
    results: list[ModuleResult | None] = [None] * len(modules)
    if worker_count == 1:
        with test_workspace() as workspace:
            for index, module in enumerate(modules):
                result = run_module(module, workspace)
                results[index] = result
                print_result(result, index + 1, len(modules), name_width)
    else:
        tracked_files()
        pending: queue.Queue[tuple[int, Path]] = queue.Queue()
        completed: queue.Queue[tuple[int, ModuleResult] | None] = queue.Queue()
        for index, module in enumerate(modules):
            pending.put((index, module))

        def worker() -> None:
            try:
                with test_workspace() as workspace:
                    while True:
                        try:
                            index, module = pending.get_nowait()
                        except queue.Empty:
                            break
                        result = run_module(module, workspace)
                        completed.put((index, result))
            finally:
                completed.put(None)

        with ThreadPoolExecutor(max_workers=worker_count) as executor:
            workers = [executor.submit(worker) for _ in range(worker_count)]
            workers_left = worker_count
            while workers_left:
                item = completed.get()
                if item is None:
                    workers_left -= 1
                    continue
                index, result = item
                results[index] = result
                print_result(result, index + 1, len(modules), name_width)
            for future in workers:
                future.result()

    return [result for result in results if result is not None]


def materialize_core_tree(destination: Path, active_test: Path | None = None) -> None:
    module_paths = tuple(CORE_ROOT.rglob("*.mon"))
    generated_artifacts = {
        artifact
        for module in module_paths
        for artifact in artifact_candidates(module)
    }
    for source in sorted(CORE_ROOT.rglob("*")):
        rel = source.relative_to(CORE_ROOT)
        if any(part.startswith(".") for part in rel.parts):
            continue
        if source.is_file() and source in generated_artifacts:
            continue
        target = destination / rel
        if source.is_dir():
            target.mkdir(parents=True, exist_ok=True)
            continue
        target.parent.mkdir(parents=True, exist_ok=True)
        if source.suffix == ".mon":
            include_tests = source.relative_to(CORE_ROOT) == active_test
            text = (source.read_text(encoding="utf-8") if include_tests
                    else materialize_test_source(source, False))
            target.write_text(text, encoding="utf-8")
        else:
            shutil.copy2(source, target)


def materialize_test_source(path: Path, include_tests: bool = True) -> str:
    lines = path.read_text(encoding="utf-8").splitlines()
    out: list[str] = []
    assertions: list[str] = []
    in_tests = False
    test_indent = 0
    open_drawer: str | None = None
    open_drawer_line = 0

    for line_number, line in enumerate(lines, start=1):
        stripped = line.lstrip()
        indent = len(line) - len(stripped)
        if not in_tests and parse_tests_heading(stripped):
            assertions = []
            in_tests = True
            test_indent = indent
            open_drawer = None
            open_drawer_line = 0
            continue
        if in_tests:
            if stripped and indent <= test_indent and not stripped.startswith(";;"):
                if open_drawer is not None:
                    raise ValueError(
                        f"{path}:{open_drawer_line}: unclosed test drawer :{open_drawer}:"
                    )
                if include_tests:
                    out.append(format_tests_block(assertions))
                in_tests = False
            else:
                drawer = parse_test_drawer(stripped)
                if drawer:
                    if open_drawer is None:
                        open_drawer = drawer
                        open_drawer_line = line_number
                    elif open_drawer == drawer:
                        open_drawer = None
                        open_drawer_line = 0
                    else:
                        raise ValueError(
                            f"{path}:{line_number}: test drawer :{drawer}: cannot open before closing :{open_drawer}:"
                        )
                    continue
                converted = convert_test_line(stripped)
                if converted:
                    assertions.append(converted)
                continue
        out.append(line)

    if in_tests:
        if open_drawer is not None:
            raise ValueError(f"{path}:{open_drawer_line}: unclosed test drawer :{open_drawer}:")
        if include_tests:
            out.append(format_tests_block(assertions))
    return "\n".join(out) + "\n"


def parse_tests_heading(stripped: str) -> re.Match[str] | None:
    return re.fullmatch(r"tests(?:\s+\[\d*/\d*\])?", stripped)


def update_test_cookies(path: Path) -> bool:
    lines = path.read_text(encoding="utf-8").splitlines(keepends=True)
    changed = False
    out: list[str] = []
    index = 0

    while index < len(lines):
        line = lines[index]
        body = line[:-1] if line.endswith("\n") else line
        newline = "\n" if line.endswith("\n") else ""
        stripped = body.lstrip()
        indent = len(body) - len(stripped)
        match = re.fullmatch(r"tests\s+\[\d*/\d*\]", stripped)

        if not match:
            out.append(line)
            index += 1
            continue

        count = 0
        scan = index + 1
        while scan < len(lines):
            scan_body = lines[scan][:-1] if lines[scan].endswith("\n") else lines[scan]
            scan_stripped = scan_body.lstrip()
            scan_indent = len(scan_body) - len(scan_stripped)
            if scan_stripped and scan_indent <= indent and not scan_stripped.startswith(";;"):
                break
            if re.match(r"assert-eq(?:\s|\(|$)", scan_stripped):
                count += 1
            scan += 1

        replacement = f"{body[:indent]}tests [{count}/{count}]{newline}"
        out.append(replacement)
        changed = changed or replacement != line
        index += 1

    if changed:
        path.write_text("".join(out), encoding="utf-8")
    return changed


def format_tests_block(assertions: list[str]) -> str:
    if not assertions:
        return "(tests)"
    return f"(tests {' '.join(assertions)})"


def convert_test_line(stripped: str) -> str:
    if not stripped or stripped.startswith(";;"):
        return ""
    if stripped.startswith(":") and not re.match(r"::(?:\s|$)", stripped):
        return ""
    if not stripped.startswith("assert-eq "):
        return stripped
    value = stripped.removeprefix("assert-eq ").strip()
    if value.endswith(")"):
        value = value[:-1].rstrip()
    parts = split_top_level(value, 3)
    if len(parts) != 3:
        return f";; malformed core test: {stripped}"
    return f"(assert-eq {parts[0]} {parts[1]} {parts[2]})"


def parse_test_drawer(stripped: str) -> str:
    if not stripped or stripped.startswith(";;"):
        return ""
    # A continued type annotation is source code, not a drawer delimiter.
    if re.match(r"::(?:\s|$)", stripped):
        return ""
    match = re.fullmatch(r":([^:]+):", stripped)
    if match:
        return match.group(1)
    # A single-colon section label groups assertions without opening a drawer.
    if re.fullmatch(r":[A-Za-z][A-Za-z0-9_-]*", stripped):
        return ""
    if stripped.startswith(":"):
        raise ValueError(f"invalid test drawer marker: {stripped}")
    return ""


def split_top_level(value: str, limit: int) -> list[str]:
    parts: list[str] = []
    start = 0
    depth = 0
    in_string = False
    escape = False
    for index, char in enumerate(value):
        if in_string:
            if escape:
                escape = False
            elif char == "\\":
                escape = True
            elif char == "\"":
                in_string = False
            continue
        if char == "\"":
            in_string = True
            continue
        if char in "([{":
            depth += 1
            continue
        if char in ")]}":
            depth -= 1
            continue
        if char.isspace() and depth == 0:
            token = value[start:index].strip()
            if token:
                parts.append(token)
                if len(parts) == limit - 1:
                    rest = value[index:].strip()
                    if rest:
                        parts.append(rest)
                    return parts
            start = index + 1
    tail = value[start:].strip()
    if tail:
        parts.append(tail)
    return parts


def artifact_snapshot(path: Path) -> set[Path]:
    return {candidate for candidate in artifact_candidates(path) if candidate.exists()}


def artifact_candidates(path: Path) -> list[Path]:
    stem = path.with_suffix("")
    return [
        stem,
        Path(f"{stem}_test"),
        stem.with_suffix(".o"),
        Path(f"{stem}_test.o"),
        stem.with_suffix(".ll"),
        stem.with_suffix(".bc"),
        stem.with_suffix(".s"),
        stem.with_suffix(".json"),
    ]


def cleanup_artifacts(path: Path, before: set[Path]) -> None:
    for candidate in artifact_candidates(path):
        resolved = candidate.resolve()
        if (candidate.exists()
                and resolved not in before
                and resolved not in tracked_files()):
            if candidate.is_dir():
                shutil.rmtree(candidate)
            else:
                candidate.unlink()


def tracked_files() -> set[Path]:
    global TRACKED_FILES
    if TRACKED_FILES is None:
        result = subprocess.run(
            ["git", "ls-files", "core"],
            cwd=ROOT,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            check=False,
        )
        TRACKED_FILES = {
            (ROOT / line).resolve()
            for line in result.stdout.splitlines()
            if line.strip()
        }
    return TRACKED_FILES


def format_duration(elapsed_ns: int) -> str:
    return format_duration_ns(elapsed_ns)


def print_result(result: ModuleResult, index: int, total: int, name_width: int) -> None:
    name = str(result.path.relative_to(ROOT))
    duration = format_duration(result.elapsed_ns)
    checks = f"{result.assertions} assertion{'s' if result.assertions != 1 else ''}"
    marker_kind = "ok" if result.passed else "fail"
    marker_color = UI.theme.success if result.passed else UI.theme.error
    marker = UI.paint(marker_color, UI.mark(marker_kind))
    counter_width = max(2, len(str(total)))
    counter = UI.dim(f"{index:0{counter_width}d}/{total:0{counter_width}d}")
    available_name = max(24, UI.width() - 48)
    column_width = min(name_width, available_name)
    display_name = name if len(name) >= column_width else name.ljust(column_width)
    timing = UI.dim(duration.rjust(9))
    print(f"{UI.timestamp_prefix()}{marker} {counter}  {display_name}  {timing}  {UI.dim(checks)}", flush=True)
    if not result.passed:
        print_failure(result.output)


def print_failure(output: str) -> None:
    diagnostics = extract_diagnostics(output)
    print("   primary diagnostics:")
    for line in diagnostics:
        if looks_like_file_diagnostic(line):
            print(line)
        else:
            print(f"   {line}")
    tail = full_output_tail(output)
    if tail:
        print("   --- full output tail ---")
        for line in tail:
            print(f"   {line}")


def full_output_tail(output: str, limit: int = 120) -> list[str]:
    clean = strip_ansi(output)
    lines = [line.rstrip() for line in clean.splitlines()]
    lines = [line for line in lines if line.strip()]
    return lines[-limit:]


def looks_like_file_diagnostic(line: str) -> bool:
    return bool(re.match(r"^(?:/|\.?[^:\s]+/)[^:\n]+:\d+:\d+:\s", line))


def extract_diagnostics(output: str) -> list[str]:
    clean = strip_ansi(output)
    lines = clean.rstrip().splitlines()
    diagnostics: list[str] = []
    seen: set[str] = set()

    for index, line in enumerate(lines):
        if is_primary_diagnostic(line):
            block = collect_diagnostic_block(lines, index)
            for item in block:
                if item not in seen:
                    diagnostics.append(item)
                    seen.add(item)
            if len(diagnostics) >= 12:
                break

    if not diagnostics:
        for line in reversed(lines):
            stripped = line.strip()
            if stripped and not is_trace_line(stripped):
                diagnostics.append(stripped)
                break

    return diagnostics[:14] or ["module failed without diagnostic output"]


def is_primary_diagnostic(line: str) -> bool:
    stripped = line.strip()
    return (
        MONAD_ERROR_DIAGNOSTIC.search(stripped) is not None
        or " error:" in stripped
        or stripped.startswith("error:")
        or "Type inference failed" in stripped
        or "Dependent Type Error" in stripped
        or stripped == "test build failed"
        or stripped.startswith("[error]")
    )


def collect_diagnostic_block(lines: list[str], start: int) -> list[str]:
    block: list[str] = []
    for line in lines[start:start + 8]:
        stripped = line.strip()
        if not stripped:
            if block:
                break
            continue
        if is_trace_line(stripped) and block:
            break
        block.append(stripped)
        if stripped == "test build failed":
            break
    return block


def is_trace_line(line: str) -> bool:
    prefixes = (
        "│", "├", "└", "DEBUG ", "DEFINED ", "=== ", "[dep]",
        "wrote object:", "module:",
    )
    return line.startswith(prefixes)


def strip_ansi(value: str) -> str:
    return re.sub(r"\x1b\[[0-9;]*m", "", value)


def main() -> int:
    discovered = discover_modules()
    all_roles, source_errors = audit_core_sources(CORE_ROOT)
    modules = discovered
    assertion_target = sum(count_assertions(module) for module in modules)
    name_width = max((len(str(module.relative_to(ROOT))) for module in modules), default=0)

    UI.header("core-test", "exhaustive Core module compilation and source-role verification")
    UI.section("Selection")
    UI.row("source files", str(sum(all_roles.values())))
    UI.row("native modules", str(all_roles["native"]))
    UI.row("non-native sources", str(all_roles["non-native"]))
    UI.row("fixture sources", str(all_roles["fixture"]))
    UI.row("expected-negative specs", str(all_roles["expected-negative"]))
    UI.row("selected modules", str(len(modules)))
    UI.row("assertions", str(assertion_target))
    selected = os.environ.get("MONAD_CORE_TEST_FILTER")
    if selected:
        UI.row("filter", selected)

    if source_errors:
        UI.section("Source inventory failures")
        for error in source_errors:
            UI.fail(error)
        return 1

    if not selected:
        UI.section("Dependent kernel contracts")
        contract = subprocess.run(
            [
                sys.executable, "-B", "-m",
                "src.testing.contracts.test_dependent_kernel", "-v",
            ],
            cwd=ROOT,
            env=os.environ.copy(),
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            check=False,
        )
        print(contract.stdout, end="")
        if contract.returncode:
            UI.fail("dependent kernel/opaque-function contract failed")
            return contract.returncode

    started = time.perf_counter_ns()
    UI.section("Modules and semantic rejection contracts")
    jobs = max(1, int(os.environ.get("MONAD_CORE_TEST_JOBS", "1")))
    results = run_modules(modules, jobs, name_width)
    elapsed_ns = time.perf_counter_ns() - started

    failures = [result for result in results if not result.passed]
    passed = len(results) - len(failures)
    assertion_total = sum(result.assertions for result in results)
    durations = sorted(result.elapsed_ns for result in results)
    mean_ns = sum(durations) // len(durations) if durations else 0
    p95_index = min(len(durations) - 1, max(0, (95 * len(durations) + 99) // 100 - 1)) if durations else 0
    p95_ns = durations[p95_index] if durations else 0
    slowest = max(results, key=lambda result: result.elapsed_ns, default=None)

    UI.section("Summary")
    UI.row("modules", str(len(results)))
    UI.row("assertions", str(assertion_total))
    passed_mark = UI.paint(UI.theme.success, UI.mark("ok")) if passed else UI.dim(UI.glyph("·", "-"))
    UI.row("passed", str(passed), passed_mark)
    failed_mark = UI.paint(UI.theme.error, UI.mark("fail")) if failures else UI.dim(UI.glyph("·", "-"))
    UI.row("failed", str(len(failures)), failed_mark)
    UI.row("wall", format_duration(elapsed_ns))
    UI.row("mean/module", format_duration(mean_ns))
    UI.row("p95/module", format_duration(p95_ns))
    if slowest is not None:
        UI.row("slowest", f"{slowest.path.relative_to(ROOT)} · {format_duration(slowest.elapsed_ns)}")

    if failures:
        UI.fail(
            f"{len(failures)} core module{'s' if len(failures) != 1 else ''} failed "
            f"· {passed}/{len(results)} passed · {format_duration(elapsed_ns)}"
        )
        return 1
    module_word = "module" if len(results) == 1 else "modules"
    assertion_word = "assertion" if assertion_total == 1 else "assertions"
    UI.ok(
        f"core green · {len(results)} {module_word} · {assertion_total} {assertion_word} "
        f"· {format_duration(elapsed_ns)}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
