"""Persistent image values, raw scalar cells, and redefinition integration."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[3]


class LiveBindingRegressions(unittest.TestCase):
    @unittest.skipIf(os.name == "nt", "live compiler archive linking is a Unix contract")
    def test_live_values_and_redefinition_keep_raw_scalar_storage(self):
        subprocess.run(["./make", "libs"], cwd=ROOT, check=True,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        llvm = shlex.split(subprocess.check_output(
            ["llvm-config", "--ldflags", "--libs", "core", "orcjit", "native",
             "passes", "--system-libs"], text=True))
        with tempfile.TemporaryDirectory(prefix="monadc-live-bindings-") as temp:
            binary = Path(temp) / "host"
            build = subprocess.run([
                "cc", "-std=c11", "-O2", "-g", "-Wall", "-Wextra", "-Werror",
                "-pthread", "-rdynamic", "-iquote", str(ROOT / "src"),
                "-I", str(ROOT / "src/include"),
                str(ROOT / "src/embed/tests/live_bindings_regression.c"),
                str(ROOT / "build/lib/libmonad-live.a"),
                str(ROOT / "build/lib/libmonad-compiler.a"),
                str(ROOT / "build/lib/libmonad.a"),
                "-lreadline", "-lclang", "-lgmp", "-ldl", "-lm", *llvm,
                "-o", str(binary),
            ], cwd=ROOT, capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(binary)], cwd=ROOT,
                                 env={**os.environ, "MONAD_CORE": str(ROOT / "core"),
                                      "XDG_CACHE_HOME": temp},
                                 capture_output=True, text=True, timeout=30)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertEqual(run.stdout, "", run.stdout)
            self.assertEqual(run.stderr, "", run.stderr)


if __name__ == "__main__":
    unittest.main()
