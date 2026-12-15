"""Make test families remain independently selectable."""

from pathlib import Path
import importlib.machinery
import importlib.util
import sys
import unittest


ROOT = Path(__file__).resolve().parents[3]


def load_make_tool():
    loader = importlib.machinery.SourceFileLoader(
        "monadc_make_tar_contract", str(ROOT / "make"))
    spec = importlib.util.spec_from_loader(loader.name, loader)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


class MakeTestRoutingTests(unittest.TestCase):
    def test_python_frontend_is_the_only_build_driver(self):
        self.assertTrue((ROOT / "make").exists())
        self.assertFalse((ROOT / "Makefile").exists())
        self.assertIn("COMMAND_SPECS", (ROOT / "make").read_text(encoding="utf-8"))

    def test_native_compile_plan_honors_parallel_jobs(self):
        frontend = (ROOT / "make").read_text(encoding="utf-8")
        self.assertIn("ThreadPoolExecutor", frontend)
        self.assertIn("max_workers=max(1, jobs)", frontend)
        self.assertIn("_bounded_parallel_map", frontend)
        self.assertIn("MAKE_COMPILE_QUEUE_MULTIPLIER", frontend)

    def test_compact_short_jobs_option_is_supported(self):
        frontend = (ROOT / "make").read_text(encoding="utf-8")
        self.assertIn('arg.startswith("-j")', frontend)

    def test_llm_handoff_discovers_the_working_tree_instead_of_an_allowlist(self):
        frontend = (ROOT / "make").read_text(encoding="utf-8")
        self.assertNotIn("SOURCE_PACKAGE_REQUIRED", frontend)
        self.assertIn('"ls-files", "-z", "--cached"', frontend)
        self.assertIn('"ls-files", "-z", "--others", "--exclude-standard"', frontend)
        self.assertIn("def workspace_paths", frontend)
        self.assertIn("def run_patch", frontend)

    def test_llm_handoff_accepts_ast_goldens_and_excludes_generated_interfaces(self):
        make_tool = load_make_tool()
        paths = set(make_tool.workspace_paths(ROOT))

        # Generated .mqti interfaces are excluded, while every checked-in JSON
        # golden that is actually present in tests/ remains authored handoff data.
        self.assertFalse(any(path.endswith(".mqti") for path in paths))
        json_goldens = [path.relative_to(ROOT).as_posix() for path in (ROOT / "tests").rglob("*.json")]
        self.assertTrue(json_goldens)
        for relative in json_goldens:
            self.assertIn(relative, paths)
        self.assertIn("make", paths)
        self.assertIn("CMakeLists.txt", paths)

    def test_core_does_not_run_embedding_suite(self):
        frontend = (ROOT / "make").read_text(encoding="utf-8")
        self.assertIn('run_python_module("src.testing.core_runner"', frontend)
        self.assertIn('"core"', frontend)

    def test_general_test_does_not_run_embedding_suite(self):
        frontend = (ROOT / "make").read_text(encoding="utf-8")
        self.assertIn('"src.testing.runner"', frontend)
        self.assertIn('"test"', frontend)

    def test_general_test_stages_native_link_archives_together(self):
        frontend = (ROOT / "make").read_text(encoding="utf-8")
        self.assertIn('live_runtime = BUILD_ROOT / "lib" / "libmonad-live.a"', frontend)
        self.assertIn('staged_live_runtime = stage / "libmonad-live.a"', frontend)
        self.assertIn('(live_runtime, staged_live_runtime)', frontend)

    def test_embedding_suite_remains_explicit(self):
        frontend = (ROOT / "make").read_text(encoding="utf-8")
        self.assertIn('"test_embedding*.py"', frontend)
        self.assertIn('"test-embedding"', frontend)

    def test_install_ignores_editor_lock_modules(self):
        frontend = (ROOT / "make").read_text(encoding="utf-8")
        self.assertIn('source.name.startswith(".#")', frontend)

    def test_repl_target_runs_pipe_pty_cache_and_full_core_coverage(self):
        frontend = (ROOT / "make").read_text(encoding="utf-8")
        for module in (
            "src.testing.contracts.test_repl",
            "src.testing.contracts.test_repl_pty",
            "src.testing.contracts.test_repl_cache",
        ):
            self.assertIn(module, frontend)

    def test_hooks_are_integrated_and_generated_hook_state_is_cleanable(self):
        frontend = (ROOT / "make").read_text(encoding="utf-8")
        pre_push = (ROOT / ".githooks" / "pre-push").read_text(encoding="utf-8")
        self.assertIn('".hooks"', frontend)
        self.assertIn('name.startswith(".monadc-test-bin-")', frontend)
        self.assertIn('".witnesses"', frontend)
        self.assertIn('"Show"', frontend)
        self.assertIn('"verify-push"', frontend)
        self.assertIn("--allow-failures", frontend)
        self.assertIn("MONAD_VERIFY_PUSH_ALLOW_FAILURES", pre_push)
        self.assertIn("exec ./make verify-push", pre_push)


if __name__ == "__main__":
    unittest.main()
