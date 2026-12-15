import subprocess
import tempfile
import unittest
from pathlib import Path
import re
import os
import importlib.machinery
import importlib.util
import sys
from types import SimpleNamespace
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[3]
FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/lifecycle/atom.embedding.01.lifecycle.opaque-runtime"
NATIVE_FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/native-call/atom.embedding.02.native-call.zero-wrapper"
BIDIRECTIONAL_FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/bidirectional/atom.embedding.03.bidirectional.zero-wrapper"
LIVE_FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/live-image/atom.embedding.04.live-image.function-cell"
SNAPSHOT_FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/live-image/atom.embedding.05.live-image.snapshot-values"
FOREIGN_FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/foreign-object/atom.embedding.06.foreign-object.nominal-lifetime"
EXECUTOR_FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/foreign-object/atom.embedding.07.foreign-object.executor-ownership"
TYPE_REFLECTION_FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/foreign-object/atom.embedding.08.foreign-object.generative-reflection"
COMPILER_IMPORT_FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/compiler-session/atom.embedding.10.compiler-session.transactional-foreign-import"
INSTALLED_FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/installed-sdk/atom.embedding.13.installed-sdk.c-cpp-static-shared"
SOURCE_FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/source-unit/atom.embedding.15.source-unit.owned-versioned-buffer"
SYMMETRIC_LOAD_FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/source-unit/atom.embedding.51.source-unit.symmetric-byte-load"
DIAGNOSTIC_FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/diagnostics/atom.embedding.16.diagnostics.immutable-input-check"
HOST_IMPORT_FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/compiler-import/atom.embedding.46.compiler-import.runtime-scalar"
MAT4_FRONTEND_FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/frontend/atom.embedding.50.frontend.mat4-type-file-method"
ALLOC_FAILURE_FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/allocation-failure/atom.embedding.47.allocation-failure.native-reload"


