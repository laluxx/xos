"""Imports are deterministic source snapshots with hashes and provenance."""
import tempfile
import unittest
from pathlib import Path

from xos.inventory import allowed_file, inventory, verify_imports, refresh_imports
from xos.config import ROOT


class ImportTests(unittest.TestCase):
    def test_source_files_allowed(self):
        for name in ["init.el", "shell.qml", "config.fish", "kitty.conf", "policy.js", "icon.svg"]:
            with self.subTest(name=name):
                self.assertTrue(allowed_file(Path(name)))

    def test_state_secrets_and_build_outputs_excluded(self):
        for name in ["history", ".authinfo", "secrets.json", "token.json", "fish_variables",
                     "places.eld", "test.elc", "#init.el#", "init.el~", ".env",
                     "private.key", "cookies.sqlite", ".git/config", "elpa/package.el",
                     ".terminal-python/bin/python", "__pycache__/test.pyc",
                     "build/report.json", ".build/reports/check.xml", "dist/app.js", "CMakeFiles/generated.c"]:
            with self.subTest(name=name):
                self.assertFalse(allowed_file(Path(name)))

    def test_import_hashes_match(self):
        self.assertEqual(verify_imports(ROOT), [])

    def test_inventory_deterministic(self):
        self.assertEqual(inventory(ROOT), inventory(ROOT))

    def test_detects_external_commands(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            (path / "shell.qml").write_text('Process { command: ["wpctl", "get-volume"] }')
            result = inventory(path)
            self.assertIn("wpctl", {r["command"] for r in result["detected"]})

    def test_intentional_edits_and_deletions_can_be_reviewed(self):
        import hashlib
        import json
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            file = root / "imports/kitty/kitty.conf"
            file.parent.mkdir(parents=True)
            file.write_text("original")
            digest = hashlib.sha256(file.read_bytes()).hexdigest()
            record = {"schema": 1, "files": [{"path": "imports/kitty/kitty.conf", "source": "~/.config/kitty/kitty.conf", "sha256": digest}]}
            (root / "imports.json").write_text(json.dumps(record))
            file.write_text("edited")
            self.assertTrue(verify_imports(root))
            refresh_imports(root)
            self.assertEqual(verify_imports(root), [])
            updated = json.loads((root / "imports.json").read_text())["files"][0]
            self.assertEqual(updated["original_sha256"], digest)
            self.assertEqual(updated["status"], "modified")
            file.unlink()
            refresh_imports(root)
            self.assertEqual(verify_imports(root), [])
            updated = json.loads((root / "imports.json").read_text())["files"][0]
            self.assertEqual(updated["status"], "deleted")


if __name__ == "__main__":
    unittest.main()
