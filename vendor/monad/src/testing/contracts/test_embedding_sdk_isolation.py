"""The installed compiler SDK owns its dependencies without target-side REPL code."""

import importlib.machinery
import importlib.util
import os
from pathlib import Path
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[3]


def load_make():
    loader = importlib.machinery.SourceFileLoader("monadc_sdk_isolation_make", str(ROOT / "make"))
    spec = importlib.util.spec_from_loader(loader.name, loader)
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


class EmbeddingSdkIsolationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.make = load_make()
        subprocess.run(["./make", "libmonad-compiler.a", "libmonad-compiler.so"],
                       cwd=ROOT, check=True, text=True, stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT)
        subprocess.run(["./make", "libmonad-embed.so"], cwd=ROOT, check=True,
                       text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)

    def test_source_ownership_keeps_target_evaluator_out_of_compiler_sdk(self):
        sets = self.make._source_sets()
        live_evaluator = ROOT / "src/live_eval.c"
        control_runtime = ROOT / "src/runtime_control.c"
        self.assertIn(live_evaluator, sets["compiler"])
        self.assertIn(ROOT / "src/tooling/repl.c", sets["compiler"])
        self.assertIn(control_runtime, sets["runtime"])
        self.assertNotIn(live_evaluator, sets["api"])

    def test_compiler_archive_excludes_target_runtime_dependencies(self):
        archive = subprocess.check_output(["ar", "t", str(ROOT / "libmonad-compiler.a")],
                                          text=True).splitlines()
        self.assertNotIn("live_eval.o", archive)
        self.assertNotIn("runtime_control.o", archive)
        for name in ("arena.o", "runtime.o", "runtime_errors.o"):
            self.assertIn(name, archive)
        runtime = subprocess.check_output(["ar", "t", str(self.make.BUILD_ROOT / "lib/libmonad.a")],
                                          text=True).splitlines()
        self.assertIn("runtime_control.o", runtime)
        live = subprocess.check_output(["ar", "t", str(self.make.BUILD_ROOT / "lib/libmonad-live.a")],
                                       text=True).splitlines()
        self.assertIn("live_eval.o", live)
        self.assertIn("repl.o", live)

    def test_shared_sdk_loads_eagerly_and_runs_public_session_lifecycle(self):
        library = ROOT / self.make.shared_library_name("libmonad-compiler")
        script = """
import ctypes, os, sys
library = ctypes.CDLL(sys.argv[1], mode=getattr(os, 'RTLD_NOW', 0))
session = ctypes.c_void_p()
library.monad_compiler_session_create.argtypes = [ctypes.POINTER(ctypes.c_void_p), ctypes.c_void_p]
library.monad_compiler_session_create.restype = ctypes.c_int
library.monad_compiler_session_destroy.argtypes = [ctypes.c_void_p]
library.monad_compiler_session_destroy.restype = None
assert library.monad_compiler_session_create(ctypes.byref(session), None) == 0
assert session.value
library.monad_compiler_session_destroy(session)
print('compiler SDK eager load and session lifecycle passed')
"""
        environment = os.environ.copy()
        environment["LD_LIBRARY_PATH"] = str(ROOT) + os.pathsep + environment.get("LD_LIBRARY_PATH", "")
        ran = subprocess.run([sys.executable, "-c", script, str(library)],
                             cwd=ROOT, env=environment, text=True,
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        self.assertEqual(ran.returncode, 0, ran.stdout)
        self.assertEqual(ran.stdout, "compiler SDK eager load and session lifecycle passed\n")

    def test_shared_embedding_sdk_exports_borrowed_and_scalar_accessors(self):
        library = ROOT / self.make.shared_library_name("libmonad-embed")
        output = subprocess.check_output(["nm", "-D", "--defined-only", str(library)],
                                         text=True)
        names = {line.split()[-1] for line in output.splitlines() if line.split()}
        self.assertTrue({"monad_value_car_borrowed", "monad_value_cdr_borrowed",
                         "monad_value_pair_parts_borrowed",
                         "monad_value_pair_borrowed",
                         "monad_value_i64_pair_step_borrowed",
                         "monad_dynamic_binding_get_i64",
                         "monad_dynamic_binding_borrow_i64",
                         "monad_dynamic_binding_set_i64"} <= names)


if __name__ == "__main__":
    unittest.main()
