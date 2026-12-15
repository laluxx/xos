"""Differentially compare certified object-file and ORC scalar exports."""

import os
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
FIXTURE = (ROOT / "src/testing/contracts/fixtures/embedding/branches/"
           "backend-differential/atom.embedding.48.backend-differential.scalar")
SOURCE = """\
define dual_i8 :: I8 -> I8
  value -> value

define dual_u8 :: U8 -> U8
  value -> value

define dual_i16 :: I16 -> I16
  value -> value

define dual_u16 :: U16 -> U16
  value -> value

define dual_i32 :: I32 -> I32
  value -> value

define dual_u32 :: U32 -> U32
  value -> value

define dual_i64 :: Int -> Int
  value -> value

define dual_u64 :: U64 -> U64
  value -> value

define dual_f32 :: F32 -> F32
  value -> value

define dual_f64 :: Float -> Float
  value -> value
"""


class NativeBackendDifferentialTests(unittest.TestCase):
    def test_certified_object_file_and_orc_exports_agree(self):
        with tempfile.TemporaryDirectory(prefix="monadc-native-backends-") as td:
            directory = Path(td)
            source = directory / "differential.mon"
            object_file = source.with_suffix(".o")
            object_shared = directory / "differential.so"
            batch_executable = directory / "batch"
            host = directory / "host"
            source.write_text(SOURCE, encoding="utf-8")
            monad = Path(os.environ.get("MONAD_BINARY", ROOT / "build/bin/monad"))

            emitted = subprocess.run(
                [str(monad), "--emit-obj", str(source), "-o",
                 str(batch_executable)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, check=False)
            self.assertEqual(emitted.returncode, 0, emitted.stdout)
            shared = subprocess.run(
                ["cc", "-shared", str(object_file), "-o", str(object_shared)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, check=False)
            self.assertEqual(shared.returncode, 0, shared.stdout)

            llvm_flags = subprocess.check_output(
                ["llvm-config", "--ldflags", "--libs", "core", "orcjit",
                 "native", "passes", "--system-libs"], text=True).split()
            built = subprocess.run(
                ["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-rdynamic",
                 "-I", str(ROOT / "src/embed/include"), str(FIXTURE / "host.c"),
                 str(ROOT / "build/lib/libmonad-compiler.a"),
                 str(ROOT / "build/lib/libmonad-embed.a"),
                 "-Wl,--undefined=rt_list_cons", str(ROOT / "build/lib/libmonad.a"),
                 "-pthread", "-lm", "-lgmp",
                 "-lclang", "-ldl", *llvm_flags, "-o", str(host)],
                cwd=ROOT, text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, check=False)
            self.assertEqual(built.returncode, 0, built.stdout)
            ran = subprocess.run(
                [str(host), str(object_shared), str(source)], cwd=ROOT,
                text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                check=False, timeout=180)
            self.assertEqual(ran.returncode, 0, ran.stdout)
            self.assertEqual(ran.stdout,
                             (FIXTURE / "stdout").read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
