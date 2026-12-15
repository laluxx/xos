"""Run the runtime's strict standalone fixtures against the public archive."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import patch
import importlib.machinery
import importlib.util
import sys

ROOT = Path(__file__).resolve().parents[3]


class RuntimeCommandTests(unittest.TestCase):
    def test_frontend_limits_jobs_and_preserves_failure(self):
        loader = importlib.machinery.SourceFileLoader("monad_runtime_make", str(ROOT / "make"))
        spec = importlib.util.spec_from_loader(loader.name, loader)
        module = importlib.util.module_from_spec(spec)
        sys.modules[loader.name] = module
        loader.exec_module(module)
        with patch.object(module.subprocess, "run", side_effect=[
                SimpleNamespace(returncode=0),
                SimpleNamespace(returncode=7)]) as run:
            self.assertEqual(module.command_embedding_runtime_tests(["--sanitize"],
                             SimpleNamespace(jobs=3)), 7)
            self.assertEqual(run.call_args_list[0].args[0],
                             ["make", "-C", str(ROOT / "src/embed"), "-j3", "sanitize"])
            self.assertEqual(run.call_args_list[1].args[0],
                             ["make", "-C", str(ROOT / "src/embed"), "-j3", "test-compare"])
        self.assertIn("test-embed-runtime", module.COMMANDS)


class RuntimeSubsystemTests(unittest.TestCase):
    def test_extracted_standalone_gate_does_not_import_parent_tree(self):
        with tempfile.TemporaryDirectory(prefix="monad-embed-extracted-") as temp:
            isolated_root = Path(temp) / "monad"
            embed_copy = isolated_root / "src/embed"
            embed_copy.parent.mkdir(parents=True)
            shutil.copytree(ROOT / "src/embed", embed_copy,
                            ignore=shutil.ignore_patterns("build", "__pycache__"))
            result = subprocess.run(
                ["make", "-C", str(embed_copy), "-j2", "test"],
                cwd=isolated_root, capture_output=True, text=True, timeout=180)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("allocation-failure sweeps passed", result.stdout)

    def test_runtime_and_surface_regressions(self):
        subprocess.run(["./make", "libmonad-embed.a"], cwd=ROOT, check=True,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        sources = sorted((ROOT / "src/embed/tests").glob("*regression.c"))
        with tempfile.TemporaryDirectory(prefix="monad-runtime-subsystem-") as temp:
            for source in sources:
                if source.name == "live_bindings_regression.c":
                    continue  # Requires the full live compiler, tested separately.
                with self.subTest(source=source.name):
                    binary = Path(temp) / source.stem
                    command = [
                        "cc", "-std=c11", "-O2", "-g", "-Wall", "-Wextra",
                        "-Wpedantic", "-Werror", "-I", str(ROOT / "src/embed/include"),
                        str(source), str(ROOT / "libmonad-embed.a"), "-pthread",
                    ]
                    if source.name == "allocation_failure_regression.c":
                        command.extend([
                            "-Wl,--wrap=malloc", "-Wl,--wrap=calloc",
                            "-Wl,--wrap=realloc", "-Wl,--wrap=free",
                        ])
                    command.extend(["-o", str(binary)])
                    build = subprocess.run(command, capture_output=True, text=True)
                    self.assertEqual(build.returncode, 0, build.stderr)
                    result = subprocess.run([str(binary)], capture_output=True,
                                            text=True, timeout=30)
                    self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == "__main__":
    unittest.main()
