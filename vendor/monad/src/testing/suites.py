#!/usr/bin/env python3
"""Compiler-facing test-suite orchestration.

Authored language tests live exclusively in ``tests/**/*.mon``.  This module is
host infrastructure: it composes the canonical Monad runner with the smaller
ABI, portability, build-system, and tooling contracts that cannot honestly be
expressed as Monad programs yet.
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
import time
from dataclasses import dataclass
from pathlib import Path

from src.tooling.console import Console, color_enabled, format_duration_ns

ROOT = Path(__file__).resolve().parents[2]
PYTHON = sys.executable or "python3"
UI = Console(color=color_enabled("always"), project="monad")


@dataclass(frozen=True)
class Suite:
    name: str
    description: str
    commands: tuple[tuple[str, ...], ...]


def py(module: str, *args: str) -> tuple[str, ...]:
    return (PYTHON, "-B", "-m", module, *args)


SUITES: dict[str, Suite] = {
    "runner": Suite(
        "runner",
        "Host harness, portability, CLI, examples, REPL, and bytecode contracts.",
        (
            py("src.testing.contracts.test_run"),
            py("src.testing.contracts.test_run_core"),
            py("documentation.test_history_and_feed"),
            py("documentation.test_manual_search"),
            py("documentation.test_type_search"),
            py("documentation.test_web"),
            py("src.testing.contracts.test_agda_proof_submissions"),
            py("src.testing.contracts.test_cli_duality"),
            py("src.testing.contracts.test_tuple_commas"),
            py("src.testing.contracts.test_windows_portability"),
            py("src.testing.contracts.test_cmake_build"),
            py("src.testing.contracts.test_readme_product"),
            py("src.testing.contracts.test_install"),
            py("src.testing.contracts.test_unified_test_entrypoint"),
            py("src.testing.contracts.test_make_stats"),
            py("src.testing.contracts.test_repl"),
            py("src.testing.contracts.test_tail_calls"),
            py("src.testing.contracts.test_compiler_phase_accounting"),
            py("src.testing.contracts.test_semantic_module_cache"),
            py("src.testing.contracts.test_module_object"),
            py("src.testing.contracts.test_how_to_examples"),
            py("src.testing.contracts.test_bytecode"),
            py("src.testing.contracts.test_linker_incremental"),
            py("src.testing.contracts.test_linker_state_of_the_art"),
            py("src.testing.contracts.fuzzing.test_csmith"),
        ),
    ),
    "core": Suite(
        "core",
        "Audit every core source role; execute every native-role module.",
        (py("src.testing.core_runner"),),
    ),
    "laws": Suite(
        "laws",
        "Execute the authored Monad verification corpus, including structured law families.",
        (py("src.testing.runner"),),
    ),
    "how-to": Suite(
        "how-to",
        "Compile README-listed how_to examples with checkout-local core/runtime paths.",
        (py("src.testing.contracts.test_how_to_examples"),),
    ),
    "windows": Suite(
        "windows",
        "MSYS2/Windows portability contracts and checkout-local executable resolution.",
        (
            py("src.testing.contracts.test_windows_portability"),
            py("src.testing.contracts.test_checkout_local_paths"),
        ),
    ),
    "cmake": Suite(
        "cmake",
        "CMake and CI integration contracts.",
        (py("src.testing.contracts.test_cmake_build"),),
    ),
    "readme": Suite(
        "readme",
        "Human-facing README product contract.",
        (py("src.testing.contracts.test_readme_product"),),
    ),
    "bytecode": Suite(
        "bytecode",
        "Bytecode VM, verifier, serialization, and visual diagnostics.",
        (py("src.testing.contracts.test_bytecode"),),
    ),
}


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        prog="monad test",
        description="Run Monad language verification and host integration suites.",
    )
    parser.add_argument(
        "suite",
        nargs="?",
        default="list",
        help="suite to run, 'all', or 'list' to show the menu",
    )
    return parser.parse_args(argv)


def list_suites() -> int:
    UI.header("test", "language verification · host contracts")
    UI.section("Available suites")
    for name in sorted(SUITES):
        UI.row(name, SUITES[name].description)
    UI.hint("run: monad test <suite>")
    return 0


def run_command(command: tuple[str, ...], index: int, total: int) -> int:
    env = os.environ.copy()
    # Monad source and diagnostics are UTF-8 on every supported host.  Python
    # otherwise inherits a legacy Windows code page in some CI shells.
    env["PYTHONUTF8"] = "1"
    module = command[command.index("-m") + 1] if "-m" in command else Path(command[0]).name
    digits = max(2, len(str(total)))
    counter = UI.dim(f"{index:0{digits}d}/{total:0{digits}d}")
    UI.emit(f"{UI.paint(UI.theme.warning, UI.mark('contract'))} {counter}  ", module)
    started = time.perf_counter_ns()
    result = subprocess.run(command, cwd=ROOT, env=env, check=False)
    elapsed_ns = time.perf_counter_ns() - started
    if result.returncode:
        UI.fail(f"{module} failed · exit {result.returncode} · {format_duration_ns(elapsed_ns)}")
    else:
        UI.ok(f"{module} · {format_duration_ns(elapsed_ns)}")
    return result.returncode


def run_suite(suite: Suite) -> int:
    UI.header("test", suite.description)
    UI.section("Selection")
    UI.row("suite", suite.name)
    UI.row("contracts", str(len(suite.commands)))
    started = time.perf_counter_ns()
    UI.section("Contracts")
    for index, command in enumerate(suite.commands, start=1):
        code = run_command(command, index, len(suite.commands))
        if code:
            return code
    elapsed_ns = time.perf_counter_ns() - started
    UI.section("Summary")
    UI.row("contracts", str(len(suite.commands)))
    UI.row("passed", str(len(suite.commands)), UI.paint(UI.theme.success, UI.mark("ok")))
    UI.row("failed", "0", UI.dim(UI.glyph("·", "-")))
    UI.row("wall", format_duration_ns(elapsed_ns))
    UI.ok(f"{suite.name} green · {len(suite.commands)} contracts · {format_duration_ns(elapsed_ns)}")
    return 0


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    if args.suite == "list":
        return list_suites()
    if args.suite == "all":
        for name in ("runner", "core"):
            code = run_suite(SUITES[name])
            if code:
                return code
        return 0
    suite = SUITES.get(args.suite)
    if suite is None:
        UI.header("test", "language verification · host contracts")
        UI.fail(f"unknown suite: {args.suite}")
        UI.hint("run 'monad test list' to see available suites")
        return 2
    return run_suite(suite)


if __name__ == "__main__":
    raise SystemExit(main())
