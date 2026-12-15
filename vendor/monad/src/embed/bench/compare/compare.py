#!/usr/bin/env python3
"""Validated, sequential C API comparisons; a check means correct execution."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shlex
import statistics
import subprocess
import sys
from datetime import datetime, timezone

HERE = Path(__file__).resolve().parent
EMBED = HERE.parents[1]
ROOT = EMBED.parents[1]
sys.path.insert(0, str(ROOT))
from src.tooling.benchmark import summarize

RUNTIMES = ("Monad", "Guile", "Emacs Lisp")
CASES = ("integer-roundtrip", "symbol-intern", "binding-read", "protected-call",
         "native-call", "pair-read", "list-walk", "list-walk-256")
API_PATHS = {
    "integer-roundtrip": "Monad inline tagged i64 constructor/unbox; Guile scm_from_int64/scm_to_int64; Emacs module integer conversion",
    "symbol-intern": "monad_value_intern_symbol; scm_from_utf8_symbol; Emacs intern",
    "binding-read": "monad_dynamic_find + monad_dynamic_binding_get + i64 unbox; scm_c_lookup + scm_variable_ref; Emacs symbol-value",
    "protected-call": "monad_value_call native callback; scm_c_catch + scm_call_1; Emacs funcall",
    "native-call": "monad_find_i64_function resolved before timing, then typed C function pointer; Guile scm_call_1 with SCM conversion; Emacs module env->funcall with integer conversion",
    "pair-read": "monad_value_i64_pair_step_borrowed (typed borrowed car+tail, unboxed i64); scm_car + scm_cdr + scm_to_int64; Emacs car + cdr + nil check + integer extraction",
    "list-walk": "monad_value_pair_borrowed by-value view + inline immediate/checked fallback unbox (32 cells); Guile car/cdr + scm_to_int64 (32 cells); Emacs list traversal",
    "list-walk-256": "monad_value_pair_borrowed by-value view + inline immediate/checked fallback unbox (256 cells); Guile car/cdr + scm_to_int64 (256 cells); Emacs list traversal",
}


def provenance_hash_paths():
    """Return source and build inputs for the runtime and comparison drivers."""
    runtime_sources = ("runtime.c", "foreign.c", "registry.c", "value.c", "object_space.c")
    runtime_headers = ("runtime_internal.h", "registry_internal.h", "value_internal.h",
                       "object_space_internal.h", "surface_internal.h")
    driver_sources = ("compare.py", "common.h", "monad.c", "guile.c", "emacs.c")
    return tuple(sorted({*(EMBED / name for name in runtime_sources),
                         *(EMBED / name for name in runtime_headers),
                         EMBED / "include/monad/embed.h", EMBED / "include/monad/monad.h",
                         EMBED / "Makefile",
                         EMBED / "embed.exports", ROOT / "CMakeLists.txt",
                         ROOT / "make", ROOT / "src/tooling/benchmark.py",
                         *(HERE / name for name in driver_sources)}))


def hash_provenance_inputs():
    """Hash every declared source/build input; missing inputs invalidate provenance."""
    return {str(path): hashlib.sha256(path.read_bytes()).hexdigest()
            for path in provenance_hash_paths()}


def cpu_identity():
    """Return a CPU model and its source, or explicit unavailable provenance."""
    processor = platform.processor().strip()
    if processor:
        return processor, "platform.processor"
    cpuinfo = Path("/proc/cpuinfo")
    try:
        for line in cpuinfo.read_text(errors="replace").splitlines():
            key, separator, value = line.partition(":")
            if separator and key.strip().lower() in {"model name", "hardware"} and value.strip():
                return value.strip(), f"{cpuinfo}:{key.strip()}"
    except OSError:
        pass
    return None, "unavailable"


def expected_checksum(case: str, iterations: int) -> int:
    if case == "integer-roundtrip":
        cycles, tail = divmod(iterations, 1024)
        return cycles * 523776 + tail * (tail - 1) // 2
    if case == "native-call":
        cycles, tail = divmod(iterations, 1024)
        return cycles * 523776 + tail * (tail - 1) // 2 + iterations
    if case == "binding-read":
        cycles, tail = divmod(iterations, 8192)
        return cycles * (8192 * 8191 // 2) + sum((i * 4051) % 8192 for i in range(tail))
    return iterations * {"symbol-intern": 1, "protected-call": 41,
                         "pair-read": 41, "list-walk": 496,
                         "list-walk-256": 32640}[case]


def parse_sample(output: str, case: str, iterations: int) -> int:
    match = re.fullmatch(r"BENCH ([a-z0-9-]+) ([0-9]+) ([0-9]+) ([0-9]+)\s*", output)
    if not match:
        raise ValueError(f"malformed benchmark output: {output[:240]!r}")
    name, count, elapsed, checksum = match.groups()
    if name != case or int(count) != iterations:
        raise ValueError("benchmark case or iteration count differs from request")
    if int(checksum) != expected_checksum(case, iterations):
        raise ValueError(f"incorrect checksum: {checksum}, expected {expected_checksum(case, iterations)}")
    if int(elapsed) <= 0:
        raise ValueError("elapsed time must be positive")
    return int(elapsed)


def measure(cases, commands, iterations, repeat, warmup, *, execute=subprocess.run,
            timeout=60, on_row=None):
    rows = []
    for case in cases:
        cells = {name: {"ok": True, "samples_ns": [], "error": None} for name in RUNTIMES}
        # Rotate first runtime between samples; never execute competing timings together.
        for sample in range(warmup + repeat):
            offset = sample % len(RUNTIMES)
            for name in RUNTIMES[offset:] + RUNTIMES[:offset]:
                cell = cells[name]
                if not cell["ok"]:
                    continue
                try:
                    proc = execute(commands[name](case, iterations), text=True,
                                   capture_output=True, timeout=timeout, stdin=subprocess.DEVNULL)
                    if proc.returncode:
                        raise ValueError(f"process exited {proc.returncode}: {proc.stderr[-800:]}")
                    elapsed = parse_sample(proc.stdout, case, iterations)
                    if sample >= warmup:
                        cell["samples_ns"].append(elapsed)
                except (OSError, subprocess.TimeoutExpired, ValueError) as exc:
                    cell["ok"] = False
                    cell["error"] = str(exc)
        for cell in cells.values():
            cell["ok"] = cell["ok"] and len(cell["samples_ns"]) == repeat
            if cell["ok"]:
                stats = summarize(cell["samples_ns"])
                cell["median_ns_per_op"] = stats.median_ns / iterations
                cell["min_ns_per_op"] = stats.min_ns / iterations
                cell["max_ns_per_op"] = stats.max_ns / iterations
                cell["p95_ns_per_op"] = stats.p95_ns / iterations
                cell["stdev_ns_per_op"] = stats.stdev_ns / iterations
        row = {"case": case, "iterations": iterations,
               "expected_checksum": expected_checksum(case, iterations), "runtimes": cells}
        rows.append(row)
        if on_row:
            on_row(row)
    return rows


def report_passed(rows):
    return bool(rows) and all(set(row["runtimes"]) == set(RUNTIMES) and
                             all(cell["ok"] for cell in row["runtimes"].values()) for row in rows)


def speed_gate_passed(rows, baseline):
    """Require Monad's median to be strictly lower for every checked case."""
    if baseline not in RUNTIMES or baseline == "Monad" or not rows:
        return False
    return all(set(row["runtimes"]) == set(RUNTIMES) and
               row["runtimes"]["Monad"]["ok"] and row["runtimes"][baseline]["ok"] and
               row["runtimes"]["Monad"]["median_ns_per_op"] <
               row["runtimes"][baseline]["median_ns_per_op"] for row in rows)


