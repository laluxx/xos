"""Bootstrap orchestration contracts; mocked compilers are not self-hosting evidence."""

from contextlib import redirect_stderr, redirect_stdout
import io
import json
from pathlib import Path
import subprocess
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from src.testing.contracts.test_make_incremental_build import load_make_tool


class MakeBootstrapTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.make = load_make_tool()

    def run_bootstrap(self, args, *, bad_program=False, omit_binary=False,
                      accept_invalid=False, missing_entry=False,
                      hung_program=False, failed_check=False,
                      missing_dependency=False, omit_unrelated_root=False):
        make = self.make
        with tempfile.TemporaryDirectory(prefix="monadc-bootstrap-contract-") as td:
            root = Path(td)
            build = root / "build"
            for relative in (*make.BOOTSTRAP_INPUTS, make.BOOTSTRAP_STAGE0_TEST,
                             make.BOOTSTRAP_STAGE1_ENTRY):
                source = root / relative
                source.parent.mkdir(parents=True, exist_ok=True)
                source.write_text("module Main\n", encoding="utf-8")
            if missing_entry:
                (root / make.BOOTSTRAP_STAGE1_ENTRY).unlink()
            if missing_dependency:
                (root / make.BOOTSTRAP_STAGE1_ENTRY).write_text(
                    "module Main\nimport Compiler.MissingDependency\n", encoding="utf-8")
            if omit_unrelated_root:
                (root / make.BOOTSTRAP_INPUTS[0]).unlink()
            host = build / "bin" / make.executable_name("monad")
            host.parent.mkdir(parents=True)
            host.write_text("stage zero fixture\n")
            host.chmod(0o755)
            calls = []

            def run(argv, **kwargs):
                calls.append(list(argv))
                status = 0
                if len(argv) > 1 and argv[1] == "check" and failed_check:
                    status = 1
                elif "-o" in argv:
                    source = Path(argv[1])
                    target = Path(argv[argv.index("-o") + 1])
                    if source.stem == "Unsupported":
                        status = 0 if accept_invalid else 2
                    elif not omit_binary:
                        target.parent.mkdir(parents=True, exist_ok=True)
                        target.write_text("mock artifact\n")
                        target.chmod(0o755)
                elif len(argv) == 1:
                    if hung_program:
                        raise subprocess.TimeoutExpired(argv, kwargs.get("timeout", 10))
                    status = {"Constant": 42, "Call": 23}.get(Path(argv[0]).stem, 0)
                    if bad_program:
                        status += 1
                return subprocess.CompletedProcess(argv, status, "", "")

            with (patch.object(make, "ROOT", root),
                  patch.object(make, "BUILD_ROOT", build),
                  patch.object(make.subprocess, "run", side_effect=run),
                  redirect_stdout(io.StringIO()), redirect_stderr(io.StringIO())):
                status = make.command_bootstrap(args, SimpleNamespace(jobs=1))
            result_paths = list((build / "bootstrap").glob("*/result.json"))
            self.assertEqual(len(result_paths), 1)
            result = json.loads(result_paths[0].read_text())
            commands = json.loads(result_paths[0].with_name("commands.json").read_text())
            return status, result, commands, calls

    def test_stage_one_builds_and_executes_compiled_canaries(self):
        status, result, commands, _ = self.run_bootstrap(["--until", "stage1"])
        self.assertEqual(status, 0, result)
        self.assertEqual(result["stages"]["stage1"]["status"], "built-and-smoke-tested")
        self.assertEqual(result["stages"]["stage2"]["status"], "not-reached")
        names = {command["name"] for command in commands}
        self.assertIn("stage1-build", names)
        self.assertIn("stage1-run-Constant", names)
        self.assertIn("stage1-run-Call", names)
        build = next(command for command in commands if command["name"] == "stage1-build")
        self.assertIn("src/embed/include", build["env_overrides"]["CPATH"])
        self.assertTrue(build["env_overrides"]["MONAD_RUNTIME_LIB"].endswith(
            "/build/lib/libmonad.a"))

    def test_default_rebuild_uses_stage_one_and_tests_stage_two(self):
        status, result, commands, _ = self.run_bootstrap([])
        self.assertEqual(status, 0, result)
        self.assertEqual(result["stages"]["stage2"]["status"], "built-and-smoke-tested")
        by_name = {command["name"]: command for command in commands}
        first = by_name["stage1-build"]["argv"]
        second = by_name["stage2-build"]["argv"]
        self.assertEqual(first[1], second[1], "Both stages must compile the same source")
        self.assertEqual(second[0], first[-1], "Stage one must perform the rebuild")
        self.assertIn("stage2-run-Call", by_name)

    def test_wrong_generated_program_result_prevents_self_rebuild(self):
        status, result, commands, _ = self.run_bootstrap([], bad_program=True)
        self.assertNotEqual(status, 0)
        self.assertEqual(result["stages"]["stage1"]["status"], "failed")
        self.assertEqual(result["stages"]["stage2"]["status"], "not-reached")
        self.assertNotIn("stage2-build", {command["name"] for command in commands})

    def test_zero_exit_without_compiler_artifact_is_failure(self):
        status, result, _, _ = self.run_bootstrap([], omit_binary=True)
        self.assertNotEqual(status, 0)
        self.assertEqual(result["stages"]["stage1"]["status"], "failed")
        self.assertEqual(result["stages"]["stage2"]["status"], "not-reached")

    def test_compiler_must_reject_unsupported_source(self):
        status, result, _, _ = self.run_bootstrap([], accept_invalid=True)
        self.assertNotEqual(status, 0)
        self.assertEqual(result["stages"]["stage1"]["status"], "failed")

    def test_nonterminating_generated_program_is_recorded_as_failure(self):
        status, result, commands, _ = self.run_bootstrap([], hung_program=True)
        self.assertNotEqual(status, 0)
        self.assertEqual(result["stages"]["stage1"]["status"], "failed")
        execution = next(command for command in commands
                         if command["name"] == "stage1-run-Constant")
        self.assertEqual(execution["returncode"], 124)
        self.assertEqual(execution["timeout_seconds"], 10)

    def test_failed_source_check_blocks_compiler_construction(self):
        status, result, commands, _ = self.run_bootstrap([], failed_check=True)
        self.assertNotEqual(status, 0)
        self.assertEqual(result["stages"]["stage0"]["status"], "built-and-smoke-tested")
        self.assertEqual(result["stages"]["stage1"]["status"], "blocked")
        self.assertNotIn("stage1-build", {command["name"] for command in commands})

    def test_missing_entry_is_blocked_with_actual_input_name(self):
        status, result, commands, _ = self.run_bootstrap([], missing_entry=True)
        self.assertNotEqual(status, 0)
        self.assertEqual(result["stages"]["stage1"]["status"], "blocked")
        self.assertIn(self.make.BOOTSTRAP_STAGE1_ENTRY,
                      " ".join(result["stages"]["stage1"]["reasons"]))
        self.assertNotIn("stage1-build", {command["name"] for command in commands})

    def test_reports_missing_transitive_import_before_compiler_construction(self):
        status, result, commands, _ = self.run_bootstrap([], missing_dependency=True)
        self.assertNotEqual(status, 0)
        self.assertEqual(result["stages"]["stage1"]["status"], "blocked")
        reasons = " ".join(result["stages"]["stage1"]["reasons"])
        self.assertIn("Compiler.MissingDependency", reasons)
        self.assertIn(self.make.BOOTSTRAP_STAGE1_ENTRY, reasons)
        self.assertNotIn("stage1-build", {command["name"] for command in commands})

    def test_existing_entry_does_not_require_unrelated_diagnostic_roots(self):
        status, result, _, _ = self.run_bootstrap(
            ["--until", "stage1"], omit_unrelated_root=True)
        self.assertEqual(status, 0, result)
        self.assertEqual(result["stages"]["stage1"]["status"], "built-and-smoke-tested")

    def test_source_inventory_resolves_builtin_alias_paths_and_tracks_edits(self):
        with tempfile.TemporaryDirectory(prefix="monadc-bootstrap-imports-") as td:
            root = Path(td)
            entry = root / "core" / "Main.mon"
            builtin = root / "core" / "Syntax" / "Agda" / "Builtin" / "Nat.mon"
            builtin.parent.mkdir(parents=True)
            entry.write_text("module Main\nimport Builtin.Nat\n", encoding="utf-8")
            builtin.write_text("module Builtin.Nat\n", encoding="utf-8")
            with patch.object(self.make, "ROOT", root):
                before = self.make.bootstrap_source_inventory(("core/Main.mon",))
                builtin.write_text("module Builtin.Nat\nimport Missing.Source\n", encoding="utf-8")
                after = self.make.bootstrap_source_inventory(("core/Main.mon",))
            self.assertEqual(before["missing_imports"], [])
            self.assertEqual(len(before["files"]), 2)
            self.assertNotEqual(before["files"][0]["sha256"], after["files"][0]["sha256"])
            self.assertEqual(after["missing_imports"], [{
                "module": "Missing.Source",
                "imported_by": ["core/Syntax/Agda/Builtin/Nat.mon"],
            }])


if __name__ == "__main__":
    unittest.main()
