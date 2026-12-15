import os
import pathlib
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[3]
FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/codegen-convergence/atom.embedding.43.codegen-convergence.production-conditional"


class EmbeddingCodegenConvergenceTest(unittest.TestCase):
    def test_runtime_source_uses_production_expression_semantics(self):
        with tempfile.TemporaryDirectory(prefix="monadc-codegen-convergence-") as directory:
            executable = pathlib.Path(directory) / "host"
            subprocess.run(
                [
                    "cc", "-std=c99", "-I", str(ROOT / "src/embed/include"),
                    str(FIXTURE / "host.c"), "-L", str(ROOT),
                    "-Wl,-rpath," + str(ROOT), "-lmonad-compiler", "-lmonad-embed",
                    "-o", str(executable),
                ],
                check=True,
                cwd=ROOT,
            )
            completed = subprocess.run(
                [str(executable)], text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                env={**os.environ, "LD_LIBRARY_PATH": str(ROOT)},
            )
            self.assertEqual(completed.returncode, 0, completed.stdout)
            self.assertEqual(completed.stdout, (FIXTURE / "stdout").read_text())


if __name__ == "__main__":
    unittest.main()
