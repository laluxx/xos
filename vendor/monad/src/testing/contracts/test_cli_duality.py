import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from src.testing.monad_binary import resolve_monad_binary


ROOT = Path(__file__).resolve().parents[3]
MONAD = resolve_monad_binary()


def read(name: str) -> str:
    return (ROOT / name).read_text(encoding="utf-8")


class CliFlagDualityTests(unittest.TestCase):
    def test_new_refuses_to_overwrite_an_existing_project_file(self):
        if not MONAD.is_file():
            self.skipTest("compiler binary is unavailable")
        with tempfile.TemporaryDirectory(prefix="monadc-new-safety-") as directory:
            project = Path(directory) / "sample"
            source_directory = project / "src"
            source_directory.mkdir(parents=True)
            source = source_directory / "Main.mon"
            source.write_text("preserve this file\n", encoding="utf-8")
            result = subprocess.run(
                [str(MONAD), "new", "sample"],
                cwd=directory,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertNotEqual(result.returncode, 0, result.stdout)
            self.assertEqual(source.read_text(encoding="utf-8"),
                             "preserve this file\n")
            self.assertFalse((project / "package.yaml").exists())

    def test_leading_global_options_keep_usage_diagnostics_safe(self):
        result = subprocess.run(
            [str(MONAD), "--verbose", "batch", "--unknown-cli-contract-option"],
            cwd=ROOT,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            check=False,
        )
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("unrecognized option", result.stdout)
        self.assertIn("Usage:", result.stdout)

    def test_check_treats_source_path_as_data_not_shell_code(self):
        if not MONAD.is_file():
            self.skipTest("compiler binary is unavailable")
        with tempfile.TemporaryDirectory(prefix="monadc-check-safety-") as directory:
            work = Path(directory)
            marker = work / "shell-was-executed"
            source = f"{work}/missing.mon; touch {marker} #"
            result = subprocess.run(
                [str(MONAD), "check", source],
                cwd=work,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertNotEqual(result.returncode, 0, result.stdout)
            self.assertFalse(marker.exists(), result.stdout)

    def test_install_preserves_package_and_home_paths_with_spaces(self):
        if not MONAD.is_file():
            self.skipTest("compiler binary is unavailable")
        if os.name == "nt" or shutil.which("install") is None:
            self.skipTest("install utility is unavailable")
        with tempfile.TemporaryDirectory(prefix="monadc install safety ") as directory:
            root = Path(directory)
            project = root / "project with spaces"
            source_directory = project / "src"
            build_directory = project / "build"
            home = root / "home directory"
            source_directory.mkdir(parents=True)
            build_directory.mkdir()
            home.mkdir()
            (source_directory / "Main.mon").write_text(
                "(module Main)\n",
                encoding="utf-8",
            )
            (project / "package.yaml").write_text(
                "name: sample\n"
                "executables:\n"
                "  sample app:\n"
                "    main: Main.mon\n"
                "    source-dirs: src\n",
                encoding="utf-8",
            )
            artifact = build_directory / "sample app"
            artifact.write_bytes(b"safe install argument probe\n")
            environment = os.environ.copy()
            environment["HOME"] = str(home)

            result = subprocess.run(
                [str(MONAD), "install"],
                cwd=project,
                env=environment,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )

            installed = home / ".local" / "bin" / "sample app"
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertEqual(installed.read_bytes(), artifact.read_bytes())
            self.assertTrue(installed.stat().st_mode & 0o111)

    def test_cli_eval_short_flag_and_word_command_have_same_behavior(self):
        results = []
        for command in ("-e", "eval"):
            result = subprocess.run(
                [str(MONAD), command, "(show (+ 20 22))"],
                cwd=ROOT,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stdout)
            results.append(result.stdout)

        self.assertEqual(results[0], results[1])
        self.assertEqual(results[0].strip(), "42")

    def test_cli_option_words_exist_for_the_advertised_flag_forms(self):
        cli_c = read("src/cli.c")
        config_c = read("src/config.c")

        dual_forms = {
            "--emit-ir": "emit-ir",
            "--emit-bc": "emit-bc",
            "--emit-asm": "emit-asm",
            "--emit-obj": "emit-obj",
            "--emit-json": "emit-json",
            "--emit-typst": "emit-typst",
            "--emit-bytecode": "emit-bytecode",
            "--bytecode-verify": "bytecode-verify",
            "--bytecode-disassemble": "bytecode-disassemble",
            "--bytecode-decompile": "bytecode-decompile",
            "--bytecode-sections": "bytecode-sections",
            "--bytecode-trace": "bytecode-trace",
            "--bytecode-baseline-jit": "bytecode-baseline-jit",
            "-jit": "jit",
            "-S": "asm",
            "-c": "obj",
            "-o": "output",
            "-O": "optimize",
            "-v": "verbose",
            "--quiet": "quiet",
            "--trace=": "trace",
            "--test": "test",
            "--allow-implicit-effects": "allow-implicit-effects",
            "-i": "repl",
            "-e": "eval",
        }

        for flag, word in dual_forms.items():
            self.assertIn(flag, cli_c)
            self.assertIn(word, cli_c)
            if flag not in {"-e", "--trace=", "-o"}:
                self.assertIn(flag, config_c)
                self.assertIn(word, config_c)

    def test_test_command_runs_and_cleans_pass_and_failure_binaries(self):
        if not MONAD.is_file():
            self.skipTest("compiler binary is unavailable")

        with tempfile.TemporaryDirectory(prefix="monad test ") as directory:
            work = Path(directory)
            home = work / "home"
            home.mkdir()
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_CORE_CACHE"] = str(work / "core-cache")

            for name, assertion, status, expected_diagnostic in (
                ("pass test", 'assert-eq 1 1 "passing probe"', 0,
                 None),
                ("fail test", 'assert-eq 1 2 "failing probe"', 1,
                 None),
                ("compile test",
                 'assert-eq unresolved-test-name 1 "compile probe"', 1,
                 "unbound variable"),
            ):
                source = work / f"{name}.mon"
                source.write_text(
                    f"module Probe []\ntests\n  {assertion}\n",
                    encoding="utf-8",
                )
                result = subprocess.run(
                    [str(MONAD), "test", str(source)],
                    cwd=work,
                    env=env,
                    text=True,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT,
                    check=False,
                )

                self.assertEqual(result.returncode, status, result.stdout)
                if expected_diagnostic is not None:
                    self.assertIn(expected_diagnostic, result.stdout)

                if name != "compile test":
                    base = source.with_suffix("")
                    test_binary = Path(
                        f"{base}_test{'.exe' if os.name == 'nt' else ''}"
                    )
                    self.assertFalse(test_binary.exists())
                    self.assertFalse(Path(f"{test_binary}.mldstate").exists())
                    self.assertFalse(Path(f"{base}.test.o").exists())

    def test_usage_menu_lists_flag_word_duality_and_eval_help(self):
        completion_c = read("src/completion.c")

        self.assertIn("eval", completion_c)
        self.assertIn("-e <code>, eval <code>", completion_c)
        self.assertIn("--emit-ir, emit-ir", completion_c)
        self.assertIn("--emit-bytecode, emit-bytecode", completion_c)
        self.assertIn("--bytecode-disassemble, bytecode-disassemble", completion_c)
        self.assertIn("-jit, jit", completion_c)
        self.assertIn("monad jit file.mon", completion_c)
        self.assertIn("monad -jit file.mon", completion_c)
        self.assertIn("monad tui", completion_c)
        self.assertIn("monad test [list|runner|core|laws|windows|how-to|file.mon]", completion_c)
        self.assertIn("-S, asm", completion_c)
        self.assertIn("-c, obj", completion_c)
        self.assertIn("-O, optimize", completion_c)
        self.assertIn("--allow-implicit-effects, allow-implicit-effects", completion_c)

    def test_top_level_help_shows_native_emitter_and_compiler_outputs(self):
        result = subprocess.run(
            [str(MONAD), "help"],
            cwd=ROOT,
            text=True,
            encoding="utf-8",
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            check=False,
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        for feature in (
            "emit-x86-64",
            "header",
            "compiler output",
            "--emit-ir",
            "--emit-bytecode",
        ):
            self.assertIn(feature, result.stdout)

    def test_test_suite_menu_lists_executable_suites(self):
        result = subprocess.run(
            [str(MONAD), "test", "list"],
            cwd=ROOT,
            text=True,
            encoding="utf-8",
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            check=False,
        )

        self.assertEqual(result.returncode, 0, result.stdout)
        for suite in ("runner", "core", "laws", "bytecode", "windows"):
            self.assertIn(suite, result.stdout)


if __name__ == "__main__":
    unittest.main()
