"""Static contracts for the make-facing benchmark command."""

from pathlib import Path
import importlib.machinery
import importlib.util
import sys
import unittest
from types import SimpleNamespace
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[3]


def load_make_frontend():
    loader = importlib.machinery.SourceFileLoader("monad_make_contracts", str(ROOT / "make"))
    spec = importlib.util.spec_from_loader(loader.name, loader)
    module = importlib.util.module_from_spec(spec)
    sys.modules[loader.name] = module
    loader.exec_module(module)
    return module


class BenchmarkCliContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.make = load_make_frontend()

    def test_benchmark_splits_native_and_language_frontends(self):
        make = self.make
        ctx = SimpleNamespace()
        with patch.object(make, "command_benchmark_compiler", return_value=11) as native, \
             patch.object(make, "command_bench", return_value=22) as language:
            self.assertEqual(make.command_benchmark(["compiler", "--repeat", "2"], ctx), 11)
            native.assert_called_once_with(["--repeat", "2"], ctx)
            native.reset_mock()

            self.assertEqual(make.command_benchmark(["language", "--repeat", "2"], ctx), 22)
            language.assert_called_once_with(["--repeat", "2"], ctx)
            language.reset_mock()

            native.return_value = 0
            self.assertEqual(make.command_benchmark(["--all"], ctx), 22)
            native.assert_called_once_with([], ctx)
            language.assert_called_once_with([], ctx)

    def test_benchmark_defaults_to_native_and_bench_remains_language_alias(self):
        make = self.make
        self.assertIs(make.COMMANDS["benchmark"].handler, make.command_benchmark)
        self.assertIs(make.COMMANDS["bench"].handler, make.command_bench)
        self.assertIn("compiler", make.COMMANDS["benchmark"].usage)
        self.assertIn("language", make.COMMANDS["benchmark"].usage)

    def test_bench_embedding_routes_to_checked_embedding_comparison(self):
        make = self.make
        with patch.object(make, "run_python_module", return_value=7) as runner, \
             patch.object(make, "build_project") as build:
            result = make.command_bench(["embedding", "integer-roundtrip", "--iterations", "1000"],
                                        SimpleNamespace(jobs=1))
        self.assertEqual(result, 7)
        runner.assert_called_once_with(
            "src.embed.bench.compare.compare", ["integer-roundtrip", "--iterations", "1000"])
        build.assert_not_called()

    def test_bench_help_names_embedding_scope_and_invocation(self):
        spec = self.make.COMMANDS["bench"]
        self.assertIn("embedding", spec.usage)
        self.assertTrue(any("resolved typed native-call path" in description
                            for _, description in spec.options))

    def test_make_registers_benchmark_frontend_and_release_default(self):
        frontend = (ROOT / "make").read_text(encoding="utf-8")
        self.assertIn('"bench", "Quality"', frontend)
        self.assertIn('run_python_module("src.tooling.benchmarks"', frontend)
        self.assertIn('run_python_module("src.embed.bench.compare.compare"', frontend)
        self.assertIn('mode = "perf" if perf_build else "release"', frontend)

    def test_native_objects_are_partitioned_by_build_mode(self):
        frontend = (ROOT / "make").read_text(encoding="utf-8")
        self.assertIn('BUILD_ROOT / "obj" / mode / kind / relative', frontend)
        self.assertIn('_object_path(source, \"compiler\", config.mode)', frontend)
        self.assertIn('_object_path(source, \"runtime\", config.mode)', frontend)
        self.assertIn('_object_path(source, \"embed\", config.mode)', frontend)
        self.assertIn('def _compile_signature(command: list[str], config: BuildConfig)', frontend)
        self.assertIn('def _action_signature(label: str, command: list[str], config: BuildConfig,', frontend)

    def test_compiler_exposes_structured_phase_timings(self):
        cli_h = (ROOT / "src" / "cli.h").read_text(encoding="utf-8")
        cli_c = (ROOT / "src" / "cli.c").read_text(encoding="utf-8")
        main_c = (ROOT / "src" / "main.c").read_text(encoding="utf-8")
        self.assertIn("bool timings", cli_h)
        self.assertIn('"--timings"', cli_c)
        self.assertIn('printf("[timing]\\t%s\\t%s\\t%llu\\n"', main_c)

    def test_hot_tree_alignment_uses_bounded_local_groups(self):
        frontend = load_make_frontend()
        self.assertEqual(frontend.PROFILE_TREE_ALIGN_MAX_DISTANCE, 10)
        ends = [7, 25, 28, 27, 30, 42, 46, 60]
        self.assertEqual(
            frontend._bounded_alignment_targets(
                ends, max_distance=frontend.PROFILE_TREE_ALIGN_MAX_DISTANCE
            ),
            [7, 30, 30, 30, 30, 46, 46, 60],
        )

    def test_hot_tree_layout_has_explicit_readability_limits(self):
        frontend = load_make_frontend()
        self.assertEqual(frontend.PROFILE_TREE_MAX_NODES, 18)
        self.assertEqual(frontend.PROFILE_TREE_MAX_DEPTH, 6)
        self.assertGreater(frontend.PROFILE_TREE_MIN_PERCENT, 0.0)
        self.assertGreater(frontend.PROFILE_TREE_MIN_TIME_SECONDS, 0.0)
        self.assertGreaterEqual(frontend.PROFILE_TREE_MIN_COLUMN_GAP, 2)
        self.assertLess(frontend.PROFILE_TREE_COMPACT_MIN_WIDTH, 80)


if __name__ == "__main__":
    unittest.main()