def evaluate_speed_gates(rows, additional_baseline="Guile"):
    """Always enforce Guile; optionally require another baseline as well."""
    guile_passed = speed_gate_passed(rows, "Guile")
    additional_passed = (True if additional_baseline == "Guile" else
                         speed_gate_passed(rows, additional_baseline))
    return {"baseline": "Guile", "passed": guile_passed and additional_passed,
            "additional_baseline": (None if additional_baseline == "Guile"
                                    else additional_baseline),
            "additional_passed": additional_passed}


def format_row(row):
    cells = row["runtimes"]
    checks = " ".join("✓" if cells[name]["ok"] else "✗" for name in RUNTIMES)
    times = " | ".join(f"{cells[name]['median_ns_per_op']:10.1f}" if cells[name]["ok"]
                       else "      FAIL" for name in RUNTIMES)
    return f"[{checks}] {row['case']:19s} {times} ns/op"


def run_checked(command):
    proc = subprocess.run(command, text=True, capture_output=True, timeout=180)
    if proc.returncode:
        raise RuntimeError(f"{shlex.join(command)}\n{proc.stdout}\n{proc.stderr}")
    return proc.stdout.strip()


def build_drivers(directory, cc, emacs_include):
    directory.mkdir(parents=True, exist_ok=True)
    commands = [["make", "-C", str(EMBED), str(Path("build/libmonad-surface.a"))]]
    flags = [*shlex.split(cc), "-std=c11", "-O3", "-g", "-Wall", "-Wextra", "-Werror", "-pthread"]
    commands.append([*flags, "-I" + str(EMBED / "include"), str(HERE / "monad.c"),
                     str(EMBED / "build/libmonad-surface.a"), "-o", str(directory / "monad")])
    guile_flags = shlex.split(run_checked(["pkg-config", "--cflags", "--libs", "guile-3.0"]))
    commands.append([*flags, str(HERE / "guile.c"), *guile_flags, "-o", str(directory / "guile")])
    commands.append([*flags, "-fPIC", "-shared", "-I" + str(emacs_include),
                     str(HERE / "emacs.c"), "-o", str(directory / "emacs.so")])
    for command in commands:
        run_checked(command)
    return commands


