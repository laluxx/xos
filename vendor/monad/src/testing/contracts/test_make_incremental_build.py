"""Contracts for the native incremental engine owned by ``./make``."""

from __future__ import annotations

import importlib.machinery
import importlib.util
import os
from pathlib import Path
import sys
import tempfile
import textwrap
import time
import unittest
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[3]


def load_make_tool():
    loader = importlib.machinery.SourceFileLoader(
        "monadc_make_incremental_contract", str(ROOT / "make"))
    spec = importlib.util.spec_from_loader(loader.name, loader)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


class FakeConfig:
    def __init__(self, compiler: Path, flags: list[str] | None = None) -> None:
        self.mode = "debug"
        self.cc = str(compiler)
        self.cppflags: list[str] = []
        self.common_cflags = list(flags or [])
        self.ffi_cflags: list[str] = []


class MakeIncrementalBuildTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.make = load_make_tool()

    def test_compiler_and_api_share_identical_object_actions(self):
        source = ROOT / "src" / "reader.c"
        compiler = self.make._object_path(source, "compiler", "debug")
        api = self.make._object_path(source, "compiler-api", "debug")
        self.assertEqual(compiler, api)

    def test_benchmark_command_uses_build_group(self):
        spec = self.make.COMMANDS["benchmark"]
        self.assertEqual(spec.group, "Build")

    def test_auto_jobs_obey_cpu_and_available_memory_limits(self):
        make = self.make
        with patch.dict(os.environ, {"MAKE_JOBS": "", "MAKE_JOB_MEMORY_MB": "1024"}):
            with (
                patch.object(make.os, "cpu_count", return_value=8),
                patch.object(make, "total_memory_bytes", return_value=64 * 1024**3),
                patch.object(make, "available_memory_bytes", return_value=64 * 1024**3),
            ):
                self.assertEqual(make.resolve_jobs(0)[0], 6)

            with (
                patch.object(make.os, "cpu_count", return_value=16),
                patch.object(make, "total_memory_bytes", return_value=64 * 1024**3),
                patch.object(make, "available_memory_bytes", return_value=5 * 1024**3),
            ):
                self.assertEqual(make.resolve_jobs(0)[0], 5)
    


    def test_compiler_profile_parses_native_timings_and_sampling_tree(self):
        make = self.make
        timing_text = "\n".join([
            "[timing]\ttests/demo.mon\twisp+parse\t600000000",
            "[timing]\ttests/demo.mon\tcodegen\t100000000",
            "[timing]\tcore/prelude/Data/List.mon\twisp+parse\t50000000",
        ])
        records = make._parse_compiler_timings(timing_text)
        self.assertEqual(len(records), 3)
        self.assertEqual(records[0].phase, "wisp+parse")

        functions_text = """
Functions sorted by metric: Exclusive Total CPU Time

Excl. Total   Incl. Total    Name
CPU           CPU
 sec.      %   sec.      %
0.100 100.00  0.100 100.00   <Total>
0.040  40.00  0.080  80.00   infer_expr
0.020  20.00  0.020  20.00   free
"""
        total, functions = make._parse_gprofng_functions(functions_text)
        self.assertEqual(total, 0.1)
        self.assertEqual([row.name for row in functions], ["infer_expr", "free"])

        tree_text = """
Functions Call Tree. Metric: Attributed Total CPU Time

Attr. Total    Name
CPU
 sec.      %
0.100 100.00   +-<Total>
0.090  90.00     +-main
0.080  80.00       +-compile
0.060  60.00         +-compile_one
0.040  40.00           +-infer_expr
"""
        tree = make._parse_gprofng_calltree(tree_text)
        self.assertIsNotNone(tree)
        self.assertEqual(tree.name, "compile")
        self.assertEqual(tree.children[0].name, "compile_one")

    def test_system_diagnostic_parsers_cover_time_strace_and_perf(self):
        make = self.make
        resources = make._parse_gnu_time_report(
            "MONAD_TIME|0.50|0.36|0.08|88%|12345|2|321|7|11|16|24\n"
        )
        self.assertIsNotNone(resources)
        self.assertAlmostEqual(resources.user_seconds, 0.36)
        self.assertAlmostEqual(resources.system_seconds, 0.08)
        self.assertEqual(resources.major_faults, 2)
        self.assertEqual(resources.involuntary_context_switches, 7)

        syscalls = make._parse_strace_summary("""
% time     seconds  usecs/call     calls    errors syscall
------ ----------- ----------- --------- --------- ----------------
 50.00    0.010000          10      1000           readlink
 30.00    0.006000          20       300        10 openat
 20.00    0.004000           4      1000           madvise
------ ----------- ----------- --------- --------- ----------------
100.00    0.020000           8      2300        10 total
""")
        self.assertEqual(syscalls.total_calls, 2300)
        self.assertEqual(syscalls.total_errors, 10)
        self.assertEqual([row.name for row in syscalls.records], ["readlink", "openat", "madvise"])

        counters, running_percent, event_runtime = make._parse_perf_stat("""
1000000;;cycles:u;100.00;100.00;;;;
750000;;instructions:u;100.00;100.00;;;;
50000;;branches:u;100.00;100.00;;;;
2500;;branch-misses:u;100.00;100.00;;;;
<not supported>;;LLC-loads:u;100.00;100.00;;;;
""")
        self.assertEqual(counters["cycles"], 1_000_000)
        self.assertEqual(counters["instructions"], 750_000)
        self.assertEqual(counters["branch_misses"], 2_500)
        self.assertNotIn("LLC_loads", counters)
        self.assertEqual(running_percent["cycles"], 100.0)
        self.assertEqual(event_runtime["cycles"], 100.0)

    @unittest.skipUnless(os.name == "posix", "POSIX resource accounting is unavailable")
    def test_posix_resource_fallback_keeps_cpu_kernel_panel_available(self):
        make = self.make
        proc, profile = make._collect_posix_resource_profile(
            [sys.executable, "-c", "sum(i * i for i in range(100000))"],
            cwd=ROOT,
            env=os.environ.copy(),
            timeout=10,
        )
        self.assertEqual(proc.returncode, 0)
        self.assertIsNotNone(profile)
        self.assertEqual(profile.backend, "POSIX getrusage")
        self.assertGreater(profile.wall_seconds, 0.0)
        self.assertGreaterEqual(profile.user_seconds, 0.0)
        self.assertGreaterEqual(profile.system_seconds, 0.0)

    def test_depfile_reader_handles_continuations_and_escaped_spaces(self):
        make = self.make
        with tempfile.TemporaryDirectory() as directory:
            workspace = Path(directory) / "workspace with spaces"
            workspace.mkdir()
            source = workspace / "unit file.c"
            header = workspace / "unit header.h"
            output = workspace / "unit file.o"
            depfile = workspace / "unit file.d"

            def escape_make_path(path: Path) -> str:
                return str(path).replace(" ", "\\ ")

            depfile.write_text(
                f"{escape_make_path(output)}: \\\n"
                f" {escape_make_path(source)} \\\n"
                f" {escape_make_path(header)}\n"
                f"{escape_make_path(header)}:\n"
            )
            self.assertEqual(make._read_depfile(depfile), [str(source), str(header)])

    def test_depfiles_and_command_signatures_drive_precise_rebuilds(self):
        make = self.make
        old_root, old_build = make.ROOT, make.BUILD_ROOT
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            build = root / "build"
            src = root / "src"
            src.mkdir()
            source = src / "unit.c"
            header = src / "unit.h"
            unrelated = src / "unrelated.h"
            source.write_text('#include "unit.h"\nint unit(void) { return VALUE; }\n')
            header.write_text("#define VALUE 1\n")
            unrelated.write_text("#define UNRELATED 1\n")

            compiler = root / "fakecc.py"
            compiler.write_text(textwrap.dedent("""\
                #!/usr/bin/env python3
                import pathlib
                import sys

                if "--version" in sys.argv:
                    print("fakecc 1.0")
                    raise SystemExit(0)
                args = sys.argv[1:]
                output = pathlib.Path(args[args.index("-o") + 1])
                depfile = pathlib.Path(args[args.index("-MF") + 1])
                target = args[args.index("-MQ") + 1]
                source = pathlib.Path(next(arg for arg in args if arg.endswith(".c")))
                header = source.with_suffix(".h")
                output.write_text("object " + " ".join(args))
                deps = [source]
                if header.exists():
                    deps.append(header)
                depfile.write_text(target + ": " + " ".join(str(path) for path in deps) + "\\n")
                """))
            compiler.chmod(0o755)

            make.ROOT, make.BUILD_ROOT = root, build
            make.UI.color = False
            try:
                unit = make.CompileUnit(source, "compiler")
                first = make.BuildProfile("debug", 1)
                make._compile_units([unit], FakeConfig(compiler), jobs=1, profile=first)
                self.assertEqual(first.compiled_units, 1)

                cached = make.BuildProfile("debug", 1)
                make._compile_units([unit], FakeConfig(compiler), jobs=1, profile=cached)
                self.assertEqual(cached.compiled_units, 0)
                self.assertEqual(cached.cache_hits, 1)

                # An unrelated header is no longer a global invalidation key.
                now = time.time_ns() + 2_000_000_000
                os.utime(unrelated, ns=(now, now))
                unrelated_probe = make.BuildProfile("debug", 1)
                make._compile_units([unit], FakeConfig(compiler), jobs=1,
                                    profile=unrelated_probe)
                self.assertEqual(unrelated_probe.compiled_units, 0)

                # A real depfile dependency invalidates exactly this action.
                now = time.time_ns() + 3_000_000_000
                os.utime(header, ns=(now, now))
                dependency_probe = make.BuildProfile("debug", 1)
                make._compile_units([unit], FakeConfig(compiler), jobs=1,
                                    profile=dependency_probe)
                self.assertEqual(dependency_probe.compiled_units, 1)

                # Compiler flags are part of the action signature even when all
                # source/dependency mtimes are otherwise unchanged.
                flag_probe = make.BuildProfile("debug", 1)
                make._compile_units(
                    [unit], FakeConfig(compiler, ["-DCHANGED=1"]), jobs=1,
                    profile=flag_probe,
                )
                self.assertEqual(flag_probe.compiled_units, 1)
            finally:
                make.ROOT, make.BUILD_ROOT = old_root, old_build


if __name__ == "__main__":
    unittest.main()
