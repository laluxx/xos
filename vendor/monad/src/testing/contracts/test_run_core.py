import os
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest import mock


ROOT = Path(__file__).resolve().parents[3]


def load_core_runner():
    from src.testing import core_runner
    return core_runner


class CoreRunnerDiscoveryTests(unittest.TestCase):
    def test_primary_diagnostic_recognizes_registered_error_records(self):
        runner_mod = load_core_runner()
        self.assertTrue(
            runner_mod.is_primary_diagnostic(
                "case.mon:2:2: error[MON-00034]: unknown superclass"
            )
        )
        self.assertTrue(
            runner_mod.is_primary_diagnostic(
                "internal compiler error[MON-90016]: native emission failed"
            )
        )
        self.assertFalse(
            runner_mod.is_primary_diagnostic(
                "case.mon:2:2: warning[MON-02001]: unused binding"
            )
        )

    def test_core_run_keeps_link_state_out_of_checkout_root(self):
        runner_mod = load_core_runner()
        if not runner_mod.MONAD.is_file():
            self.skipTest("compiler binary is unavailable")
        with tempfile.TemporaryDirectory() as td:
            work = Path(td)
            core = work / "core"
            core.mkdir()
            module = core / "Probe.mon"
            module.write_text(
                "module Probe []\ntests\n  assert-eq 1 1 \"probe\"\n",
                encoding="utf-8",
            )
            with mock.patch.object(runner_mod, "ROOT", work), \
                 mock.patch.object(runner_mod, "CORE_ROOT", core):
                result = runner_mod.run_module(module)
            self.assertTrue(result.passed, result.output)
            self.assertFalse((work / "Probe_test.mldstate").exists())

    def test_monad_core_resolves_builtin_from_syntax_source_before_install(self):
        runner_mod = load_core_runner()
        if not runner_mod.MONAD.is_file():
            self.skipTest("compiler binary is unavailable")
        with tempfile.TemporaryDirectory() as td:
            work = Path(td)
            core = work / "core"
            builtin = core / "Syntax" / "Agda" / "Builtin"
            builtin.mkdir(parents=True)
            (core / "prelude").mkdir()
            (builtin / "Bool.mon").write_text(
                "module Builtin.Bool [local-bool-value]\n"
                "define local-bool-value :: Int\n"
                "  42\n",
                encoding="utf-8",
            )
            consumer = work / "Consumer.mon"
            consumer.write_text(
                "import Builtin.Bool\n"
                "module Consumer []\n\n"
                "tests\n"
                "  assert-eq local-bool-value 42 "
                "\"workspace Core source wins over installed Core\"\n",
                encoding="utf-8",
            )
            env = os.environ.copy()
            env["MONAD_CORE"] = str(core)
            env["HOME"] = str(work / "home")

            result = subprocess.run(
                [str(runner_mod.MONAD), "test", str(consumer)],
                cwd=work,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )

        self.assertEqual(result.returncode, 0, result.stdout)

    def test_primitive_core_bootstrap_does_not_load_the_full_prelude(self):
        runner_mod = load_core_runner()
        if not runner_mod.MONAD.is_file():
            self.skipTest("compiler binary is unavailable")
        with tempfile.TemporaryDirectory() as td:
            work = Path(td)
            core = work / "core"
            prelude = core / "prelude"
            prelude.mkdir(parents=True)
            (prelude / "Poison.mon").write_text(
                "module Poison []\n"
                "define poison :: Int\n"
                "  \"not an integer\"\n",
                encoding="utf-8",
            )
            primitive = core / "Primitive.mon"
            primitive.write_text(
                "module Primitive []\n\n"
                "tests\n"
                "  assert-eq (+ 20 22) 42 "
                "\"primitive bootstrap is independent of the prelude\"\n",
                encoding="utf-8",
            )
            env = os.environ.copy()
            env["MONAD_CORE"] = str(core)
            env["HOME"] = str(work / "home")

            result = subprocess.run(
                [str(runner_mod.MONAD), "test", str(primitive)],
                cwd=work,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )

        self.assertEqual(result.returncode, 0, result.stdout)

    def test_core_run_does_not_rewrite_source_progress_cookie(self):
        runner_mod = load_core_runner()
        if not runner_mod.MONAD.is_file():
            self.skipTest("compiler binary is unavailable")
        with tempfile.TemporaryDirectory() as td:
            work = Path(td)
            core = work / "core"
            core.mkdir()
            module = core / "Cookie.mon"
            source = (
                "module Cookie []\n\n"
                "tests [0/0]\n"
                "  assert-eq 1 1 \"cookie remains source metadata\"\n"
            )
            module.write_text(source, encoding="utf-8")
            with mock.patch.object(runner_mod, "ROOT", work), \
                 mock.patch.object(runner_mod, "CORE_ROOT", core):
                result = runner_mod.run_module(module)
            self.assertTrue(result.passed, result.output)
            self.assertEqual(module.read_text(encoding="utf-8"), source)

    def test_parallel_workspaces_isolate_dependency_tests_across_modules(self):
        runner_mod = load_core_runner()
        if not runner_mod.MONAD.is_file():
            self.skipTest("compiler binary is unavailable")
        with tempfile.TemporaryDirectory() as td:
            work = Path(td)
            core = work / "core"
            core.mkdir()
            dependency = core / "Dependency.mon"
            dependency.write_text(
                "module Dependency [answer]\n"
                "define answer :: Int\n"
                "  42\n\n"
                "tests\n"
                "  assert-eq 1 2 \"dependency tests must stay disabled\"\n",
                encoding="utf-8",
            )
            active = core / "Active.mon"
            active.write_text(
                "import Dependency\n"
                "module Active []\n\n"
                "tests\n"
                "  assert-eq answer 42 \"active module test runs\"\n",
                encoding="utf-8",
            )
            followup = core / "Followup.mon"
            followup.write_text(
                "import Dependency\n"
                "module Followup []\n\n"
                "tests\n"
                "  assert-eq answer 42 \"shared dependency cache remains valid\"\n",
                encoding="utf-8",
            )

            with mock.patch.object(runner_mod, "ROOT", work), \
                 mock.patch.object(runner_mod, "CORE_ROOT", core):
                results = runner_mod.run_modules(
                    [active, followup],
                    jobs=2,
                    name_width=len("core/Followup.mon"),
                )

        self.assertEqual([result.passed for result in results], [True, True])

    def test_serial_workspace_does_not_reuse_test_module_as_dependency(self):
        runner_mod = load_core_runner()
        if not runner_mod.MONAD.is_file():
            self.skipTest("compiler binary is unavailable")
        with tempfile.TemporaryDirectory() as td:
            work = Path(td)
            core = work / "core"
            core.mkdir()
            owner = core / "DefaultOwner.mon"
            owner.write_text(
                "module DefaultOwner [Step step twice]\n\n"
                "define advance :: Int -> Int\n"
                "  x -> x + 10\n\n"
                "class Step a where\n"
                "  step :: a -> a\n"
                "  twice :: a -> a\n"
                "    x -> advance (step x)\n\n"
                "instance Step Int\n"
                "  step x -> x + 1\n\n"
                "tests\n"
                "  assert-eq (twice 1) 12 \"owner default method\"\n",
                encoding="utf-8",
            )
            consumer = core / "Consumer.mon"
            consumer.write_text(
                "import DefaultOwner\n"
                "module Consumer []\n\n"
                "tests\n"
                "  assert-eq (twice 1) 12 \"imported private helper capture\"\n",
                encoding="utf-8",
            )

            with mock.patch.object(runner_mod, "ROOT", work), \
                 mock.patch.object(runner_mod, "CORE_ROOT", core):
                results = runner_mod.run_modules(
                    [owner, consumer],
                    jobs=1,
                    name_width=len("core/DefaultOwner.mon"),
                )

        self.assertEqual([result.passed for result in results], [True, True])

    def test_rejection_contract_requires_fixture_semantic_error(self):
        runner_mod = load_core_runner()
        if not runner_mod.MONAD.is_file():
            self.skipTest("compiler binary is unavailable")
        cases = (
            ("define wrong :: Int -> Int\n  x -> \"bad\"\n", True),
            ("define correct :: Int -> Int\n  x -> x\n", False),
            ("(define broken\n", False),
            ("import Dependency\n", False),
        )
        for source, expected in cases:
            with self.subTest(source=source), tempfile.TemporaryDirectory() as td:
                work = Path(td)
                core = work / "core"
                core.mkdir()
                module = core / "Reject.mon"
                module.write_text("module Reject []\n" + source, encoding="utf-8")
                (core / "Dependency.mon").write_text(
                    "module Dependency []\n"
                    "define wrong :: Int -> Int\n  x -> \"bad\"\n",
                    encoding="utf-8",
                )
                with mock.patch.object(runner_mod, "ROOT", work), \
                     mock.patch.object(runner_mod, "CORE_ROOT", core), \
                     mock.patch.object(runner_mod, "EXPECTED_REJECTIONS", {
                         "Reject.mon": r"error\[MON-(?:00092|00495)\]",
                     }):
                    result = runner_mod.run_module(module)
                self.assertEqual(result.passed, expected, result.output)

    def test_cleanup_preserves_every_preexisting_artifact_candidate(self):
        runner_mod = load_core_runner()
        with tempfile.TemporaryDirectory() as td:
            core = Path(td) / "core"
            module = core / "Math.mon"
            source_directory = core / "Math"
            source_directory.mkdir(parents=True)
            module.write_text("module Math\n", encoding="utf-8")
            sentinel = source_directory / "Angle.mon"
            sentinel.write_text("module Math.Angle\n", encoding="utf-8")

            before = runner_mod.artifact_snapshot(module)
            runner_mod.cleanup_artifacts(module, before)

            self.assertTrue(sentinel.exists())

    def test_discovery_includes_compile_only_modules_and_ignores_editor_locks(self):
        runner_mod = load_core_runner()
        with tempfile.TemporaryDirectory() as td:
            core = Path(td) / "core"
            core.mkdir()
            compile_only = core / "CompileOnly.mon"
            compile_only.write_text(
                "(module CompileOnly [])\n",
                encoding="utf-8",
            )
            real_module = core / "List.mon"
            real_module.write_text("(module List [])\n\ntests\n  assert-eq 1 1 \"sentinel\"\n", encoding="utf-8")
            (core / ".#List.mon").symlink_to("missing-lock-target")

            original_core_root = runner_mod.CORE_ROOT
            runner_mod.CORE_ROOT = core
            try:
                modules = runner_mod.discover_modules()
            finally:
                runner_mod.CORE_ROOT = original_core_root

        self.assertEqual(modules, [compile_only, real_module])

    def test_assertion_count_ignores_assertions_outside_test_drawer(self):
        runner_mod = load_core_runner()
        with tempfile.TemporaryDirectory() as td:
            module = Path(td) / "Count.mon"
            module.write_text(
                "assert-eq 1 1 \"not a test\"\n"
                "tests\n"
                "  assert-eq 2 2 \"first\"\n"
                "  ;; assert-eq 3 3 \"comment\"\n"
                "  (assert-eq 4 4 \"second\")\n"
                "define after :: Int\n"
                "  5\n",
                encoding="utf-8",
            )

            count = runner_mod.count_assertions(module)

        self.assertEqual(count, 2)

    def test_discovery_and_materialization_include_nested_source_modules(self):
        runner_mod = load_core_runner()
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            core = root / "core"
            core.mkdir()
            active = core / "Active.mon"
            active.write_text(
                "module Active\n\ntests\n  assert-eq 1 1 \"active\"\n",
                encoding="utf-8",
            )
            nested_module = core / "core" / "Nested.mon"
            nested_module.parent.mkdir()
            nested_module.write_text(
                "module Nested\n\ntests\n  assert-eq 2 2 \"nested\"\n",
                encoding="utf-8",
            )
            output = root / "materialized"

            with mock.patch.object(runner_mod, "CORE_ROOT", core), \
                    mock.patch.dict(
                        runner_mod.os.environ, {"MONAD_CORE_TEST_FILTER": ""}
                    ):
                modules = runner_mod.discover_modules()
                runner_mod.materialize_core_tree(
                    output, active_test=Path("Active.mon")
                )
                self.assertEqual(modules, [active, nested_module])
                self.assertTrue(
                    (output / "Active.mon").exists(),
                    f"materialized files: {sorted(str(path.relative_to(output)) for path in output.rglob('*'))}",
                )
                self.assertTrue((output / "core" / "Nested.mon").exists())

    def test_materialize_requires_balanced_test_drawers(self):
        runner_mod = load_core_runner()
        with tempfile.TemporaryDirectory() as td:
            module = Path(td) / "Balanced.mon"
            module.write_text(
                "(module Balanced [])\n\n"
                "tests\n"
                "  :registration:\n"
                "  assert-eq 1 1 \"ok\"\n"
                "  :registration:\n",
                encoding="utf-8",
            )

            materialized = runner_mod.materialize_test_source(module)

        self.assertIn('(assert-eq 1 1 "ok")', materialized)

    def test_materialize_accepts_progress_cookie_on_tests_heading(self):
        runner_mod = load_core_runner()
        with tempfile.TemporaryDirectory() as td:
            module = Path(td) / "Cookie.mon"
            module.write_text(
                "(module Cookie [])\n\n"
                "tests [0/0]\n"
                "  assert-eq 1 1 \"one\"\n"
                "  assert-eq 2 2 \"two\"\n",
                encoding="utf-8",
            )

            materialized = runner_mod.materialize_test_source(module)

        self.assertIn('(assert-eq 1 1 "one")', materialized)
        self.assertIn('(assert-eq 2 2 "two")', materialized)

    def test_materialize_preserves_multiline_type_annotations_inside_drawers(self):
        runner_mod = load_core_runner()
        with tempfile.TemporaryDirectory() as td:
            module = Path(td) / "Annotated.mon"
            module.write_text(
                "(module Annotated [])\n\ntests\n"
                "  :annotations:\n"
                "  (assert-eq value\n"
                "    (identity value\n"
                "      :: Mat 2 2 GF3))\n"
                '    "typed matrix")\n'
                "  :annotations:\n",
                encoding="utf-8",
            )
            materialized = runner_mod.materialize_test_source(module)

        self.assertIn(":: Mat 2 2 GF3))", materialized)
        self.assertNotIn(":annotations:", materialized)

    def test_materialize_ignores_test_section_labels(self):
        runner_mod = load_core_runner()
        with tempfile.TemporaryDirectory() as td:
            module = Path(td) / "SectionLabels.mon"
            module.write_text(
                "(module SectionLabels [])\n\n"
                "tests\n"
                "  :open-state\n"
                "    assert-eq 1 1 \"open\"\n"
                "  :certification\n"
                "    assert-eq 2 2 \"certified\"\n",
                encoding="utf-8",
            )
            materialized = runner_mod.materialize_test_source(module)

        self.assertIn('(assert-eq 1 1 "open")', materialized)
        self.assertIn('(assert-eq 2 2 "certified")', materialized)
        self.assertNotIn(":open-state", materialized)
        self.assertNotIn(":certification", materialized)

    def test_materialize_rejects_malformed_test_drawers(self):
        runner_mod = load_core_runner()
        for marker in (":registration:extra", ":registration::"):
            with self.subTest(marker=marker), tempfile.TemporaryDirectory() as td:
                module = Path(td) / "Malformed.mon"
                module.write_text(
                    "(module Malformed [])\n\ntests\n  " + marker + "\n",
                    encoding="utf-8",
                )
                with self.assertRaisesRegex(ValueError, "invalid test drawer marker"):
                    runner_mod.materialize_test_source(module)

    def test_materialized_tree_runs_only_the_selected_modules_tests(self):
        runner_mod = load_core_runner()
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            core = root / "core"
            output = root / "materialized"
            core.mkdir()
            active = core / "Active.mon"
            dependency = core / "Dependency.mon"
            active.write_text(
                "module Active\n\ntests\n  assert-eq 1 1 \"active\"\n",
                encoding="utf-8",
            )
            dependency.write_text(
                "module Dependency\n\ntests\n  assert-eq 2 2 \"dependency\"\n",
                encoding="utf-8",
            )

            original_core_root = runner_mod.CORE_ROOT
            runner_mod.CORE_ROOT = core
            try:
                runner_mod.materialize_core_tree(output, Path("Active.mon"))
            finally:
                runner_mod.CORE_ROOT = original_core_root

            active_text = (output / "Active.mon").read_text(encoding="utf-8")
            dependency_text = (output / "Dependency.mon").read_text(encoding="utf-8")

        self.assertIn('assert-eq 1 1 "active"', active_text)
        self.assertNotIn("tests", dependency_text)
        self.assertNotIn("dependency", dependency_text)

    def test_materialize_skips_module_build_artifacts(self):
        runner_mod = load_core_runner()
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            core = root / "core"
            output = root / "materialized"
            core.mkdir()
            module = core / "Modal.mon"
            module.write_text("module Modal\n", encoding="utf-8")
            generated_test = core / "Modal_test"
            generated_object = core / "Modal.o"
            resource = core / "assets" / "Relation.s"
            resource.parent.mkdir()
            generated_test.write_text("executable", encoding="utf-8")
            generated_object.write_text("object", encoding="utf-8")
            resource.write_text("shipped resource", encoding="utf-8")

            with mock.patch.object(runner_mod, "CORE_ROOT", core):
                runner_mod.materialize_core_tree(output)

            self.assertFalse((output / "Modal_test").exists())
            self.assertFalse((output / "Modal.o").exists())
            self.assertEqual(
                (output / "assets" / "Relation.s").read_text(encoding="utf-8"),
                "shipped resource",
            )

    def test_update_test_cookies_rewrites_existing_heading_counts(self):
        runner_mod = load_core_runner()
        with tempfile.TemporaryDirectory() as td:
            module = Path(td) / "Cookie.mon"
            module.write_text(
                "(module Cookie [])\n\n"
                "tests [0/0]\n"
                "  assert-eq 1 1 \"one\"\n"
                "  assert-eq 2 2 \"two\"\n",
                encoding="utf-8",
            )

            changed = runner_mod.update_test_cookies(module)
            text = module.read_text(encoding="utf-8")

        self.assertTrue(changed)
        self.assertIn("tests [2/2]", text)

    def test_update_test_cookies_leaves_plain_tests_heading_alone(self):
        runner_mod = load_core_runner()
        with tempfile.TemporaryDirectory() as td:
            module = Path(td) / "Plain.mon"
            original = (
                "(module Plain [])\n\n"
                "tests\n"
                "  assert-eq 1 1 \"one\"\n"
            )
            module.write_text(original, encoding="utf-8")

            changed = runner_mod.update_test_cookies(module)
            text = module.read_text(encoding="utf-8")

        self.assertFalse(changed)
        self.assertEqual(text, original)

    def test_materialize_rejects_unclosed_test_drawers(self):
        runner_mod = load_core_runner()
        with tempfile.TemporaryDirectory() as td:
            module = Path(td) / "Unbalanced.mon"
            module.write_text(
                "(module Unbalanced [])\n\n"
                "tests\n"
                "  :registration:\n"
                "  assert-eq 1 1 \"not closed\"\n",
                encoding="utf-8",
            )

            with self.assertRaisesRegex(ValueError, "unclosed test drawer"):
                runner_mod.materialize_test_source(module)

    def test_active_core_modules_have_balanced_test_drawers(self):
        runner_mod = load_core_runner()
        for module in runner_mod.discover_modules():
            with self.subTest(module=str(module.relative_to(ROOT))):
                runner_mod.materialize_test_source(module)

if __name__ == "__main__":
    unittest.main()
