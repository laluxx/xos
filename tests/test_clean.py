"""Deep clean is workspace-scoped and preserves source and lock inputs."""
import tempfile
import unittest
from pathlib import Path

from xos.clean import clean_source_artifacts


class CleanTests(unittest.TestCase):
    def test_removes_generated_artifacts_and_preserves_source(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for name in ["System.mon", "flake.lock", "xos.json", "README.org", "boot.iso", "disk.qcow2", "bad.pyc"]:
                (root / name).write_text("content")
            (root / "__pycache__").mkdir()
            (root / "__pycache__/file.pyc").write_text("generated")
            (root / "imports").mkdir()
            (root / "imports/asset.qsb").write_bytes(b"source asset")
            removed = clean_source_artifacts(root)
            self.assertEqual(len(removed), 4)
            for name in ["System.mon", "flake.lock", "xos.json", "README.org", "imports/asset.qsb"]:
                self.assertTrue((root / name).exists(), name)
            for name in ["boot.iso", "disk.qcow2", "bad.pyc", "__pycache__"]:
                self.assertFalse((root / name).exists(), name)

    def test_dry_run_changes_nothing(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "boot.iso").write_bytes(b"image")
            self.assertTrue(clean_source_artifacts(root, dry_run=True))
            self.assertTrue((root / "boot.iso").exists())

    def test_never_follows_a_symlink_outside_the_repository(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / "root"
            outside = Path(directory) / "outside"
            root.mkdir()
            outside.mkdir()
            (outside / "data.iso").write_bytes(b"keep")
            (root / "result").symlink_to(outside, target_is_directory=True)
            clean_source_artifacts(root)
            self.assertFalse((root / "result").exists())
            self.assertTrue((outside / "data.iso").exists())
