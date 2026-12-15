"""Monad owns system semantics; JSON is an emitted artifact, never a second input."""
import copy
import json
import tempfile
import unittest
from pathlib import Path

from xos.config import ROOT, load_manifest
from xos.monad import compile_system, configured_compiler, source_fingerprint, verify_system_lock


class MonadTests(unittest.TestCase):
    def test_primary_source_is_a_typed_monad_configuration(self):
        text = (ROOT / "system.mon").read_text()
        self.assertIn("configuration xos :: System", text)
        self.assertIn("import XOS.System", text)

    def test_emitted_system_is_current(self):
        self.assertEqual(verify_system_lock(), [])

    def test_source_fingerprint_is_deterministic(self):
        self.assertEqual(source_fingerprint(ROOT), source_fingerprint(ROOT))

    def test_real_monad_compiler_emits_declared_system(self):
        compiler = configured_compiler()
        if compiler is None:
            self.skipTest("Monad compiler unavailable; see make doctor and --toolchain")
        result = compile_system(compiler=compiler)
        self.assertEqual(result, load_manifest())

    def test_real_type_error_is_rejected(self):
        compiler = configured_compiler()
        if compiler is None:
            self.skipTest("Monad compiler unavailable")
        text = (ROOT / "system.mon").read_text().replace('name = "XOS"', 'name = 42')
        with self.assertRaisesRegex(ValueError, "Monad"):
            compile_system(compiler=compiler, source=text)

    def test_changed_monad_declaration_changes_output(self):
        compiler = configured_compiler()
        if compiler is None:
            self.skipTest("Monad compiler unavailable")
        text = (ROOT / "system.mon").read_text().replace('version = "0.1.0"', 'version = "0.2.0"')
        self.assertEqual(compile_system(compiler=compiler, source=text)["version"], "0.2.0")


if __name__ == "__main__":
    unittest.main()
