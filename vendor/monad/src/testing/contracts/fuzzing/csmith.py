#!/usr/bin/env python3
"""Differentially fuzz host C compilers with reproducible Csmith programs."""

from __future__ import annotations

import argparse
from concurrent.futures import FIRST_COMPLETED, ThreadPoolExecutor, wait
from dataclasses import asdict, dataclass
from datetime import datetime, timezone
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import shlex
import shutil
import subprocess
import sys
import tempfile
import threading
import time

from src.tooling.console import Console, color_enabled, format_duration_ns

ROOT = Path(__file__).resolve().parents[4]
DEFAULT_ARTIFACT_ROOT = ROOT / "build" / "test" / "csmith"
DEFAULT_CACHE_ROOT = DEFAULT_ARTIFACT_ROOT / "cache"
OUTCOME_MODEL_VERSION = 2
RESERVED_CSMITH_OPTIONS = {"-s", "--seed", "-o", "--output", "-h", "--help", "-v", "--version"}
STANDALONE_CSMITH_OPTIONS = {
    "--delta-input",
    "--delta-monitor",
    "--delta-output",
    "--go-delta",
    "--no-delta-reduction",
    "--reduce",
}
CASE_OUTPUT_OPTIONS = {
    "--split-files-dir",
    "--struct-output",
    "--dump-default-probabilities",
    "--dump-random-probabilities",
}


class FuzzError(Exception):
    """A configuration or tool-discovery error that prevents a campaign."""


@dataclass(frozen=True)
class ProcessResult:
    command: list[str]
    returncode: int | None
    timed_out: bool
    launch_error: str | None
    elapsed_seconds: float

    @property
    def succeeded(self) -> bool:
        return self.returncode == 0 and not self.timed_out and self.launch_error is None


@dataclass(frozen=True)
class CaseResult:
    index: int
    seed: int
    status: str
    detail: str
    elapsed_seconds: float
    source_sha256: str | None
    artifact: str | None = None
    generated_sources: tuple[str, ...] = ()


@dataclass(frozen=True)
class Tool:
    command: list[str]
    version: str


def make_console() -> Console:
    mode = os.environ.get("MONAD_CLI_COLOR", "auto").strip().lower()
    color = mode == "always" if mode in {"always", "never"} else color_enabled("auto")
    glyphs = os.environ.get("MONAD_CLI_GLYPHS", "unicode").strip().lower()
    timestamps = os.environ.get("MONAD_TIMESTAMPS", "wall").strip().lower()
    return Console(color=color, project="make", glyph_style=glyphs, timestamp_mode=timestamps)


UI = make_console()
OUTPUT_LOCK = threading.Lock()


class ArtifactStore:
    """Create a unique campaign directory only when artifacts are requested."""

    def __init__(self, root: Path, *, keep: bool) -> None:
        self.root = root
        self.keep = keep
        self.path: Path | None = None
        self.lock = threading.Lock()
        if keep:
            self.ensure()

    def ensure(self) -> Path:
        with self.lock:
            if self.path is not None:
                return self.path
            stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
            base = f"run-{stamp}-{os.getpid()}"
            self.root.mkdir(parents=True, exist_ok=True)
            candidate = self.root / base
            suffix = 1
            while True:
                try:
                    candidate.mkdir()
                    break
                except FileExistsError:
                    candidate = self.root / f"{base}-{suffix}"
                    suffix += 1
            self.path = candidate
            return candidate


def positive_int(raw: str) -> int:
    try:
        value = int(raw)
    except ValueError as exc:
        raise argparse.ArgumentTypeError("must be an integer") from exc
    if value <= 0:
        raise argparse.ArgumentTypeError("must be greater than zero")
    return value


def nonnegative_int(raw: str) -> int:
    try:
        value = int(raw)
    except ValueError as exc:
        raise argparse.ArgumentTypeError("must be an integer") from exc
    if value < 0:
        raise argparse.ArgumentTypeError("must be zero or greater")
    return value


def positive_float(raw: str) -> float:
    try:
        value = float(raw)
    except ValueError as exc:
        raise argparse.ArgumentTypeError("must be a number") from exc
    if not math.isfinite(value) or value <= 0:
        raise argparse.ArgumentTypeError("must be a finite number greater than zero")
    return value


def default_jobs() -> int:
    try:
        return max(1, int(os.environ.get("MONAD_CSMITH_JOBS", "1")))
    except ValueError:
        return 1


def make_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description=(
            "Generate Csmith programs, compile and run them with two compilers, "
            "and compare exit status and stdout. This fuzzes the host toolchain, "
            "not Monad .mon source compilation."
        ),
        formatter_class=argparse.ArgumentDefaultsHelpFormatter,
    )
    parser.add_argument("--cases", type=positive_int, default=100, metavar="N", help="number of generated programs")
    parser.add_argument("--seed", type=nonnegative_int, default=1, metavar="N", help="first Csmith seed; cases use consecutive seeds")
    parser.add_argument("-j", "--jobs", type=positive_int, default=default_jobs(), metavar="N", help="maximum concurrent cases; defaults to ./make -j/--jobs")
    parser.add_argument("--timeout", type=positive_float, default=20.0, metavar="SECONDS", help="timeout for each generator, compile, and execution process")
    parser.add_argument("--compiler", default=os.environ.get("CC", "cc"), metavar="COMMAND", help="subject C compiler command (defaults to $CC, then cc)")
    parser.add_argument("--reference", default="clang", metavar="COMMAND", help="reference C compiler command")
    parser.add_argument("--compiler-arg", action="append", default=[], metavar="ARG", help="extra subject compiler argument; repeatable")
    parser.add_argument("--reference-arg", action="append", default=[], metavar="ARG", help="extra reference compiler argument; repeatable")
    parser.add_argument("--optimization", choices=("0", "1", "2", "3", "s", "fast"), default="2", metavar="LEVEL", help="optimization level applied to both compilers")
    parser.add_argument("--csmith", default="csmith", metavar="PATH", help="Csmith executable")
    parser.add_argument("--csmith-arg", action="append", default=[], metavar="ARG", help="pass any Csmith generator option; repeat (use --csmith-arg=--no-pointers for option values); seed/output remain campaign-controlled")
    parser.add_argument("--csmith-help", nargs="?", choices=("basic", "all"), const="basic", metavar="{basic,all}", help="show Csmith's installed help; 'all' includes advanced options, then exit")
    parser.add_argument("--csmith-include", type=Path, metavar="DIR", help="directory containing csmith.h; discovered automatically when omitted")
    parser.add_argument("--artifacts", type=Path, default=DEFAULT_ARTIFACT_ROOT, metavar="DIR", help="root for retained sources and logs")
    parser.add_argument("--keep", action="store_true", help="retain every case, including passing sources, logs, and binaries")
    parser.add_argument("--json", type=Path, metavar="PATH", help="write a machine-readable campaign report")
    parser.add_argument("--cache-dir", type=Path, default=DEFAULT_CACHE_ROOT, metavar="DIR", help="rolling report cache; compares with latest.json, then saves previous.json and latest.json")
    parser.add_argument("--baseline", type=Path, metavar="PATH", help="compare against this report instead of the rolling latest.json")
    parser.add_argument("--no-cache", action="store_true", help="disable rolling cache reads/writes (an explicit --baseline still compares)")
    parser.add_argument("--verbose", action="store_true", default=os.environ.get("MONAD_CSMITH_VERBOSE") == "1", help="show commands, phase results, and failed-process diagnostics")
    return parser


