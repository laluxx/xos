"""Cycle 16: self-contained source-distribution and native-gate preflight tests.

Tests source inventory, import closure, dependency cycles, paper availability,
and fail-closed behavior. These are NOT monadc compilation tests.
"""
from __future__ import annotations

from pathlib import Path
import importlib.util
import shutil
import subprocess
import sys
import tempfile
import unittest

CORE = Path(__file__).resolve().parents[1]
SCRIPT = CORE / 'tests/check_core_snapshot.py'
spec = importlib.util.spec_from_file_location('core_snapshot', SCRIPT)
assert spec and spec.loader
# dataclasses resolves annotations through the module's entry in sys.modules.
module = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = module
spec.loader.exec_module(module)


class SnapshotIntegrityTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name) / 'core'
        required = module.REQUIRED_SOURCES + module.REQUIRED_DOCS + module.REQUIRED_FIXTURES
        for relative in required:
            dst = self.root / relative
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(CORE / relative, dst)
        # Copy exactly the source dependencies of the checked modules. A
        # corrupt/missing prelude dependency must not be hidden by the host.
        for relative in module.REQUIRED_SOURCES:
            source = (CORE / relative).read_text()
            for dep in module.IMPORT.findall(source):
                existing = module.local_source(CORE, dep)
                assert existing is not None, dep
                rel = existing.relative_to(CORE)
                dst = self.root / rel
                if not dst.is_file():
                    dst.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(existing, dst)

    def errors(self):
        return [f for f in module.inspect(self.root) if f.severity == 'FAIL']

    def test_valid_complete_snapshot(self):
        self.assertEqual(self.errors(), [])

    def test_missing_navigation_is_a_blocker(self):
        (self.root / 'Logic/Derivation/Navigation.mon').unlink()
        self.assertTrue(any(f.code == 'MISSING' for f in self.errors()))
        self.assertTrue(any(f.code == 'IMPORT' for f in self.errors()))

    def test_missing_paper_is_a_blocker(self):
        (self.root / 'docs/Derivation-Admissibility.org').unlink()
        self.assertTrue(any(f.code == 'MISSING' for f in self.errors()))

    def test_broken_local_import_is_a_blocker(self):
        target = self.root / 'Logic/Derivation/Navigation.mon'
        target.write_text(target.read_text() + '\nimport Logic.Derivation.DoesNotExist\n')
        self.assertTrue(any(f.code == 'IMPORT' for f in self.errors()))

    def test_module_path_mismatch_is_a_blocker(self):
        path = self.root / 'Logic/Derivation/Navigation.mon'
        path.write_text(path.read_text().replace('module Logic.Derivation.Navigation where',
                                                 'module Logic.Derivation.Other where'))
        self.assertTrue(any(f.code == 'MODULE' for f in self.errors()))

    def test_import_cycle_is_a_blocker(self):
        path = self.root / 'Logic/Derivation/Refinement.mon'
        path.write_text(path.read_text().replace('import Logic.Derivation.ConcreteSearch',
                                                 'import Logic.Derivation.ConcreteSearch\nimport Logic.Derivation.Navigation'))
        self.assertTrue(any(f.code == 'CYCLE' for f in self.errors()))

    def test_historical_duplicate_is_warning_not_deletion(self):
        path = self.root / 'prelude/Data/old-Tuple.mon'
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text('module Data.Tuple where\n')
        findings = module.inspect(self.root)
        self.assertTrue(any(f.code == 'HISTORICAL_DUPLICATE' and f.severity == 'WARN'
                            for f in findings))
        self.assertFalse(any(f.severity == 'FAIL' for f in findings))
        self.assertTrue(path.is_file())

    def test_command_line_returns_nonzero_for_missing_inputs(self):
        good = subprocess.run([sys.executable, '-B', str(SCRIPT), '--core', str(self.root)],
                              capture_output=True, text=True, timeout=10)
        self.assertEqual(good.returncode, 0, good.stdout + good.stderr)
        self.assertIn('NO native compilation', good.stdout)
        (self.root / 'docs/Derivation-Navigation.org').unlink()
        bad = subprocess.run([sys.executable, '-B', str(SCRIPT), '--core', str(self.root)],
                             capture_output=True, text=True, timeout=10)
        self.assertEqual(bad.returncode, 1)
        self.assertIn('FAIL [MISSING]', bad.stdout)
        self.assertNotIn('PASS:', bad.stdout)

    def test_gate_runs_source_preflight_before_native(self):
        source = (CORE / 'tests/run_derivation_cycle14_native.sh').read_text()
        self.assertLess(source.index('check_core_snapshot.py'),
                        source.index('if [[ ! -x "$MONAD_BIN"'))
        self.assertIn('set -euo pipefail', source)


if __name__ == '__main__':
    unittest.main()