def build_parser():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cases", nargs="*", choices=CASES)
    parser.add_argument("--iterations", type=int, default=10000)
    parser.add_argument("--repeat", type=int, default=5)
    parser.add_argument("--warmup", type=int, default=1)
    parser.add_argument("--require-faster-than", choices=("Guile", "Emacs Lisp"),
                        default="Guile",
                        help="always require Guile; also require this baseline (default: Guile)")
    parser.add_argument("--timeout", type=float, default=60)
    parser.add_argument("--output", type=Path, default=EMBED / "build/compare/results.json")
    parser.add_argument("--build-dir", type=Path, default=EMBED / "build/compare")
    parser.add_argument("--no-build", action="store_true")
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
    parser.add_argument("--emacs", default=os.environ.get("EMACS_BIN", "emacs"))
    parser.add_argument("--emacs-include", type=Path, default=Path("/usr/include"))
    return parser


def main():
    parser = build_parser()
    args = parser.parse_args()
    if args.iterations <= 0 or args.repeat <= 0 or args.warmup < 0 or args.timeout <= 0:
        parser.error("iterations/repeat/timeout must be positive; warmup must be nonnegative")
    directory = args.build_dir.resolve()
    try:
        build = [] if args.no_build else build_drivers(directory, args.cc, args.emacs_include)
    except (OSError, subprocess.TimeoutExpired, RuntimeError) as exc:
        print(f"benchmark build failed: {exc}", file=sys.stderr)
        return 2
    commands = {
        "Monad": lambda case, n: [str(directory / "monad"), case, str(n)],
        "Guile": lambda case, n: [str(directory / "guile"), case, str(n)],
        "Emacs Lisp": lambda case, n: [args.emacs, "--batch", "-Q", "--eval",
            f"(progn (module-load {json.dumps(str(directory / 'emacs.so'))}) "
            f"(princ (monad-compare-run {json.dumps(case)} {n})))"],
    }
    print("Checks: execution + checksum. Columns: Monad | Guile | Emacs Lisp.", flush=True)
    rows = measure(args.cases or CASES, commands, args.iterations, args.repeat, args.warmup,
                   timeout=args.timeout, on_row=lambda row: print(format_row(row), flush=True))
    for row in rows:
        for name, cell in row["runtimes"].items():
            if cell["error"]:
                print(f"{row['case']} / {name}: {cell['error']}", file=sys.stderr)
    versions = {}
    for name, command in (("cc", [*shlex.split(args.cc), "--version"]),
                          ("guile", ["guile", "--version"]),
                          ("emacs", [args.emacs, "--version"]),
                          ("revision", ["git", "-C", str(ROOT), "rev-parse", "HEAD"])):
        try:
            versions[name] = run_checked(command).splitlines()[0]
        except (OSError, RuntimeError, subprocess.TimeoutExpired) as exc:
            versions[name] = str(exc)
    hashes = hash_provenance_inputs()
    binaries = [directory / name for name in ("monad", "guile", "emacs.so")]
    hashes.update({str(path): hashlib.sha256(path.read_bytes()).hexdigest()
                   for path in binaries})
    cpu, cpu_source = cpu_identity()
    correctness_passed = report_passed(rows)
    speed_gate = evaluate_speed_gates(rows, args.require_faster_than)
    speed_passed = speed_gate["passed"]
    report = {"schema_version": 1,
              "passed": correctness_passed and speed_passed is not False,
              "correctness_passed": correctness_passed, "rows": rows,
              "speed_gate": speed_gate,
              "provenance": {"utc": datetime.now(timezone.utc).isoformat(),
                  "platform": platform.platform(), "machine": platform.machine(),
                  "cpu_identity": cpu, "cpu_identity_source": cpu_source,
                  "cpu_count": os.cpu_count(), "load_average": os.getloadavg() if hasattr(os, "getloadavg") else None,
                  "versions": versions, "build_commands": build, "sha256": hashes,
                  "build_environment": {key: os.environ.get(key) for key in
                      ("CC", "CFLAGS", "CPPFLAGS", "LDFLAGS", "LDLIBS", "BUILD_DIR")},
                  "warmup": args.warmup, "repeat": args.repeat, "sequential": True,
                  "scope": "runtime-only public C boundaries; setup excluded; native-call resolves monad_find_i64_function before timing then calls a registered typed host C function pointer (not a JIT-compiled Monad export), while Guile scm_call_1 and Emacs module funcall include dynamic value conversion; protected-call is a host callback identity; list-walk is 32 cells/op and list-walk-256 is 256 cells/op",
                  "api_paths": {case: API_PATHS[case] for case in (args.cases or CASES)},
                  "drivers": {name: commands[name]("pair-read", args.iterations) for name in RUNTIMES}}}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n")
    print(f"Report: {args.output}", flush=True)
    status = "passed" if speed_passed else "failed"
    guile_wins = sum(1 for row in rows if row["runtimes"].get("Monad", {}).get("ok") and
                     row["runtimes"].get("Guile", {}).get("ok") and
                     row["runtimes"]["Monad"]["median_ns_per_op"] <
                     row["runtimes"]["Guile"]["median_ns_per_op"])
    print(f"Strict speed gate vs Guile: {guile_wins}/{len(rows)} rows won ({status}).")
    if speed_gate["additional_baseline"]:
        print(f"Additional speed gate vs {speed_gate['additional_baseline']}: "
              f"{'passed' if speed_gate['additional_passed'] else 'failed'}.")
    return 0 if correctness_passed and speed_passed is not False else 1


if __name__ == "__main__":
    raise SystemExit(main())
