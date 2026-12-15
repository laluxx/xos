"""Standalone `monad clean` removes only compiler-owned local artifacts."""

import importlib.machinery
import importlib.util
from pathlib import Path
import os
import subprocess
import sys
import tempfile
import unittest
from types import SimpleNamespace
from unittest import mock


from src.testing.monad_binary import resolve_monad_binary
ROOT = Path(__file__).resolve().parents[3]


def load_make_tool():
    loader = importlib.machinery.SourceFileLoader(
        "monadc_make_clean_core_contract", str(ROOT / "make"))
    spec = importlib.util.spec_from_loader(loader.name, loader)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


class CleanCommandTests(unittest.TestCase):
    def test_standalone_clean_preserves_sources_and_removes_generated_files(self):
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            preserved = {
                "Chip8.mon": "module Chip8 []\n",
                "Display.mon": "module Display []\n",
                "README.org": "#+TITLE: Chip8\n",
                "notes.txt": "not a compiler artifact\n",
            }
            for name, contents in preserved.items():
                (work / name).write_text(contents)

            generated = [
                "Chip8", "Chip8.mqti", "Display.module.mqti",
                "Display.module.o", "Chip8.o", "Chip8.ll", "Chip8.s",
                "Chip8.mo", "Display.module.mo", "Chip8.mldstate",
                "Display.module.msem",
            ]
            for name in generated:
                path = work / name
                path.write_text("generated\n")
            os.chmod(work / "Chip8", 0o755)
            unrelated_executable = work / "rom-tool"
            unrelated_executable.write_text("#!/bin/sh\n")
            os.chmod(unrelated_executable, 0o755)

            cleaned = subprocess.run(
                [str(resolve_monad_binary()), "clean"], cwd=work,
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )

            self.assertEqual(cleaned.returncode, 0, cleaned.stderr)
            self.assertIn("standalone", cleaned.stdout.lower())
            self.assertEqual(
                sorted(path.name for path in work.iterdir()),
                sorted([*preserved, "rom-tool"]),
            )

    def test_project_clean_does_not_follow_a_build_directory_symlink(self):
        binary = resolve_monad_binary()
        if os.name == "nt":
            self.skipTest("symlink cleanup contract requires POSIX lstat")
        with tempfile.TemporaryDirectory(prefix="monadc-clean-symlink-") as directory:
            root = Path(directory)
            project = root / "project"
            outside = root / "outside"
            (project / "src").mkdir(parents=True)
            outside.mkdir()
            marker = outside / "preserve.txt"
            marker.write_text("outside project data\n", encoding="utf-8")
            (project / "package.yaml").write_text(
                "name: sample\n"
                "executables:\n"
                "  sample:\n"
                "    main: Main.mon\n"
                "    source-dirs: src\n",
                encoding="utf-8",
            )
            (project / "src" / "Main.mon").write_text(
                "(module Main)\n",
                encoding="utf-8",
            )
            try:
                (project / "build").symlink_to(outside, target_is_directory=True)
            except OSError as error:
                self.skipTest(f"cannot create a directory symlink: {error}")

            cleaned = subprocess.run(
                [str(binary), "clean"],
                cwd=project,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                check=False,
            )

            self.assertEqual(cleaned.returncode, 0, cleaned.stderr)
            self.assertEqual(marker.read_text(encoding="utf-8"), "outside project data\n")
            self.assertFalse((project / "build").is_symlink())


class MakeCoreCleanTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.make_tool = load_make_tool()

    def _run_clean(self, root, args):
        with (
            mock.patch.object(self.make_tool, "ROOT", root),
            mock.patch.object(self.make_tool, "parse_make_var", return_value=""),
        ):
            return self.make_tool.command_clean(args, None)

    def test_core_scope_removes_generated_outputs_and_preserves_authored_files(self):
        with tempfile.TemporaryDirectory(prefix="monadc-make-clean-core-") as directory:
            root = Path(directory)
            core = root / "core"
            authored = {
                "Syntax/Agda.mon": "module Syntax.Agda []\n",
                "proofs/Cycle.agda": "module Cycle where\n",
                "tests/check.py": "print('check')\n",
                "tests/run.sh": "#!/bin/sh\n",
                "tests/run-cycle": "#!/bin/sh\n",
                "docs/README.org": "#+TITLE: Core\n",
                "tests/fixtures/cycle21-identity.json": '{"proof": true}\n',
            }
            generated = {
                "Syntax/Reader.ll",
                "Syntax/Reader.module.mo",
                "Logic/Derivation/Refinement.mldstate",
                "prelude/Data/Nat.o",
                "prelude/Data/Bool.json",
            }
            for relative, contents in authored.items():
                path = core / relative
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(contents, encoding="utf-8")
            for relative in generated:
                path = core / relative
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text("generated\n", encoding="utf-8")
            native_binary = core / "prelude" / "Data" / "Bool"
            native_binary.write_bytes(b"\x7fELF\x02\x01\x01\x00")
            native_binary.chmod(0o755)
            (core / "tests" / "run-cycle").chmod(0o755)
            outside = root / "build" / "compiler.ll"
            outside.parent.mkdir(parents=True)
            outside.write_text("generated outside core\n", encoding="utf-8")

            self.assertEqual(self._run_clean(root, ["core"]), 0)
            self.assertTrue(all((core / relative).is_file() for relative in authored))
            self.assertTrue(all(not (core / relative).exists() for relative in generated))
            self.assertFalse(native_binary.exists())
            self.assertTrue(outside.is_file())

    def test_core_tar_cleans_then_reuses_the_existing_tar_handler(self):
        events = []

        def clean(args, ctx):
            events.append(("clean", args, ctx))
            return 0

        def tar(args, ctx):
            events.append(("tar", args, ctx))
            return 17

        ctx = SimpleNamespace()
        with mock.patch.object(self.make_tool, "command_clean", side_effect=clean), \
             mock.patch.object(self.make_tool, "run_tar", side_effect=tar):
            result = self.make_tool.command_core(["tar", "--thin"], ctx)

        self.assertEqual(result, 17)
        self.assertEqual(
            [(name, args) for name, args, _ctx in events],
            [("clean", ["core"]), ("tar", ["--thin"])],
        )
        self.assertTrue(all(event_ctx is ctx for _, _, event_ctx in events))

    def test_core_check_reports_only_core_artifacts_without_removing_them(self):
        with tempfile.TemporaryDirectory(prefix="monadc-make-clean-core-check-") as directory:
            root = Path(directory)
            core_artifact = root / "core" / "Syntax" / "Reader.ll"
            core_artifact.parent.mkdir(parents=True)
            core_artifact.write_text("generated\n", encoding="utf-8")
            outside_artifact = root / "outside.ll"
            outside_artifact.write_text("generated outside core\n", encoding="utf-8")

            self.assertEqual(
                self._run_clean(root, ["core", "--check", "--verbose"]), 1)
            self.assertTrue(core_artifact.is_file())
            self.assertTrue(outside_artifact.is_file())


if __name__ == "__main__":
    unittest.main()