class EmbeddingApiTests(unittest.TestCase):
    def test_source_reload_rolls_back_each_wrapped_allocation_failure(self):
        with tempfile.TemporaryDirectory(prefix="monadc-source-allocation-failure-") as directory:
            directory = Path(directory)
            prefix = directory / "sdk"
            installed = subprocess.run(
                ["./make", "install", f"PREFIX={prefix}"], cwd=ROOT, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.assertEqual(installed.returncode, 0, installed.stdout)
            executable = directory / "host"
            llvm_flags = subprocess.check_output(
                ["llvm-config", "--ldflags", "--libs", "core", "orcjit",
                 "native", "passes", "--system-libs"], text=True).split()
            built = subprocess.run(
                ["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                 "-I", str(prefix / "include"), str(ALLOC_FAILURE_FIXTURE / "host.c"),
                 str(prefix / "lib/libmonad-compiler.a"),
                 str(prefix / "lib/libmonad-embed.a"), "-pthread", "-lm", "-lgmp",
                 "-lclang", *llvm_flags, "-Wl,--wrap=malloc", "-Wl,--wrap=calloc",
                 "-Wl,--wrap=realloc", "-Wl,--wrap=free", "-o", str(executable)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.assertEqual(built.returncode, 0, built.stdout)
            ran = subprocess.run([str(executable)], cwd=ROOT, text=True,
                                 stdout=subprocess.PIPE,
                                 stderr=subprocess.STDOUT, timeout=180)
            self.assertEqual(ran.returncode, 0, ran.stdout)
            checked = re.search(
                r"source analysis allocation failures checked: (\d+) of (\d+)",
                ran.stdout,
            )
            self.assertIsNotNone(checked, ran.stdout)
            self.assertEqual(checked.group(1), checked.group(2), ran.stdout)
            self.assertGreater(int(checked.group(1)), 0, ran.stdout)

    def test_source_calls_registered_scalar_host_function(self):
        with tempfile.TemporaryDirectory(prefix="monadc-source-host-import-") as directory:
            directory = Path(directory)
            prefix = directory / "sdk"
            installed = subprocess.run(
                ["./make", "install", f"PREFIX={prefix}"], cwd=ROOT, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.assertEqual(installed.returncode, 0, installed.stdout)
            executable = directory / "host"
            llvm_flags = subprocess.check_output(
                ["llvm-config", "--ldflags", "--libs", "core", "orcjit",
                 "native", "passes", "--system-libs"], text=True).split()
            built = subprocess.run(
                ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                 "-I", str(prefix / "include"), str(HOST_IMPORT_FIXTURE / "host.c"),
                 str(prefix / "lib/libmonad-compiler.a"),
                 str(prefix / "lib/libmonad-embed.a"), "-pthread", "-lm", "-lgmp", "-lclang",
                 *llvm_flags, "-o", str(executable)], cwd=ROOT, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.assertEqual(built.returncode, 0, built.stdout)
            ran = subprocess.run([str(executable)], cwd=ROOT, text=True,
                                 stdout=subprocess.PIPE,
                                 stderr=subprocess.STDOUT)
            self.assertEqual(ran.returncode, 0, ran.stdout)
            self.assertEqual(ran.stdout,
                             (HOST_IMPORT_FIXTURE / "stdout").read_text())

    def test_public_frontend_associates_mat4_method_with_source_filename(self):
        with tempfile.TemporaryDirectory(prefix="monadc-mat4-frontend-") as directory:
            directory = Path(directory)
            prefix = directory / "sdk"
            installed = subprocess.run(
                ["./make", "install", f"PREFIX={prefix}"], cwd=ROOT, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.assertEqual(installed.returncode, 0, installed.stdout)
            executable = directory / "host"
            llvm_flags = subprocess.check_output(
                ["llvm-config", "--ldflags", "--libs", "core", "orcjit",
                 "native", "passes", "--system-libs"], text=True).split()
            built = subprocess.run(
                ["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                 "-I", str(prefix / "include"),
                 str(MAT4_FRONTEND_FIXTURE / "host.c"),
                 str(prefix / "lib/libmonad-compiler.a"),
                 str(prefix / "lib/libmonad-embed.a"), "-pthread", "-lm",
                 "-lgmp", "-lclang", *llvm_flags, "-o", str(executable)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT)
            self.assertEqual(built.returncode, 0, built.stdout)
            ran = subprocess.run([str(executable)], cwd=ROOT, text=True,
                                 stdout=subprocess.PIPE,
                                 stderr=subprocess.STDOUT, timeout=60)
            self.assertEqual(ran.returncode, 0, ran.stdout)
            self.assertEqual(
                ran.stdout,
                "Mat4 type-file Wisp method parsed and associated by filename\n",
            )

    def test_embedding_inference_shim_covers_dependent_family_query(self):
        """The embedding compiler must not inherit unresolved CLI checker calls."""
        support = (ROOT / "src/embed/infer_support.c").read_text()
        self.assertIn("dep_is_indexed_family", support)

    def test_embedding_gate_covers_every_embedding_proof_layer(self):
        loader = importlib.machinery.SourceFileLoader(
            "monadc_make_embedding_contract", str(ROOT / "make"))
        spec = importlib.util.spec_from_loader(loader.name, loader)
        frontend = importlib.util.module_from_spec(spec)
        sys.modules[spec.name] = frontend
        loader.exec_module(frontend)
        binary = ROOT / "monadc"
        with patch.object(frontend, "build_project", return_value=binary), \
             patch.object(frontend, "_stage_library_artifacts", create=True,
                          return_value=[]) as stage, \
             patch.object(frontend, "run_python_module", return_value=0) as run:
            self.assertEqual(frontend.command_embedding_tests(
                [], SimpleNamespace(jobs=1)), 0)
            stage.assert_called_once_with(
                frontend.BUILD_ROOT / "lib",
                frontend.STAGED_LIBRARY_ARTIFACTS)

        covered = set()
        for invocation in run.call_args_list:
            module, arguments = invocation.args
            self.assertEqual(module, "unittest")
            self.assertEqual(invocation.kwargs["env"]["MONAD_BINARY"], str(binary))
            if arguments[0] == "discover":
                directory = ROOT / arguments[arguments.index("-s") + 1]
                pattern = arguments[arguments.index("-p") + 1]
                covered.update(path.stem for path in directory.glob(pattern))
            else:
                covered.update(argument.rsplit(".", 1)[-1]
                               for argument in arguments if not argument.startswith("-"))
        expected = {path.stem for path in
                    (ROOT / "src/testing/contracts").glob("test_embedding*.py")}
        expected.update({"test_qtt_foreign_call", "test_qtt_foreign_lowering",
                         "test_qtt_foreign_llvm"})
        self.assertTrue(expected <= covered,
                        f"embedding gate omitted proof layers: {sorted(expected - covered)}")

    def test_embedding_c_fixtures_have_living_metadata(self):
        fixtures = list((ROOT / "src/testing/contracts/fixtures/embedding").rglob("host.c"))
        fixtures += list((ROOT / "src/testing/contracts/fixtures/embedding").rglob("host.cpp"))
        fixtures += [
            ROOT / "src/testing/contracts/fixtures/qtt/branches/foreign-call/atom.qtt.09.foreign-call.nominal-transfer/host.c",
            ROOT / "src/testing/contracts/fixtures/qtt/branches/foreign-lowering/atom.qtt.11.foreign-lowering.exact-runtime-actions/host.c",
            ROOT / "src/testing/contracts/fixtures/qtt/branches/foreign-llvm/atom.qtt.12.foreign-llvm.verified-direct-calls/host.c",
        ]
        self.assertGreaterEqual(len(fixtures), 13)
        ids = set()
        required = ("TEST-ID", "TEST-CONTEXT", "TEST-PURPOSE", "TEST-ATOM",
                    "TEST-EXPECT", "TEST-MENU-PATH")
        for fixture in fixtures:
            source = fixture.read_text()
            for key in required:
                self.assertRegex(source, rf"(?m)^:{key} .+$", f"{fixture}: {key}")
            test_id = re.search(r"(?m)^:TEST-ID (.+)$", source).group(1)
            self.assertNotIn(test_id, ids, f"duplicate TEST-ID: {test_id}")
            ids.add(test_id)

    def test_embedding_is_a_self_documenting_subsystem(self):
        self.assertTrue((ROOT / "src/embed/README.org").is_file())
        # The runtime is decomposed into five subsystem translation units.
        for name in ("runtime.c", "foreign.c", "registry.c", "value.c",
                     "object_space.c"):
            self.assertTrue((ROOT / "src/embed" / name).is_file())
        self.assertTrue((ROOT / "src/embed/include/monad/embed.h").is_file())

    def test_make_install_includes_embedding_sdk(self):
        with tempfile.TemporaryDirectory(prefix="monadc-embed-install-") as directory:
            result = subprocess.run(
                ["./make", "install", f"PREFIX={directory}"], cwd=ROOT,
                text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            prefix = Path(directory)
            self.assertTrue((prefix / "include/monad/embed.h").is_file())
            self.assertTrue((prefix / "include/monad/monad.h").is_file())
            self.assertTrue((prefix / "include/monad/qtt.h").is_file())
            self.assertTrue((prefix / "lib/libmonad-embed.a").is_file())
            self.assertTrue((prefix / "lib/libmonad-embed.so").is_file())
            self.assertTrue((prefix / "include/monad/compiler.h").is_file())
            self.assertTrue((prefix / "lib/libmonad-compiler.a").is_file())
            self.assertTrue((prefix / "lib/libmonad-compiler.so").is_file())

            programs = []
            for linkage, libraries in (
                ("static", [str(prefix / "lib/libmonad-embed.a")]),
                ("shared", ["-L", str(prefix / "lib"), "-lmonad-embed",
                            f"-Wl,-rpath,{prefix / 'lib'}"]),
            ):
                c_program = prefix / f"lifecycle-{linkage}"
                result = subprocess.run(
                    ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                     "-I", str(prefix / "include"), str(FIXTURE / "host.c"),
                     *libraries, "-pthread", "-o", str(c_program)],
                    cwd=prefix, text=True, stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT, check=False)
                self.assertEqual(result.returncode, 0, result.stdout)
                programs.append((c_program, (FIXTURE / "stdout").read_text()))

                cpp_program = prefix / f"cpp-{linkage}"
                result = subprocess.run(
                    ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                     "-I", str(prefix / "include"),
                     str(INSTALLED_FIXTURE / "host.cpp"), *libraries,
                     "-pthread", "-o", str(cpp_program)], cwd=prefix, text=True,
                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
                self.assertEqual(result.returncode, 0, result.stdout)
                programs.append((cpp_program,
                    (INSTALLED_FIXTURE / "stdout").read_text()))

            llvm_flags = subprocess.check_output(
                ["llvm-config", "--ldflags", "--libs", "core", "orcjit",
                 "native", "passes", "--system-libs"], text=True).split()
            for linkage, libraries in (
                ("static", [str(prefix / "lib/libmonad-compiler.a"),
                            str(prefix / "lib/libmonad-embed.a"), "-pthread",
                            "-lm", "-lgmp", "-lclang", *llvm_flags]),
                ("shared", ["-L", str(prefix / "lib"), "-lmonad-compiler",
                            "-lmonad-embed", f"-Wl,-rpath,{prefix / 'lib'}"]),
            ):
                compiler_program = prefix / f"compiler-{linkage}"
                result = subprocess.run(
                    ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                     "-I", str(prefix / "include"),
                     str(COMPILER_IMPORT_FIXTURE / "host.c"), *libraries,
                     "-pthread", "-o", str(compiler_program)], cwd=prefix,
                    text=True, stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT, check=False)
                self.assertEqual(result.returncode, 0, result.stdout)
                programs.append((compiler_program,
                    (COMPILER_IMPORT_FIXTURE / "stdout").read_text()))

                source_program = prefix / f"source-{linkage}"
                result = subprocess.run(
                    ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                     "-I", str(prefix / "include"),
                     str(SOURCE_FIXTURE / "host.c"), *libraries,
                     "-pthread", "-o", str(source_program)], cwd=prefix,
                    text=True, stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT, check=False)
                self.assertEqual(result.returncode, 0, result.stdout)
                programs.append((source_program,
                    (SOURCE_FIXTURE / "stdout").read_text()))

                symmetric_load_program = prefix / f"symmetric-load-{linkage}"
                result = subprocess.run(
                    ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                     "-I", str(prefix / "include"),
                     str(SYMMETRIC_LOAD_FIXTURE / "host.c"), *libraries,
                     "-pthread", "-o", str(symmetric_load_program)],
                    cwd=prefix, text=True, stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT, check=False)
                self.assertEqual(result.returncode, 0, result.stdout)
                programs.append((symmetric_load_program,
                    (SYMMETRIC_LOAD_FIXTURE / "stdout").read_text()))

                diagnostic_program = prefix / f"diagnostics-{linkage}"
                result = subprocess.run(
                    ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                     "-I", str(prefix / "include"),
                     str(DIAGNOSTIC_FIXTURE / "host.c"), *libraries,
                     "-pthread", "-o", str(diagnostic_program)], cwd=prefix,
                    text=True, stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT, check=False)
                self.assertEqual(result.returncode, 0, result.stdout)
                programs.append((diagnostic_program,
                    (DIAGNOSTIC_FIXTURE / "stdout").read_text()))

            for program, expected in programs:
                result = subprocess.run([str(program)], cwd=prefix, text=True,
                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
                self.assertEqual(result.returncode, 0, result.stdout)
                self.assertEqual(result.stdout, expected)

    def test_opaque_runtime_lifecycle(self):
        with tempfile.TemporaryDirectory(prefix="monadc-embed-") as directory:
            executable = Path(directory) / "host"
            compile_result = subprocess.run(
                ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                 "-I", str(ROOT / "src/embed/include"), str(FIXTURE / "host.c"),
                 str(ROOT / "libmonad-embed.a"), "-pthread", "-o", str(executable)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, check=False)
            self.assertEqual(compile_result.returncode, 0, compile_result.stdout)
            run_result = subprocess.run(
                [str(executable)], text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, check=False)
            self.assertEqual(run_result.returncode, 0, run_result.stdout)
            self.assertEqual(run_result.stdout, (FIXTURE / "stdout").read_text())

    def test_runtime_lifecycle_under_address_and_undefined_sanitizers(self):
        # Compiler-rt sanitizer contracts:
        # https://clang.llvm.org/docs/AddressSanitizer.html
        # https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html
        with tempfile.TemporaryDirectory(prefix="monadc-embed-sanitize-") as directory:
            executable = Path(directory) / "host"
            result = subprocess.run(
                ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-g",
                 "-fno-omit-frame-pointer", "-fsanitize=address,undefined",
                 "-I", str(ROOT / "src/embed/include"), str(FIXTURE / "host.c"),
                 *[str(ROOT / "src/embed" / name) for name in
                   ("runtime.c", "foreign.c", "registry.c", "value.c",
                    "object_space.c")],
                 "-pthread", "-o", str(executable)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            environment = os.environ.copy()
            environment["ASAN_OPTIONS"] = "detect_leaks=0"
            result = subprocess.run([str(executable)], cwd=ROOT, text=True,
                env=environment,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertEqual(result.stdout, (FIXTURE / "stdout").read_text())

    def test_native_call_is_the_exact_implementation_pointer(self):
        with tempfile.TemporaryDirectory(prefix="monadc-native-embed-") as directory:
            executable = Path(directory) / "host"
            result = subprocess.run(
                ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                 "-I", str(ROOT / "src/embed/include"), str(NATIVE_FIXTURE / "host.c"),
                 str(ROOT / "libmonad-embed.a"), "-pthread", "-o", str(executable)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            result = subprocess.run([str(executable)], text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertEqual(result.stdout, (NATIVE_FIXTURE / "stdout").read_text())

    def test_native_abi_uses_structural_signatures(self):
        header = (ROOT / "src/embed/include/monad/embed.h").read_text()
        self.assertIn("monad_abi_signature_equal", header)
        self.assertNotIn("expected_signature_fingerprint", header)

    def test_bidirectional_native_calls_are_exact_addresses(self):
        with tempfile.TemporaryDirectory(prefix="monadc-bidirectional-") as directory:
            executable = Path(directory) / "host"
            result = subprocess.run(
                ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                 "-I", str(ROOT / "src/embed/include"),
                 str(BIDIRECTIONAL_FIXTURE / "host.c"),
                 str(ROOT / "libmonad-embed.a"), "-pthread", "-o", str(executable)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            result = subprocess.run([str(executable)], text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertEqual(result.stdout,
                (BIDIRECTIONAL_FIXTURE / "stdout").read_text())

    def test_live_function_cell_redefinition(self):
        with tempfile.TemporaryDirectory(prefix="monadc-live-image-") as directory:
            executable = Path(directory) / "host"
            result = subprocess.run(
                ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                 "-I", str(ROOT / "src/embed/include"), str(LIVE_FIXTURE / "host.c"),
                 str(ROOT / "libmonad-embed.a"), "-pthread", "-o", str(executable)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            result = subprocess.run([str(executable)], text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertEqual(result.stdout, (LIVE_FIXTURE / "stdout").read_text())

    def test_immutable_typed_binding_snapshots(self):
        with tempfile.TemporaryDirectory(prefix="monadc-binding-snapshot-") as directory:
            executable = Path(directory) / "host"
            result = subprocess.run(
                ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                 "-I", str(ROOT / "src/embed/include"),
                 str(SNAPSHOT_FIXTURE / "host.c"),
                 str(ROOT / "libmonad-embed.a"), "-pthread", "-o", str(executable)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            result = subprocess.run([str(executable)], text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertEqual(result.stdout, (SNAPSHOT_FIXTURE / "stdout").read_text())

    def test_nominal_foreign_object_lifetime(self):
        with tempfile.TemporaryDirectory(prefix="monadc-foreign-object-") as directory:
            executable = Path(directory) / "host"
            result = subprocess.run(
                ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                 "-I", str(ROOT / "src/embed/include"),
                 str(FOREIGN_FIXTURE / "host.c"),
                 str(ROOT / "libmonad-embed.a"), "-pthread", "-o", str(executable)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            result = subprocess.run([str(executable)], text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertEqual(result.stdout, (FOREIGN_FIXTURE / "stdout").read_text())

    def test_foreign_object_executor_and_unique_policy(self):
        with tempfile.TemporaryDirectory(prefix="monadc-foreign-executor-") as directory:
            executable = Path(directory) / "host"
            result = subprocess.run(
                ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                 "-I", str(ROOT / "src/embed/include"),
                 str(EXECUTOR_FIXTURE / "host.c"),
                 str(ROOT / "libmonad-embed.a"), "-pthread", "-o", str(executable)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            result = subprocess.run([str(executable)], text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertEqual(result.stdout, (EXECUTOR_FIXTURE / "stdout").read_text())

    def test_foreign_type_generative_reflection(self):
        with tempfile.TemporaryDirectory(prefix="monadc-foreign-reflection-") as directory:
            executable = Path(directory) / "host"
            result = subprocess.run(
                ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                 "-I", str(ROOT / "src/embed/include"),
                 str(TYPE_REFLECTION_FIXTURE / "host.c"),
                 str(ROOT / "libmonad-embed.a"), "-pthread", "-o", str(executable)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            result = subprocess.run([str(executable)], text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertEqual(result.stdout,
                (TYPE_REFLECTION_FIXTURE / "stdout").read_text())

    def test_compiler_session_transactional_foreign_import(self):
        with tempfile.TemporaryDirectory(prefix="monadc-compiler-session-") as directory:
            executable = Path(directory) / "host"
            result = subprocess.run(
                ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                 "-I", str(ROOT / "src/embed/include"),
                 str(COMPILER_IMPORT_FIXTURE / "host.c"),
                 str(ROOT / "libmonad-compiler.a"),
                 str(ROOT / "libmonad-embed.a"), "-pthread", "-o", str(executable)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            result = subprocess.run([str(executable)], text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertEqual(result.stdout,
                (COMPILER_IMPORT_FIXTURE / "stdout").read_text())


if __name__ == "__main__":
    unittest.main()