def resolve_command(raw: str, label: str) -> list[str]:
    try:
        parts = shlex.split(raw)
    except ValueError as exc:
        raise FuzzError(f"invalid {label} command: {exc}") from exc
    if not parts:
        raise FuzzError(f"{label} command is empty")
    executable = shutil.which(parts[0])
    if executable is None:
        raise FuzzError(f"{label} executable not found: {parts[0]!r}")
    return [str(Path(executable).resolve()), *parts[1:]]


def discover_csmith_include(csmith_executable: str) -> Path:
    roots: list[Path] = []
    csmith_home = os.environ.get("CSMITH_HOME")
    if csmith_home:
        roots.append(Path(csmith_home).expanduser() / "include")
    executable_path = Path(csmith_executable).resolve()
    roots.extend((executable_path.parent.parent / "include", Path("/usr/include"), Path("/usr/local/include")))
    if sys.platform == "darwin":
        roots.append(Path("/opt/homebrew/include"))

    seen: set[Path] = set()
    for root in roots:
        resolved = root.resolve()
        if resolved in seen:
            continue
        seen.add(resolved)
        candidates = [resolved / "csmith.h"]
        for pattern in ("csmith-*/csmith.h", "csmith*/csmith.h"):
            candidates.extend(sorted(resolved.glob(pattern)))
        for candidate in candidates:
            if candidate.is_file():
                return candidate.parent
    raise FuzzError(
        "could not locate csmith.h; install the Csmith development headers or pass --csmith-include DIR"
    )


def tool_version(command: list[str]) -> str:
    try:
        result = subprocess.run(
            [*command, "--version"],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            errors="replace",
            timeout=5,
            check=False,
        )
    except (OSError, subprocess.TimeoutExpired) as exc:
        return f"unavailable ({exc})"
    lines = [line.strip() for line in result.stdout.splitlines() if line.strip()]
    if lines:
        return lines[0]
    return f"version unavailable (exit {result.returncode})"


def directory_sha256(root: Path) -> str:
    digest = hashlib.sha256()
    files = sorted(
        path for path in root.rglob("*")
        if path.is_file() and path.suffix.lower() in {".h", ".inc"}
    )
    for path in files:
        digest.update(path.relative_to(root).as_posix().encode("utf-8"))
        digest.update(b"\0")
        digest.update(bytes.fromhex(sha256_file(path)))
    return digest.hexdigest()


def csmith_help(options: argparse.Namespace) -> int:
    command = resolve_command(options.csmith, "Csmith")
    version = tool_version(command)
    UI.header("Csmith options", f"{shlex.join(command)} · {version}")
    try:
        include_dir = (
            options.csmith_include.expanduser().resolve()
            if options.csmith_include is not None
            else discover_csmith_include(command[0])
        )
    except FuzzError:
        include_dir = None
    if include_dir is not None:
        UI.row("runtime headers", str(include_dir))
        if (include_dir / "csmith.h").is_file():
            UI.row("header SHA-256", directory_sha256(include_dir))

    requested = ("--help", "-hh") if options.csmith_help == "all" else ("--help",)
    for argument in requested:
        title = "Csmith basic options" if argument == "--help" else "Csmith advanced options"
        UI.section(title)
        try:
            result = subprocess.run(
                [*command, argument],
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
                errors="replace",
                timeout=10,
                check=False,
            )
        except (OSError, subprocess.TimeoutExpired) as exc:
            UI.fail(f"could not read Csmith help ({argument}): {exc}")
            return 2
        if result.stdout:
            print(result.stdout, end="" if result.stdout.endswith("\n") else "\n")
        if result.returncode != 0:
            UI.fail(f"Csmith help command {argument!r} exited with status {result.returncode}")
            return 2
    return 0


def has_csmith_option(arguments: list[str], option: str) -> bool:
    return any(argument == option or argument.startswith(option + "=") for argument in arguments)


def csmith_mode(arguments: list[str]) -> tuple[str, str, bool]:
    cpp = has_csmith_option(arguments, "--lang-cpp")
    no_main = False
    for argument in arguments:
        if argument == "--nomain":
            no_main = True
        elif argument == "--main":
            no_main = False
    return ("c++" if cpp else "c", "gnu++17" if cpp else "c99", no_main)


