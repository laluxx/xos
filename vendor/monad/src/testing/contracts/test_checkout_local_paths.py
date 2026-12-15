from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import textwrap
import unittest


from src.testing.monad_binary import generated_executable, resolve_monad_binary


ROOT = Path(__file__).resolve().parents[3]


def github_escape(value: str) -> str:
    return value.replace("%", "%25").replace("\r", "%0D").replace("\n", "%0A")


def summarize_for_github_annotation(message: str, limit: int = 3500) -> str:
    if len(message) <= limit:
        return message
    marker = "\n...\n[truncated: keeping failure tail]\n...\n"
    head_limit = min(900, max(0, limit // 3))
    tail_limit = max(0, limit - head_limit - len(marker))
    tail = message[-tail_limit:] if tail_limit else ""
    return message[:head_limit] + marker + tail


def emit_github_error(title: str, message: str) -> None:
    if os.environ.get("GITHUB_ACTIONS") != "true":
        return
    body = github_escape(summarize_for_github_annotation(message))
    print(f"::error title={github_escape(title)}::{body}", flush=True)



MONAD = resolve_monad_binary()


def read(name: str) -> str:
    return (ROOT / name).read_text(encoding="utf-8")




class CheckoutLocalPathTests(unittest.TestCase):
    def test_relative_monad_binary_env_resolves_from_checkout_root(self):
        self.assertEqual(resolve_monad_binary("build/bin/monad"), ROOT / "build" / "bin" / "monad")

    def test_windows_drive_monad_binary_env_is_already_absolute(self):
        self.assertEqual(resolve_monad_binary("D:/a/monadc/monadc/build/monad.exe"),
                         Path("D:/a/monadc/monadc/build/monad.exe"))

    def test_github_annotations_keep_failure_tail(self):
        message = "header\n" + ("warning line\n" * 400) + "final linker error\n"
        summarized = summarize_for_github_annotation(message, limit=200)
        self.assertLessEqual(len(summarized), 200)
        self.assertIn("header", summarized)
        self.assertIn("truncated: keeping failure tail", summarized)
        self.assertTrue(summarized.endswith("final linker error\n"), summarized)

    def test_generated_executable_prefers_windows_suffix_when_present(self):
        with tempfile.TemporaryDirectory(prefix="monadc-exe-suffix-") as td:
            output = Path(td) / "hello"
            exe = Path(str(output) + ".exe")
            exe.touch()
            self.assertEqual(generated_executable(output), exe)

    def test_compiler_discovers_checkout_core_and_runtime_archive(self):
        main_c = read("src/main.c")

        self.assertIn("monad_core_dir", main_c)
        self.assertIn("runtime_archive_path", main_c)
        self.assertIn("MONAD_RUNTIME_LIB", main_c)
        self.assertIn('"core"', main_c)
        self.assertIn('"libmonad.a"', main_c)
        self.assertNotIn(" -o %s /usr/local/lib/libmonad.a", main_c)

    def test_prelude_is_the_single_core_semantic_root(self):
        main_c = read("src/main.c")

        self.assertFalse((ROOT / "core/Subr.mon").exists())
        self.assertNotIn("compile_core_subr", main_c)
        self.assertIn("compile_prelude_dir(path, current_source", main_c)

    def test_legacy_buildsystem_links_runtime_archive_not_object_file(self):
        buildsystem_c = read("src/buildsystem.c")

        self.assertIn("build_runtime_archive_path", buildsystem_c)
        self.assertIn("MONAD_RUNTIME_LIB", buildsystem_c)
        self.assertIn('"libmonad.a"', buildsystem_c)
        self.assertNotIn('strcat(cmd, "runtime.o -o ");', buildsystem_c)

    def test_standalone_error_handlers_are_strong_separate_archive_members(self):
        cmake = read("CMakeLists.txt")
        runtime_c = read("src/runtime.c")
        runtime_errors_c = read("src/runtime_errors.c")

        self.assertIn("runtime_errors.c", cmake)
        self.assertNotIn("void __monad_runtime_error(", runtime_c)
        self.assertNotIn("__attribute__((weak))", runtime_errors_c)
        self.assertIn("void __monad_runtime_error(", runtime_errors_c)
        self.assertIn("void __monad_assert_fail(", runtime_errors_c)

    def test_package_build_routes_paths_without_shell_reconstruction(self):
        cli_c = read("src/cli.c")

        self.assertIn('#include "buildsystem.h"', cli_c)
        self.assertIn("monad_build_package(bi->main_file, bi->out_path, flags)", cli_c)
        self.assertNotIn("quoted_self, quoted_main, quoted_out", cli_c)

    def test_repl_module_import_link_uses_runtime_archive_resolver(self):
        repl_c = read("src/tooling/repl.c")

        self.assertIn("repl_runtime_archive_path", repl_c)
        self.assertIn("MONAD_RUNTIME_LIB", repl_c)
        self.assertIn('"libmonad.a"', repl_c)
        self.assertIn("repl_llvm_config_command", repl_c)
        self.assertIn('popen(repl_llvm_config_command(), "r")', repl_c)
        self.assertIn("repl_format_nm_command", repl_c)
        self.assertNotIn("`llvm-config --ldflags --libs core`", repl_c)
        self.assertIn('" \\"%s\\" %s -lm -lgmp 2>&1"', repl_c)
        self.assertIn('"%s__mrepl_%ld_%s.dll"', repl_c)
        self.assertIn('"/tmp/__mrepl_%ld_%s.so"', repl_c)
        self.assertIn("(long)getpid(), mod_name", repl_c)
        self.assertNotIn(" /usr/local/lib/libmonad.a -lm 2>&1", repl_c)

    def test_checkout_compiler_can_compile_program_without_install_env(self):
        with tempfile.TemporaryDirectory(prefix="monadc-local-checkout-") as td:
            temp = Path(td)
            home = temp / "home"
            home.mkdir()
            source = temp / "hello.mon"
            output = temp / "hello"
            source.write_text(textwrap.dedent("""
                show 42
            """).strip() + "\n", encoding="utf-8")

            env = os.environ.copy()
            env["HOME"] = str(home)
            env.pop("MONAD_CORE", None)
            env.pop("MONAD_RUNTIME_LIB", None)

            compile_result = subprocess.run(
                [str(MONAD), str(source), "-o", str(output)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            if compile_result.returncode != 0:
                emit_github_error(
                    "checkout compiler smoke compile failed",
                    f"MONAD={MONAD}\nsource={source}\noutput={output}\n{compile_result.stdout}",
                )
            self.assertEqual(compile_result.returncode, 0, compile_result.stdout)

            exe = generated_executable(output)
            run_result = subprocess.run(
                [str(exe)],
                cwd=ROOT,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            if run_result.returncode != 0:
                emit_github_error(
                    "checkout compiler smoke executable failed",
                    f"executable={exe}\n{run_result.stdout}",
                )
            self.assertEqual(run_result.returncode, 0, run_result.stdout)
            self.assertTrue(run_result.stdout.endswith("42\n"), run_result.stdout)

    def test_checkout_compiler_can_compile_core_module_with_imports(self):
        with tempfile.TemporaryDirectory(prefix="monadc-local-core-module-") as td:
            temp = Path(td)
            home = temp / "home"
            output = temp / "Distributive.o"
            home.mkdir()

            env = os.environ.copy()
            env["HOME"] = str(home)
            env.pop("MONAD_CORE", None)
            env.pop("MONAD_RUNTIME_LIB", None)

            result = subprocess.run(
                [str(MONAD), "--emit-obj",
                 str(ROOT / "core/prelude/Data/Distributive.mon"),
                 "-o", str(output)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )

            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertTrue(generated_executable(output).exists(), result.stdout)

    def test_compiler_returns_failure_when_linker_fails(self):
        with tempfile.TemporaryDirectory(prefix="monadc-link-failure-") as td:
            temp = Path(td)
            source = temp / "main.mon"
            output = temp / "main"
            source.write_text("(module Main)\nshow 42\n", encoding="utf-8")

            env = os.environ.copy()
            env["HOME"] = str(temp)
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_RUNTIME_LIB"] = str(temp / "missing-libmonad.a")
            result = subprocess.run(
                [str(MONAD), str(source), "-o", str(output)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )

            self.assertNotEqual(result.returncode, 0, result.stdout)
            self.assertIn("linking failed", result.stdout)

    def test_core_module_objects_survive_linking_for_warm_reuse(self):
        with tempfile.TemporaryDirectory(
                prefix="monadc-core-object-cache-") as td:
            temp = Path(td)
            home = temp / "home"
            home.mkdir()
            output = temp / "Bool"
            source_dir = ROOT / "core" / "prelude" / "Data"
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(ROOT / "core")

            def compile_bool():
                return subprocess.run(
                    [str(MONAD), "Bool.mon", "-o", str(output)],
                    cwd=source_dir,
                    env=env,
                    text=True,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT,
                    check=False,
                    timeout=30,
                )

            cold = compile_bool()
            self.assertEqual(cold.returncode, 0, cold.stdout)
            cache = home / ".cache" / "monad" / "core"
            # Every compilation unit is now a self-contained Monad object;
            # directly compiled and imported Core units share that invariant.
            objects = list(cache.glob("*.mo"))
            self.assertTrue(
                objects,
                "successful linking deleted the persistent core object cache",
            )
            for object_path in objects:
                self.assertGreater(object_path.stat().st_size, 0)

            warm = compile_bool()
            self.assertEqual(warm.returncode, 0, warm.stdout)
            # Native Windows appends `.exe` to the requested output stem.
            self.assertTrue(generated_executable(output).exists(), warm.stdout)

    def test_core_cache_override_keeps_shared_objects_outside_fixture_home(self):
        with tempfile.TemporaryDirectory(prefix="monadc-core-cache-override-") as td:
            temp = Path(td)
            home = temp / "home"
            cache = temp / "shared-core"
            output = temp / "Bool"
            source = temp / "main.mon"
            home.mkdir()
            source.write_text("(module Main)\n(import Data.Bool)\n(show (not? False))\n", encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_CORE_CACHE"] = str(cache)
            result = subprocess.run(
                [str(MONAD), str(source), "-o", str(output)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=30,
            )
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertTrue(list(cache.glob("*.module.mo")), result.stdout)
            self.assertFalse((home / ".cache" / "monad" / "core").exists())

    def test_package_build_finds_checkout_core_from_project_directory(self):
        with tempfile.TemporaryDirectory(prefix="monadc-package-checkout-") as td:
            project = Path(td)
            home = project / "home"
            src = project / "src"
            home.mkdir()
            src.mkdir()

            (project / "package.yaml").write_text(textwrap.dedent("""
                name: checkout-smoke
                executables:
                  checkout-smoke:
                    main: Main.mon
                    source-dirs: src
            """).strip() + "\n", encoding="utf-8")
            (src / "Main.mon").write_text(textwrap.dedent("""
                (module Main)
                show 42
            """).strip() + "\n", encoding="utf-8")

            env = os.environ.copy()
            env["HOME"] = str(home)
            env.pop("MONAD_CORE", None)
            env.pop("MONAD_RUNTIME_LIB", None)

            build_result = subprocess.run(
                [str(MONAD), "build"],
                cwd=project,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            if build_result.returncode != 0:
                emit_github_error(
                    "checkout package smoke build failed",
                    f"MONAD={MONAD}\nproject={project}\n{build_result.stdout}",
                )
            self.assertEqual(build_result.returncode, 0, build_result.stdout)
            self.assertNotIn("[dep] Warning:", build_result.stdout)
            self.assertNotIn("Class:", build_result.stdout)
            self.assertNotIn("compiled method:", build_result.stdout)

            exe = generated_executable(project / "build" / "checkout-smoke")
            run_result = subprocess.run(
                [str(exe)],
                cwd=project,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            if run_result.returncode != 0:
                emit_github_error(
                    "checkout package smoke executable failed",
                    f"executable={exe}\n{run_result.stdout}",
                )
            self.assertEqual(run_result.returncode, 0, run_result.stdout)
            self.assertTrue(run_result.stdout.endswith("42\n"), run_result.stdout)

    def test_wisp_module_where_without_export_list_exports_all(self):
        with tempfile.TemporaryDirectory(prefix="monadc-implicit-module-exports-") as td:
            project = Path(td)
            src = project / "src"
            home = project / "home"
            core = project / "core"
            src.mkdir()
            home.mkdir()
            core.mkdir()
            (src / "Provider.mon").write_text(
                "module Provider where\n\ndefine exported-value 42\n",
                encoding="utf-8",
            )
            main = src / "Main.mon"
            main.write_text(
                "module Main []\nimport Provider\nshow exported-value\n",
                encoding="utf-8",
            )

            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(core)
            env["MONAD_MODULE_PATH"] = str(src)
            env["MONAD_RUNTIME_LIB"] = str(ROOT / "build" / "lib" / "libmonad.a")
            output = project / "implicit-exports"
            compiled = subprocess.run(
                [str(MONAD), str(main), "-o", str(output)],
                cwd=project,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=120,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)

            run = subprocess.run(
                [str(generated_executable(output))],
                cwd=project,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=30,
            )
            self.assertEqual(run.returncode, 0, run.stdout)
            self.assertEqual(run.stdout, "42\n")

    def test_package_build_rebuilds_a_shared_module_in_a_diamond_graph(self):
        with tempfile.TemporaryDirectory(prefix="monadc-package-diamond-") as td:
            project = Path(td)
            home = project / "home"
            src = project / "src"
            home.mkdir()
            src.mkdir()

            (project / "package.yaml").write_text(textwrap.dedent("""
                name: diamond-smoke
                executables:
                  diamond-smoke:
                    main: Main.mon
                    source-dirs: src
            """).strip() + "\n", encoding="utf-8")
            sources = {
                "Main.mon": """
                    (module Main)
                    (import Left)
                    (import Right)
                    (define result (+ left-value right-value))
                    (show result)
                """,
                "Left.mon": """
                    (import Shared)
                    (module Left [left-value])
                    (define left-value (+ shared-value 1))
                """,
                "Right.mon": """
                    (import Shared)
                    (module Right [right-value])
                    (define right-value (+ shared-value 2))
                """,
                "Shared.mon": """
                    (module Shared [shared-value])
                    (define shared-value 39)
                """,
            }
            for name, source in sources.items():
                (src / name).write_text(
                    textwrap.dedent(source).strip() + "\n", encoding="utf-8"
                )

            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_MODULE_PATH"] = str(src)
            env["MONAD_RUNTIME_LIB"] = str(ROOT / "build" / "lib" / "libmonad.a")

            build_result = subprocess.run(
                [str(MONAD), "build"],
                cwd=project,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=120,
            )
            self.assertEqual(build_result.returncode, 0, build_result.stdout)

            exe = generated_executable(project / "build" / "diamond-smoke")
            run_result = subprocess.run(
                [str(exe)],
                cwd=project,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=30,
            )
            self.assertEqual(run_result.returncode, 0, run_result.stdout)
            self.assertEqual(run_result.stdout, "81\n")

            (src / "Shared.mon").write_text(
                "(module Shared [shared-value])\n"
                "(define shared-value 40)\n",
                encoding="utf-8",
            )
            rebuild_result = subprocess.run(
                [str(MONAD), "build"],
                cwd=project,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=120,
            )
            self.assertEqual(rebuild_result.returncode, 0, rebuild_result.stdout)

            rebuilt_run = subprocess.run(
                [str(exe)],
                cwd=project,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=30,
            )
            self.assertEqual(rebuilt_run.returncode, 0, rebuilt_run.stdout)
            self.assertEqual(rebuilt_run.stdout, "83\n")

            (src / "Left.mon").write_text(
                "(import Main)\n"
                "(module Left [left-value])\n"
                "(define left-value 41)\n",
                encoding="utf-8",
            )
            cycle_result = subprocess.run(
                [str(MONAD), "build"],
                cwd=project,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=30,
            )
            self.assertNotEqual(cycle_result.returncode, 0, cycle_result.stdout)
            self.assertIn("error[MON-00129]", cycle_result.stdout)
            self.assertIn("dependency cycle detected", cycle_result.stdout)

    def test_compiler_bootstraps_a_crlf_core_checkout(self):
        with tempfile.TemporaryDirectory(prefix="monadc-crlf-core-") as td:
            temp = Path(td)
            core = temp / "core"
            home = temp / "home"
            source = temp / "Main.mon"
            output = temp / "main"
            shutil.copytree(ROOT / "core", core)
            home.mkdir()
            source.write_text("(module Main)\nshow 42\n", encoding="utf-8")

            for module in core.rglob("*.mon"):
                data = module.read_bytes().replace(b"\r\n", b"\n")
                module.write_bytes(data.replace(b"\n", b"\r\n"))

            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(core)
            result = subprocess.run(
                [str(MONAD), str(source), "-o", str(output)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
                timeout=30,
            )
            self.assertEqual(result.returncode, 0, result.stdout)


if __name__ == "__main__":
    unittest.main()
