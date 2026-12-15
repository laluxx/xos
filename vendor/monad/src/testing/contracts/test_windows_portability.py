import importlib.util
import importlib.machinery
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from src.testing.monad_binary import resolve_monad_binary

ROOT = Path(__file__).resolve().parents[3]
MONAD = resolve_monad_binary()


def read(name: str) -> str:
    return (ROOT / name).read_text(encoding="utf-8")


def load_make_tool():
    loader = importlib.machinery.SourceFileLoader("monadc_make", str(ROOT / "make"))
    spec = importlib.util.spec_from_loader(loader.name, loader)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


class WindowsPortabilityTests(unittest.TestCase):
    def test_make_tool_treats_msys2_as_windows_for_executables(self):
        make_tool = load_make_tool()

        with mock.patch.object(make_tool.platform, "system", return_value="MSYS_NT-10.0-22631"):
            self.assertEqual(make_tool.host_os(), "windows")

        with mock.patch.object(make_tool, "host_os", return_value="windows"):
            paths = [str(path) for path in make_tool.possible_binary_paths()]

        self.assertTrue(any(path.endswith("monad.exe") for path in paths))

    def test_python_build_driver_has_windows_specific_target_contract(self):
        make_tool = load_make_tool()
        actions = []
        with tempfile.TemporaryDirectory(prefix="monadc-windows-plan-") as temp:
            build_root = Path(temp) / "build"
            with (
                mock.patch.object(make_tool, "BUILD_ROOT", build_root),
                mock.patch.object(make_tool, "host_os", return_value="windows"),
                mock.patch.object(make_tool, "_compile_units"),
                mock.patch.object(
                    make_tool,
                    "_execute_native_action",
                    side_effect=lambda action, _config, _profile=None: actions.append(action),
                ),
            ):
                target = make_tool.build_project("debug", jobs=1)
        self.assertEqual(target, build_root / "bin" / "monad.exe")
        self.assertTrue(any(action.label == "link compiler" for action in actions))

    def test_cmake_gives_compiler_a_nontrivial_windows_stack(self):
        cmake = read("CMakeLists.txt")

        self.assertIn("if(WIN32)", cmake)
        self.assertIn('target_link_options(monad PRIVATE "-Wl,--stack,1073741824")', cmake)

    def test_cmake_keeps_runtime_sources_out_of_the_compiler_target(self):
        cmake = read("CMakeLists.txt")

        self.assertIn('file(GLOB MONADC_ROOT_SOURCES CONFIGURE_DEPENDS "${MONADC_SOURCE_DIR}/*.c")', cmake)
        self.assertIn("list(REMOVE_ITEM MONADC_COMPILER_SOURCES ${MONADC_RUNTIME_SOURCES})", cmake)

    def test_prelude_detection_accepts_windows_path_separators(self):
        if os.name != "nt":
            self.skipTest("Windows path separators are exercised on Windows hosts")
        result = subprocess.run(
            [str(MONAD), "check", str(ROOT / "core" / "prelude" / "Data" / "Bool.mon")],
            cwd=ROOT,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            check=False,
        )
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_wisp_commentary_stripping_accepts_crlf_markers(self):
        source = (
            "module Main\r\n"
            "| CRLF documentation commentary\r\n"
            "define increment :: Int -> Int\r\n"
            "  x -> x + 1\r\n"
            "show increment 41\r\n"
        )
        with tempfile.TemporaryDirectory(prefix="monadc-wisp-crlf-") as temp:
            temp_path = Path(temp)
            program = temp_path / "Main.mon"
            executable = temp_path / "Main"
            program.write_bytes(source.encode("utf-8"))
            env = os.environ.copy()
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_CORE_CACHE"] = str(temp_path / "core-cache")
            compiled = subprocess.run(
                [str(MONAD), str(program), "-o", str(executable)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            executed = subprocess.run(
                [str(executable)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(executed.returncode, 0, executed.stdout)
            self.assertEqual(executed.stdout, "42\n")

    def test_core_char_test_labels_are_single_tokens(self):
        char_mon = read("core/prelude/Data/Char.mon")

        self.assertIn(":blanks-line-breaks:", char_mon)
        self.assertNotIn(":Blanks and line breaks:", char_mon)

    def test_test_infrastructure_forces_utf8_on_every_host(self):
        suites = read("src/testing/suites.py")
        runner = read("src/testing/runner.py")

        self.assertIn('env["PYTHONUTF8"] = "1"', suites)
        self.assertIn('encoding="utf-8"', runner)

    @unittest.skipUnless(os.name == "nt", "Windows native build is exercised on Windows hosts")
    def test_windows_compiler_builds_all_native_sources(self):
        result = subprocess.run(
            [sys.executable, str(ROOT / "make"), "debug"],
            cwd=ROOT,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            timeout=1800,
            check=False,
        )
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_reader_declarations_tokenize_crlf_as_whitespace(self):
        reader_syntax_c = read("src/reader_syntax.c")

        self.assertIn('strtok_r(line, " \\t\\r", &save)', reader_syntax_c)
        self.assertIn('strtok_r(NULL, " \\t\\r", &save)', reader_syntax_c)

    def test_repl_uses_orc_jit_not_mcjit(self):
        repl_c = read("src/tooling/repl.c")
        repl_h = read("src/tooling/repl.h")
        codegen_c = read("src/codegen.c")
        codegen_h = read("src/codegen.h")
        main_c = read("src/main.c")

        self.assertIn("#include <llvm-c/LLJIT.h>", repl_c)
        self.assertIn("#include <llvm-c/Transforms/PassBuilder.h>", repl_c)
        self.assertIn("#include <llvm-c/Transforms/PassBuilder.h>", codegen_c)
        self.assertIn("#include <llvm/Config/llvm-config.h>", repl_c)
        self.assertIn("#include <llvm/Config/llvm-config.h>", codegen_c)
        self.assertIn("LLVMOrcCreateLLJIT", repl_c)
        self.assertIn("LLVMOrcLLJITAddLLVMIRModule", repl_c)
        self.assertIn("LLVMOrcLLJITLookup", repl_c)
        self.assertIn("LLVMOrcCreateLLJIT", codegen_c)
        self.assertIn("#if LLVM_VERSION_MAJOR >= 19", repl_c)
        self.assertIn("#if LLVM_VERSION_MAJOR >= 19", codegen_c)
        self.assertIn("LLVMOrcCreateNewThreadSafeContext()", repl_c)
        self.assertIn("LLVMOrcCreateNewThreadSafeContext()", codegen_c)
        self.assertIn("LLVMOrcLLJITGetDataLayoutStr", repl_c)
        self.assertIn("LLVMSetDataLayout", repl_c)
        self.assertIn("LLVMSetDataLayout", codegen_c)
        self.assertIn("LLVMRunPasses", repl_c)
        self.assertIn("LLVMRunPasses", codegen_c)
        self.assertIn("default<O0>", repl_c)
        self.assertIn("default<O0>", codegen_c)
        self.assertNotIn("LLVMCreateExecutionEngineForModule", repl_c + codegen_c)
        self.assertNotIn("LLVMLinkInMCJIT", repl_c + codegen_c)
        self.assertNotIn("#include <llvm-c/ExecutionEngine.h>", repl_c + repl_h + codegen_c + codegen_h + main_c)

    def test_orc_runtime_symbols_are_registered_without_dlsym(self):
        repl_c = read("src/tooling/repl.c")

        start = repl_c.index("static void rt_sym_table_init")
        end = repl_c.index("#undef ADD", start)
        table_init = repl_c[start:end]

        self.assertIn("(void *)(uintptr_t)&n", table_init)
        self.assertNotIn("dlsym(RTLD_DEFAULT", table_init)
        self.assertIn("ADD(rt_list_empty)", table_init)
        self.assertIn("ADD(rt_list_cons)", table_init)
        self.assertIn("ADD(printf)", table_init)

    def test_all_build_paths_link_orc_jit_components(self):
        if os.name != "nt":
            self.skipTest("Windows LLVM link paths are exercised on Windows hosts")
        result = subprocess.run(
            [str(MONAD), "check", str(ROOT / "core" / "prelude" / "Data" / "Bool.mon")],
            cwd=ROOT,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            check=False,
        )
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_debugger_header_and_cmake_are_windows_safe(self):
        debugger_h = read("src/debugger.h")
        cmake = read("CMakeLists.txt")

        self.assertIn("#ifndef MONAD_DEBUGGER_H", debugger_h)
        self.assertIn("<stdint.h>", debugger_h)
        self.assertNotIn("termios", debugger_h)
        self.assertIn("if(WIN32)", cmake)
        self.assertIn("list(REMOVE_ITEM MONADC_COMPILER_SOURCES", cmake)
        self.assertIn("src/debugger.c", cmake)

    def test_host_test_harnesses_share_windows_binary_resolution(self):
        helper = read("src/testing/monad_binary.py")
        tuple_test = read("src/testing/contracts/test_tuple_commas.py")
        run_core = read("src/testing/core_runner.py")

        self.assertIn("MONAD_BINARY", helper)
        self.assertIn('ROOT / "build" / "bin" / "monad.exe"', helper)
        self.assertIn("resolve_monad_binary", tuple_test)
        self.assertIn("resolve_monad_binary", run_core)


if __name__ == "__main__":
    unittest.main()