def unsafe_csmith_options(arguments: list[str]) -> list[str]:
    risky: list[str] = []
    probabilities: dict[str, str] = {}
    safe_math_disabled = False
    for index, argument in enumerate(arguments):
        option, separator, value = argument.partition("=")
        if option == "--no-safe-math":
            safe_math_disabled = True
        elif option == "--safe-math":
            safe_math_disabled = False
        elif option in {"--return-dead-pointer", "--no-dangling-global-pointers"}:
            risky.append(option)
        elif option == "--safe-math-wrappers":
            if not separator and index + 1 < len(arguments):
                value = arguments[index + 1]
            if any(identifier.strip() == "0" for identifier in value.split(",")):
                risky.append(f"{option}={value}")
        elif option in {"--dangling-ptr-deref-prob", "--null-ptr-deref-prob"}:
            if not separator and index + 1 < len(arguments):
                value = arguments[index + 1]
            probabilities[option] = value.strip()
    if safe_math_disabled:
        risky.append("--no-safe-math")
    for option, value in probabilities.items():
        if not value:
            continue
        numeric = value.removesuffix("%").strip()
        try:
            permits_undefined_behavior = float(numeric) != 0
        except ValueError:
            permits_undefined_behavior = True
        if permits_undefined_behavior:
            risky.append(f"{option}={value}")
    return risky


def process_failure(label: str, result: ProcessResult) -> str:
    if result.launch_error:
        return f"{label} could not start: {result.launch_error}"
    if result.timed_out:
        return f"{label} timed out"
    return f"{label} exited with status {result.returncode}"


def process_status(result: ProcessResult) -> str:
    if result.launch_error:
        return "could not start"
    if result.timed_out:
        return "timed out"
    return f"exit {result.returncode}"


def run_process(
    command: list[str],
    cwd: Path,
    timeout: float,
    stdout_path: Path,
    stderr_path: Path,
    *,
    phase: str,
    index: int,
    seed: int,
    verbose: bool,
) -> ProcessResult:
    if verbose:
        with OUTPUT_LOCK:
            UI.hint(f"case {index} · seed {seed} · {phase}: {shlex.join(command)}")
    started = time.perf_counter()
    returncode: int | None = None
    timed_out = False
    launch_error: str | None = None
    try:
        with stdout_path.open("wb") as stdout_file, stderr_path.open("wb") as stderr_file:
            try:
                completed = subprocess.run(
                    command,
                    cwd=cwd,
                    stdout=stdout_file,
                    stderr=stderr_file,
                    timeout=timeout,
                    check=False,
                )
                returncode = completed.returncode
            except subprocess.TimeoutExpired:
                timed_out = True
            except OSError as exc:
                launch_error = str(exc)
                stderr_file.write((launch_error + "\n").encode("utf-8", errors="replace"))
    except OSError as exc:
        launch_error = str(exc)
    result = ProcessResult(command, returncode, timed_out, launch_error, time.perf_counter() - started)
    if verbose:
        with OUTPUT_LOCK:
            UI.hint(f"case {index} · {phase}: {process_status(result)} · {format_duration_ns(int(result.elapsed_seconds * 1_000_000_000))}")
            if not result.succeeded and stderr_path.is_file():
                try:
                    lines = stderr_path.read_text(encoding="utf-8", errors="replace").splitlines()[-8:]
                except OSError:
                    lines = []
                for line in lines:
                    UI.hint(line)
    return result


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def generated_source_files(workspace: Path) -> list[Path]:
    extensions = {".c", ".cc", ".cpp", ".cxx"}
    sources = sorted(
        path for path in workspace.rglob("*")
        if path.is_file() and path.suffix.lower() in extensions and path.stat().st_size > 0
    )
    return sources


def generated_source_hash(workspace: Path, sources: list[Path]) -> str:
    digest = hashlib.sha256()
    for path in sources:
        digest.update(path.relative_to(workspace).as_posix().encode("utf-8"))
        digest.update(b"\0")
        digest.update(bytes.fromhex(sha256_file(path)))
    for path in sorted(
        candidate for candidate in workspace.rglob("*")
        if candidate.is_file() and candidate.suffix.lower() in {".h", ".hpp", ".inc"}
    ):
        digest.update(path.relative_to(workspace).as_posix().encode("utf-8"))
        digest.update(b"\0")
        digest.update(bytes.fromhex(sha256_file(path)))
    return digest.hexdigest()


def compiler_commands(
    tool: Tool,
    extra_args: list[str],
    include_dir: Path,
    optimization: str,
    output: str,
    workspace: Path,
    sources: list[Path],
    *,
    language: str,
    standard: str,
    compile_only: bool,
) -> list[list[str]]:
    include_dirs = sorted({include_dir, *(source.parent for source in sources)}, key=str)
    base = [*tool.command, f"-std={standard}", f"-O{optimization}", "-w"]
    for directory in include_dirs:
        base.extend(("-I", str(directory)))
    if language == "c++":
        base.extend(("-x", "c++"))
    base.extend(extra_args)
    relative_sources = [path.relative_to(workspace).as_posix() for path in sources]
    if not compile_only:
        return [[*base, *relative_sources, "-o", output]]
    return [
        [*base, "-c", source, "-o", f"{output}-{index:03d}.o"]
        for index, source in enumerate(relative_sources, start=1)
    ]


def run_compile_commands(
    commands: list[list[str]],
    workspace: Path,
    timeout: float,
    *,
    phase: str,
    index: int,
    seed: int,
    verbose: bool,
) -> tuple[ProcessResult, list[ProcessResult]]:
    results: list[ProcessResult] = []
    for command_index, command in enumerate(commands, start=1):
        suffix = f".{command_index:03d}" if len(commands) > 1 else ""
        result = run_process(
            command,
            workspace,
            timeout,
            workspace / f"{phase.replace(' ', '.')}{suffix}.stdout",
            workspace / f"{phase.replace(' ', '.')}{suffix}.stderr",
            phase=phase if len(commands) == 1 else f"{phase} {command_index}/{len(commands)}",
            index=index,
            seed=seed,
            verbose=verbose,
        )
        results.append(result)
        if not result.succeeded:
            break

    launch_errors = [result.launch_error for result in results if result.launch_error]
    elapsed = sum(result.elapsed_seconds for result in results)
    if launch_errors:
        aggregate = ProcessResult(commands[0], None, False, "; ".join(launch_errors), elapsed)
    elif any(result.timed_out for result in results):
        aggregate = ProcessResult(commands[0], None, True, None, elapsed)
    else:
        failure = next((result for result in results if result.returncode != 0), None)
        aggregate = ProcessResult(
            commands[0],
            failure.returncode if failure is not None else 0,
            False,
            None,
            elapsed,
        )
    return aggregate, results


