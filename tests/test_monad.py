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

    def test_missing_catalogue_is_generated_before_serving(self):
        from unittest.mock import patch
        from xos.monad import ensure_configured
        with patch("xos.monad.verify_system_lock", side_effect=[["missing"], []]), patch("xos.monad.configured_compiler", return_value=Path("/compiler")), patch("xos.monad.configure", return_value=0) as configure:
            ensure_configured()
        configure.assert_called_once()

    def test_source_edit_during_compilation_cannot_publish_a_lock(self):
        from unittest.mock import patch
        from xos.monad import configure
        manifest = load_manifest()
        catalogue = json.loads((ROOT / "profiles.json").read_text())
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for name in ("system.mon", "profiles.mon", "XOS/System.mon", "XOS/Profiles.mon"):
                target = root / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes((ROOT / name).read_bytes())
            (root / "compiler").write_bytes(b"compiler fixture")
            with patch("xos.monad.ROOT", root), patch("xos.monad.source_fingerprint", side_effect=["before", "after"]), patch("xos.monad.compile_system", return_value=manifest), patch("xos.monad.compile_module", return_value=catalogue), patch("xos.monad.configured_compiler", return_value=root / "compiler"), patch("xos.inventory.write_inventory"):
                with self.assertRaisesRegex(ValueError, "changed during compilation"):
                    configure()
            self.assertFalse((root / "system.lock.json").exists())


if __name__ == "__main__":
    unittest.main()