def display_output(path: Path) -> str:
    try:
        data = path.read_bytes()
    except OSError:
        return "<unavailable>"
    text = data.decode("utf-8", errors="replace").strip()
    if len(text) > 160:
        text = text[:157] + "..."
    return repr(text)


def classify_compile_pair(subject: ProcessResult, reference: ProcessResult) -> tuple[str, str]:
    if subject.launch_error or reference.launch_error:
        failures = [
            process_failure(label, result)
            for label, result in zip(("subject compiler", "reference compiler"), (subject, reference))
            if result.launch_error
        ]
        return "error", "; ".join(failures)
    if subject.succeeded and reference.succeeded:
        return "pass", ""
    if not subject.succeeded and not reference.succeeded:
        return (
            "inconclusive",
            "both compilers failed to compile the generated program "
            f"(subject: {process_status(subject)}; reference: {process_status(reference)})",
        )
    failed_label, failed_result = (
        ("subject compiler", subject) if not subject.succeeded else ("reference compiler", reference)
    )
    return "mismatch", process_failure(failed_label, failed_result)


def classify_execution_pair(
    subject: ProcessResult, reference: ProcessResult, *, stdout_equal: bool, timeout: float
) -> tuple[str, str]:
    if subject.launch_error or reference.launch_error:
        failures = [
            process_failure(label, result)
            for label, result in zip(("subject executable", "reference executable"), (subject, reference))
            if result.launch_error
        ]
        return "error", "; ".join(failures)
    if subject.timed_out and reference.timed_out:
        return (
            "inconclusive",
            f"both executions exceeded the {timeout:g}s timeout; no differential oracle result is available",
        )
    if subject.timed_out or reference.timed_out:
        timed_out_label = "subject" if subject.timed_out else "reference"
        return (
            "timeout",
            f"{timed_out_label} execution exceeded the {timeout:g}s timeout while the other compiler "
            "completed; this is a possible performance/non-termination divergence, not an output mismatch",
        )
    if subject.returncode != reference.returncode:
        return "mismatch", f"exit status differs: subject={subject.returncode}, reference={reference.returncode}"
    if not stdout_equal:
        return "mismatch", "stdout differs"
    return "pass", ""


def run_case(
    index: int,
    seed: int,
    workspace: Path,
    *,
    csmith: Tool,
    csmith_args: list[str],
    subject: Tool,
    subject_args: list[str],
    reference: Tool,
    reference_args: list[str],
    include_dir: Path,
    optimization: str,
    timeout: float,
    verbose: bool,
) -> CaseResult:
    workspace.mkdir(parents=True, exist_ok=True)
    started = time.perf_counter()
    source_path = workspace / "program.c"
    generator_command = [*csmith.command, *csmith_args, "--seed", str(seed), "--output", "program.c"]
    generated = run_process(
        generator_command,
        workspace,
        timeout,
        workspace / "generator.stdout",
        workspace / "generator.stderr",
        phase="generate",
        index=index,
        seed=seed,
        verbose=verbose,
    )
    processes: dict[str, ProcessResult] = {"generate": generated}
    detail = ""
    status = "pass"
    source_hash: str | None = None
    source_files: list[Path] = []
    language, standard, compile_only = csmith_mode(csmith_args)

    if not generated.succeeded:
        detail = process_failure("Csmith", generated)
        status = "error"
    elif not (source_files := generated_source_files(workspace)):
        detail = "Csmith exited successfully without producing a non-empty C or C++ source file"
        status = "error"
    else:
        source_hash = generated_source_hash(workspace, source_files)
        subject_compile_commands = compiler_commands(
            subject, subject_args, include_dir, optimization, "subject.exe", workspace, source_files,
            language=language, standard=standard, compile_only=compile_only,
        )
        reference_compile_commands = compiler_commands(
            reference, reference_args, include_dir, optimization, "reference.exe", workspace, source_files,
            language=language, standard=standard, compile_only=compile_only,
        )
        subject_compile, subject_compile_results = run_compile_commands(
            subject_compile_commands,
            workspace,
            timeout,
            phase="subject compile",
            index=index,
            seed=seed,
            verbose=verbose,
        )
        reference_compile, reference_compile_results = run_compile_commands(
            reference_compile_commands,
            workspace,
            timeout,
            phase="reference compile",
            index=index,
            seed=seed,
            verbose=verbose,
        )
        processes["subject_compile"] = subject_compile
        processes["reference_compile"] = reference_compile
        status, detail = classify_compile_pair(subject_compile, reference_compile)
        if status == "pass" and not compile_only:
            subject_run = run_process(
                [os.path.join(".", "subject.exe")],
                workspace,
                timeout,
                workspace / "subject.run.stdout",
                workspace / "subject.run.stderr",
                phase="subject execute",
                index=index,
                seed=seed,
                verbose=verbose,
            )
            reference_run = run_process(
                [os.path.join(".", "reference.exe")],
                workspace,
                timeout,
                workspace / "reference.run.stdout",
                workspace / "reference.run.stderr",
                phase="reference execute",
                index=index,
                seed=seed,
                verbose=verbose,
            )
            processes["subject_run"] = subject_run
            processes["reference_run"] = reference_run
            subject_output = workspace / "subject.run.stdout"
            reference_output = workspace / "reference.run.stdout"
            status, detail = classify_execution_pair(
                subject_run,
                reference_run,
                stdout_equal=subject_output.read_bytes() == reference_output.read_bytes(),
                timeout=timeout,
            )
            if detail == "stdout differs":
                detail = (
                    "stdout differs: subject=" + display_output(subject_output)
                    + ", reference=" + display_output(reference_output)
                )
        elif status == "pass":
            detail = "compile-only mode (--nomain); runtime comparison was skipped"

    metadata = {
        "schema_version": 1,
        "index": index,
        "seed": seed,
        "status": status,
        "detail": detail,
        "source_sha256": source_hash,
        "csmith": {"command": csmith.command, "version": csmith.version, "arguments": csmith_args},
        "subject": {"command": subject.command, "version": subject.version, "arguments": subject_args},
        "reference": {"command": reference.command, "version": reference.version, "arguments": reference_args},
        "configuration": {
            "language": language,
            "standard": standard,
            "compile_only": compile_only,
            "optimization": optimization,
            "csmith_include": str(include_dir),
            "timeout_seconds": timeout,
        },
        "generated_sources": [path.relative_to(workspace).as_posix() for path in source_files],
        "csmith_arguments": generator_command,
        "subject_compile_arguments": processes["subject_compile"].command if "subject_compile" in processes else None,
        "reference_compile_arguments": processes["reference_compile"].command if "reference_compile" in processes else None,
        "subject_compile_commands": subject_compile_commands if "subject_compile" in processes else None,
        "reference_compile_commands": reference_compile_commands if "reference_compile" in processes else None,
        "subject_compile_processes": [asdict(result) for result in subject_compile_results] if "subject_compile" in processes else None,
        "reference_compile_processes": [asdict(result) for result in reference_compile_results] if "reference_compile" in processes else None,
        "processes": {name: asdict(result) for name, result in processes.items()},
    }
    (workspace / "case.json").write_text(json.dumps(metadata, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    return CaseResult(
        index, seed, status, detail, time.perf_counter() - started, source_hash,
        generated_sources=tuple(path.relative_to(workspace).as_posix() for path in source_files),
    )


def create_workspace(store: ArtifactStore, index: int, seed: int) -> tuple[Path, tempfile.TemporaryDirectory[str] | None]:
    if store.keep:
        assert store.path is not None
        workspace = store.path / f"case-{index:06d}-seed-{seed}"
        workspace.mkdir(parents=True)
        return workspace, None
    temporary = tempfile.TemporaryDirectory(prefix=f"monadc-csmith-{seed}-")
    return Path(temporary.name), temporary


def case_worker(
    index: int,
    options: argparse.Namespace,
    store: ArtifactStore,
    *,
    csmith: Tool,
    subject: Tool,
    reference: Tool,
    include_dir: Path,
) -> CaseResult:
    seed = options.seed + index - 1
    workspace, temporary = create_workspace(store, index, seed)
    try:
        result = run_case(
            index,
            seed,
            workspace,
            csmith=csmith,
            csmith_args=options.csmith_arg,
            subject=subject,
            subject_args=options.compiler_arg,
            reference=reference,
            reference_args=options.reference_arg,
            include_dir=include_dir,
            optimization=options.optimization,
            timeout=options.timeout,
            verbose=options.verbose,
        )
        if result.status == "pass":
            return result
        artifact_dir = store.ensure() / f"case-{index:06d}-seed-{seed}"
        if temporary is not None:
            shutil.copytree(workspace, artifact_dir)
        return CaseResult(
            result.index,
            result.seed,
            result.status,
            result.detail,
            result.elapsed_seconds,
            result.source_sha256,
            str(artifact_dir),
            result.generated_sources,
        )
    finally:
        if temporary is not None:
            temporary.cleanup()


def emit_case_result(result: CaseResult, total: int) -> None:
    if result.status == "pass":
        color = UI.theme.success
        mark = UI.mark("ok")
        label = "PASS"
    elif result.status in {"inconclusive", "timeout"}:
        color = UI.theme.warning
        mark = UI.mark("warn")
        label = "TIMEOUT" if result.status == "timeout" else "INCONCLUSIVE"
    else:
        color = UI.theme.error
        mark = UI.mark("fail")
        label = "ERROR" if result.status == "error" else "MISMATCH"
    mark = UI.paint(color, mark)
    status = UI.paint(color, label)
    index = UI.dim(f"{result.index:0{max(3, len(str(total)))}d}/{total:0{max(3, len(str(total)))}d}")
    elapsed = UI.dim(format_duration_ns(int(result.elapsed_seconds * 1_000_000_000)))
    UI.emit(f"{mark} {index} {status}  ", f"seed {result.seed} · {elapsed}")
    if result.detail:
        detail_color = (
            UI.theme.warning_soft if result.status in {"inconclusive", "timeout"}
            else UI.theme.accent_soft if result.status == "pass"
            else UI.theme.error_soft
        )
        UI.hint(UI.paint(detail_color, result.detail))
    if result.artifact:
        UI.hint(f"reproducer: {result.artifact}")


def comparison_signature(report: dict[str, object]) -> str | None:
    value = report.get("comparison_signature")
    return value if isinstance(value, str) else None


def compare_reports(baseline: dict[str, object], current: dict[str, object]) -> dict[str, object]:
    def indexed_results(report: dict[str, object]) -> dict[int, dict[str, object]]:
        rows = report.get("results")
        if not isinstance(rows, list):
            return {}
        indexed: dict[int, dict[str, object]] = {}
        for row in rows:
            if not isinstance(row, dict):
                continue
            seed = row.get("seed")
            if isinstance(seed, int):
                indexed[seed] = row
        return indexed

    old = indexed_results(baseline)
    new = indexed_results(current)
    shared_seeds = sorted(old.keys() & new.keys())
    added_seeds = sorted(new.keys() - old.keys())
    removed_seeds = sorted(old.keys() - new.keys())
    changed_inputs: list[dict[str, object]] = []
    transitions: list[dict[str, object]] = []
    comparable_inputs = 0
    for seed in shared_seeds:
        old_row = old[seed]
        new_row = new[seed]
        old_hash = old_row.get("source_sha256")
        new_hash = new_row.get("source_sha256")
        if not isinstance(old_hash, str) or not isinstance(new_hash, str):
            continue
        if old_hash != new_hash:
            changed_inputs.append(
                {"seed": seed, "baseline_sha256": old_hash, "current_sha256": new_hash}
            )
            continue
        comparable_inputs += 1
        old_status = old_row.get("status")
        new_status = new_row.get("status")
        if not isinstance(old_status, str) or not isinstance(new_status, str) or old_status == new_status:
            continue
        if old_status == "mismatch" and new_status == "pass":
            category = "improvement"
        elif old_status == "inconclusive" and new_status == "pass":
            category = "resolved"
        elif old_status == "timeout" and new_status == "pass":
            category = "timeout_resolved"
        elif old_status == "pass" and new_status == "mismatch":
            category = "regression"
        elif old_status == "pass" and new_status == "timeout":
            category = "performance_regression"
        elif old_status == "pass" and new_status == "inconclusive":
            category = "coverage_loss"
        elif new_status == "error":
            category = "runner_error"
        else:
            category = "status_changed"
        transitions.append(
            {
                "seed": seed,
                "source_sha256": old_hash,
                "baseline_status": old_status,
                "current_status": new_status,
                "category": category,
                "baseline_detail": old_row.get("detail", ""),
                "current_detail": new_row.get("detail", ""),
            }
        )
    same_configuration = (
        comparison_signature(baseline) is not None
        and comparison_signature(baseline) == comparison_signature(current)
    )
    return {
        "baseline_created_at": baseline.get("created_at"),
        "same_configuration": same_configuration,
        "comparable_inputs": comparable_inputs,
        "added_seeds": added_seeds,
        "removed_seeds": removed_seeds,
        "changed_inputs": changed_inputs,
        "transitions": transitions,
        "improvements": [row for row in transitions if row["category"] == "improvement"],
        "resolved": [row for row in transitions if row["category"] == "resolved"],
        "timeout_resolved": [row for row in transitions if row["category"] == "timeout_resolved"],
        "regressions": [row for row in transitions if row["category"] == "regression"],
        "performance_regressions": [
            row for row in transitions if row["category"] == "performance_regression"
        ],
        "coverage_loss": [row for row in transitions if row["category"] == "coverage_loss"],
        "runner_errors": [row for row in transitions if row["category"] == "runner_error"],
    }


def load_report(path: Path) -> dict[str, object]:
    try:
        report = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise FuzzError(f"could not read campaign report {path}: {exc}") from exc
    if not isinstance(report, dict) or not isinstance(report.get("results"), list):
        raise FuzzError(f"campaign report has an unsupported shape: {path}")
    return report


def atomic_write_json(path: Path, data: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(f".{path.name}.{os.getpid()}.{threading.get_ident()}.tmp")
    try:
        temporary.write_text(json.dumps(data, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        os.replace(temporary, path)
    finally:
        if temporary.exists():
            temporary.unlink()


def print_comparison(
    comparison: dict[str, object], baseline: dict[str, object], current: dict[str, object]
) -> None:
    UI.section("Previous campaign comparison")
    same_configuration = bool(comparison["same_configuration"])
    if same_configuration:
        UI.row(
            "configuration",
            UI.paint(UI.theme.success, "same fuzzing inputs, settings, and outcome rules"),
        )
    else:
        UI.row("configuration", UI.paint(UI.theme.warning, "changed; transitions are descriptive, not attributable"))
    for label in ("subject", "reference"):
        old_tool = baseline.get(label)
        new_tool = current.get(label)
        old_version = old_tool.get("version") if isinstance(old_tool, dict) else None
        new_version = new_tool.get("version") if isinstance(new_tool, dict) else None
        UI.row(f"{label} version", f"{old_version or 'unknown'} -> {new_version or 'unknown'}")
    UI.row("same-source seeds", str(comparison["comparable_inputs"]))
    UI.row("added / removed", f"{len(comparison['added_seeds'])} / {len(comparison['removed_seeds'])}")
    UI.row("changed source", str(len(comparison["changed_inputs"])))
    old_summary = baseline.get("summary")
    new_summary = current.get("summary")
    if isinstance(old_summary, dict) and isinstance(new_summary, dict):
        totals = " · ".join(
            f"{key} {old_summary.get(key, 0)} -> {new_summary.get(key, 0)}"
            for key in ("passed", "mismatches", "timeouts", "inconclusive", "errors")
        )
        UI.row("campaign totals", totals)
        old_elapsed = old_summary.get("elapsed_seconds")
        new_elapsed = new_summary.get("elapsed_seconds")
        if isinstance(old_elapsed, (int, float)) and old_elapsed > 0 and isinstance(new_elapsed, (int, float)):
            delta = (float(new_elapsed) - float(old_elapsed)) * 100.0 / float(old_elapsed)
            UI.row(
                "wall time (descriptive)",
                f"{float(old_elapsed):.2f}s -> {float(new_elapsed):.2f}s ({delta:+.1f}%)",
            )
    improvements = comparison["improvements"]
    regressions = comparison["regressions"]
    performance_regressions = comparison["performance_regressions"]
    UI.row("improvements", UI.paint(UI.theme.success, str(len(improvements))))
    UI.row("regressions", UI.paint(UI.theme.error if regressions else UI.theme.success, str(len(regressions))))
    UI.row("resolved / coverage loss", f"{len(comparison['resolved'])} / {len(comparison['coverage_loss'])}")
    UI.row(
        "timeouts resolved / performance regressions",
        f"{len(comparison['timeout_resolved'])} / "
        f"{UI.paint(UI.theme.warning, str(len(performance_regressions)))}",
    )
    UI.row("runner errors", str(len(comparison["runner_errors"])))
    for label, seeds in (
        ("added seeds", comparison["added_seeds"]),
        ("removed seeds", comparison["removed_seeds"]),
        ("changed-source seeds", [row["seed"] for row in comparison["changed_inputs"]]),
    ):
        if seeds:
            shown = ", ".join(str(seed) for seed in seeds[:20])
            extra = len(seeds) - min(len(seeds), 20)
            UI.hint(f"{label}: {shown}" + (f" (+{extra} more)" if extra else ""))
    transitions = comparison["transitions"]
    if not transitions:
        UI.note("No outcome changes for seeds with identical generated source.")
    else:
        for row in transitions[:30]:
            category = str(row["category"])
            color = UI.theme.success if category in {
                "improvement",
                "resolved",
                "timeout_resolved",
            } else (
                UI.theme.error if category == "regression" else UI.theme.warning
            )
            UI.emit(
                f"  {UI.paint(color, category.upper()):14} ",
                f"seed {row['seed']}: {row['baseline_status']} -> {row['current_status']}",
                timestamp=False,
            )
        if len(transitions) > 30:
            UI.hint(f"{len(transitions) - 30} additional transitions are in the JSON report.")
    if not same_configuration:
        UI.note(
            "Compiler flags, Csmith, host, campaign settings, or outcome rules changed; "
            "do not treat status deltas as a compiler-only regression."
        )


def validate_csmith_arguments(arguments: list[str]) -> None:
    for index, argument in enumerate(arguments):
        option = argument.partition("=")[0]
        if option in RESERVED_CSMITH_OPTIONS or (
            argument.startswith("-s") and len(argument) > 2 and argument[2:].isdigit()
        ) or (argument.startswith("-o") and len(argument) > 2):
            raise FuzzError(f"--csmith-arg cannot override campaign-controlled option {option}")
        if option in STANDALONE_CSMITH_OPTIONS:
            raise FuzzError(
                f"{option} is a standalone Csmith reduction command, not a program-generation option; "
                "the differential campaign only accepts generator modes"
            )
        if option not in CASE_OUTPUT_OPTIONS:
            continue
        value = argument.partition("=")[2] if "=" in argument else (
            arguments[index + 1] if index + 1 < len(arguments) else ""
        )
        if not value or value.startswith("-"):
            raise FuzzError(f"{option} requires a relative output path inside each per-seed workspace")
        if value and (Path(value).is_absolute() or ".." in Path(value).parts):
            raise FuzzError(
                f"{option} must stay inside each per-seed workspace; use a relative path without '..'"
            )
        if option != "--split-files-dir" and Path(value).name == "program.c":
            raise FuzzError(f"{option} cannot overwrite the campaign-controlled program.c output")


def run_campaign(options: argparse.Namespace) -> int:
    validate_csmith_arguments(options.csmith_arg)
    csmith_command = resolve_command(options.csmith, "Csmith")
    subject_command = resolve_command(options.compiler, "subject compiler")
    reference_command = resolve_command(options.reference, "reference compiler")
    if subject_command == reference_command and options.compiler_arg == options.reference_arg:
        raise FuzzError("subject and reference compiler commands are identical; choose two distinct compiler configurations")

    if options.csmith_include is not None:
        include_dir = options.csmith_include.expanduser().resolve()
        if not (include_dir / "csmith.h").is_file():
            raise FuzzError(f"{include_dir} does not contain csmith.h")
    else:
        include_dir = discover_csmith_include(csmith_command[0])

    csmith = Tool(csmith_command, tool_version(csmith_command))
    subject = Tool(subject_command, tool_version(subject_command))
    reference = Tool(reference_command, tool_version(reference_command))
    include_hash = directory_sha256(include_dir)
    language, standard, compile_only = csmith_mode(options.csmith_arg)
    artifact_root = options.artifacts.expanduser()
    if not artifact_root.is_absolute():
        artifact_root = ROOT / artifact_root
    store = ArtifactStore(artifact_root.resolve(), keep=options.keep)

    cache_root = options.cache_dir.expanduser()
    if not cache_root.is_absolute():
        cache_root = ROOT / cache_root
    cache_root = cache_root.resolve()
    latest_path = cache_root / "latest.json"
    previous_path = cache_root / "previous.json"
    report_path = None
    if options.json is not None:
        report_path = options.json.expanduser()
        if not report_path.is_absolute():
            report_path = ROOT / report_path
        if not options.no_cache and report_path.resolve() in {latest_path, previous_path}:
            raise FuzzError("--json cannot overwrite the rolling latest.json or previous.json cache entries")
    previous_cache_report = None
    if not options.no_cache and latest_path.is_file():
        previous_cache_report = load_report(latest_path)
    if options.baseline is not None:
        baseline_path = options.baseline.expanduser()
        if not baseline_path.is_absolute():
            baseline_path = ROOT / baseline_path
        if not baseline_path.is_file():
            raise FuzzError(f"baseline report does not exist: {baseline_path}")
        baseline_report = load_report(baseline_path)
    elif not options.no_cache:
        baseline_path = latest_path
        baseline_report = previous_cache_report
    else:
        baseline_path = None
        baseline_report = None

    UI.section("Toolchain")
    UI.row("Csmith", f"{shlex.join(csmith.command)} · {csmith.version}")
    UI.row("subject", f"{shlex.join(subject.command)} · {subject.version}")
    UI.row("reference", f"{shlex.join(reference.command)} · {reference.version}")
    UI.row("Csmith headers", str(include_dir))
    UI.row("header SHA-256", include_hash)
    UI.row("host", f"{platform.system()} {platform.release()} · {platform.machine()}")
    UI.section("Campaign")
    UI.row("target", "host C toolchain differential; not Monad .mon frontend")
    UI.row("seed range", f"{options.seed}..{options.seed + options.cases - 1} ({options.cases} programs)")
    UI.row("language mode", f"{language} · -std={standard} · " + ("compile only" if compile_only else "compile + execute"))
    UI.row("optimization", f"-O{options.optimization} · warnings suppressed")
    UI.row("parallelism", f"{options.jobs} concurrent cases")
    UI.row("timeout", f"{options.timeout:g}s per generator / compile / execution")
    UI.row("Csmith arguments", shlex.join(options.csmith_arg) if options.csmith_arg else "(Csmith defaults)")
    UI.row("Csmith option discovery", f"{shlex.join(csmith.command)} -hh · ./make fuzz-csmith --csmith-help all")
    if options.compiler_arg:
        UI.row("subject args", shlex.join(options.compiler_arg))
    if options.reference_arg:
        UI.row("reference args", shlex.join(options.reference_arg))
    if options.no_cache:
        UI.row("report cache", "disabled")
    else:
        UI.row("report cache", f"{latest_path} · rolling latest/previous comparison")
    if baseline_path is not None:
        UI.row("comparison baseline", str(baseline_path))
    UI.note(
        "Csmith's default C mode targets defined behavior; it can still generate infinite loops. "
        "Completed stdout and exit status are the runtime oracle; dual timeouts are inconclusive. "
        "A one-sided timeout is a possible performance/non-termination divergence, not an output mismatch."
    )
    if language == "c++":
        UI.warn(
            "Csmith C++ mode uses GNU++17 parsing; generated C++ extensions can be implementation-specific. "
            "Treat cross-compiler differences as candidates, not proof of a standard violation."
        )
    risky_options = unsafe_csmith_options(options.csmith_arg)
    if risky_options:
        UI.warn(
            "Csmith options can deliberately permit undefined behavior "
            f"({shlex.join(risky_options)}); differential mismatches are not a reliable compiler oracle."
        )
    if compile_only:
        UI.note("--nomain disables runtime comparison; matching compiler acceptance is the only oracle.")
    if options.keep:
        UI.note(f"All case sources, logs, binaries, and metadata will be retained in {store.path}")

    started = time.perf_counter()
    results: list[CaseResult] = []
    next_index = 1
    pending = {}
    with ThreadPoolExecutor(max_workers=options.jobs) as executor:
        while next_index <= options.cases or pending:
            while next_index <= options.cases and len(pending) < options.jobs:
                future = executor.submit(
                    case_worker,
                    next_index,
                    options,
                    store,
                    csmith=csmith,
                    subject=subject,
                    reference=reference,
                    include_dir=include_dir,
                )
                pending[future] = next_index
                next_index += 1
            completed, _ = wait(pending, return_when=FIRST_COMPLETED)
            for future in completed:
                pending.pop(future)
                result = future.result()
                results.append(result)
                with OUTPUT_LOCK:
                    emit_case_result(result, options.cases)

    results.sort(key=lambda item: item.index)
    elapsed = time.perf_counter() - started
    passed = sum(result.status == "pass" for result in results)
    mismatches = sum(result.status == "mismatch" for result in results)
    timeouts = sum(result.status == "timeout" for result in results)
    inconclusive = sum(result.status == "inconclusive" for result in results)
    errors = sum(result.status == "error" for result in results)
    UI.section("Results")
    status_color = (
        UI.theme.error
        if mismatches or errors
        else UI.theme.warning if timeouts or inconclusive
        else UI.theme.success
    )
    verdict = UI.paint(
        status_color,
        f"{passed} passed · {mismatches} mismatches · {timeouts} timeouts · "
        f"{inconclusive} inconclusive · {errors} errors",
    )
    UI.row("campaign", verdict)
    UI.row("elapsed", format_duration_ns(int(elapsed * 1_000_000_000)))
    throughput = len(results) / elapsed if elapsed else 0.0
    UI.row("throughput", f"{throughput:.2f} programs/s")
    if store.path is not None:
        UI.row("artifacts", str(store.path))

    host = {"system": platform.system(), "release": platform.release(), "machine": platform.machine()}
    configuration = {
        "cases": options.cases,
        "first_seed": options.seed,
        "last_seed": options.seed + options.cases - 1,
        "jobs": options.jobs,
        "timeout_seconds": options.timeout,
        "optimization": options.optimization,
        "language": language,
        "standard": standard,
        "compile_only": compile_only,
        "csmith_arguments": options.csmith_arg,
        "csmith_include": str(include_dir),
        "csmith_include_sha256": include_hash,
    }
    signature_payload = {
        "outcome_model_version": OUTCOME_MODEL_VERSION,
        "csmith": {"command": csmith.command, "version": csmith.version, "arguments": options.csmith_arg},
        "subject": {"command": subject.command, "arguments": options.compiler_arg},
        "reference": {"command": reference.command, "arguments": options.reference_arg},
        "configuration": {
            key: value for key, value in configuration.items()
            if key not in {"cases", "first_seed", "last_seed"}
        },
        "host": host,
    }
    comparison_signature_value = hashlib.sha256(
        json.dumps(signature_payload, sort_keys=True, separators=(",", ":")).encode("utf-8")
    ).hexdigest()
    report = {
        "schema_version": 3,
        "outcome_model_version": OUTCOME_MODEL_VERSION,
        "target": "host C compiler differential fuzzing",
        "created_at": datetime.now(timezone.utc).isoformat(),
        "oracle_mode": "compile-only" if compile_only else "compile-and-run",
        "host": host,
        "csmith": {
            "command": csmith.command,
            "version": csmith.version,
            "arguments": options.csmith_arg,
            "include": str(include_dir),
            "include_sha256": include_hash,
            "undefined_behavior_options": risky_options,
        },
        "subject": {"command": subject.command, "version": subject.version, "arguments": options.compiler_arg},
        "reference": {"command": reference.command, "version": reference.version, "arguments": options.reference_arg},
        "configuration": configuration,
        "comparison_signature": comparison_signature_value,
        "summary": {
            "passed": passed,
            "mismatches": mismatches,
            "timeouts": timeouts,
            "inconclusive": inconclusive,
            "errors": errors,
            "elapsed_seconds": elapsed,
        },
        "results": [asdict(result) for result in results],
        "cache": {
            "enabled": not options.no_cache,
            "latest": str(latest_path) if not options.no_cache else None,
            "previous": str(previous_path) if not options.no_cache else None,
        },
    }
    if baseline_report is not None:
        comparison = compare_reports(baseline_report, report)
        report["comparison"] = {"baseline": str(baseline_path), **comparison}
        print_comparison(comparison, baseline_report, report)
    else:
        report["comparison"] = None
        UI.note(
            "No previous campaign baseline; this run will seed the comparison cache."
            if not options.no_cache
            else "No previous campaign baseline; rolling cache is disabled."
        )

    if not options.no_cache:
        if previous_cache_report is not None:
            atomic_write_json(previous_path, previous_cache_report)
        atomic_write_json(latest_path, report)
        UI.note(f"Cached latest report: {latest_path}")

    if report_path is not None:
        atomic_write_json(report_path, report)
        UI.note(f"JSON report: {report_path}")

    return 2 if errors else 1 if mismatches or timeouts else 0


def main(argv: list[str] | None = None) -> int:
    parser = make_parser()
    options = parser.parse_args(argv)
    try:
        if options.csmith_help is not None:
            return csmith_help(options)
        return run_campaign(options)
    except FuzzError as exc:
        UI.fail(f"fuzz-csmith: {exc}")
        return 2
    except OSError as exc:
        UI.fail(f"fuzz-csmith: filesystem operation failed: {exc}")
        return 2
    except KeyboardInterrupt:
        UI.warn("fuzz-csmith: interrupted")
        return 130


if __name__ == "__main__":
    raise SystemExit(main())
