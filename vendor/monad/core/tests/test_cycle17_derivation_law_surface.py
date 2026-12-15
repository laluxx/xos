"""Cycle 17 source-only regression tests for arrow-free nullary laws.

These tests do not run the Monad compiler and make no soundness claim.
"""
from __future__ import annotations

import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

CORE = Path(__file__).resolve().parents[1]
SCRIPT = CORE / 'tests/check_derivation_laws.py'
SPEC = importlib.util.spec_from_file_location('check_derivation_laws', SCRIPT)
assert SPEC and SPEC.loader
MOD = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = MOD
SPEC.loader.exec_module(MOD)


class NullaryLawSurfaceTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix='monad-cycle17-')
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name) / 'core'
        for source in MOD.proof_sources(CORE):
            dest = self.root / source.relative_to(CORE)
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, dest)

    def test_source_tree_has_no_legacy_nullary_laws(self):
        self.assertEqual(MOD.find_legacy_laws(self.root), [])

    def test_full_paper_laws_retained_not_erased(self):
        contents = '\n'.join(p.read_text() for p in MOD.proof_sources(self.root))
        for name in ('example-is-valid', 'explicit-evidence-passes',
                     'plus-schema-is-checked', 'quotation-sound-example',
                     'requested-root-checked', 'beta-contracts',
                     'plus-notation-is-constructive'):
            with self.subTest(law=name):
                self.assertIn('law ' + name + ' :: Bool', contents)

    def test_reintroducing_old_arrow_fails_at_correct_line(self):
        file = self.root / 'Logic/Derivation/Indexed.mon'
        before = file.read_text()
        old = 'law quotation-sound-example :: Bool\n    quotation-valid?'
        self.assertIn(old, before)
        file.write_text(before.replace(old,
            'law quotation-sound-example :: Bool\n    -> quotation-valid?', 1))
        issues = MOD.find_legacy_laws(self.root)
        self.assertEqual(len(issues), 1)
        self.assertEqual(issues[0].path.as_posix(), 'Logic/Derivation/Indexed.mon')
        self.assertEqual(issues[0].declaration, 'quotation-sound-example')
        self.assertGreater(issues[0].line, 1)

    def test_guard_and_function_arrows_are_not_modified_or_rejected(self):
        file = self.root / 'Logic/Derivation/Indexed.mon'
        file.write_text(file.read_text() + '\n| a guard remains: pattern -> value\n'
                        + 'method deliberately-new :: Int -> Int\n'
                        + '  x -> x\n')
        self.assertEqual(MOD.find_legacy_laws(self.root), [])

    def test_comments_before_code_marker_are_ignored(self):
        file = self.root / 'Logic/Derivation/Indexed.mon'
        file.write_text('law historical :: Bool\n    -> False\n\n' + file.read_text())
        self.assertEqual(MOD.find_legacy_laws(self.root), [])

    def test_cli_fails_closed_on_legacy_form(self):
        file = self.root / 'Logic/Derivation.mon'
        file.write_text(file.read_text().replace(
            'law example-is-valid :: Bool\n    check-derivation',
            'law example-is-valid :: Bool\n    -> check-derivation', 1))
        result = subprocess.run([sys.executable, '-B', str(SCRIPT),
                                 '--core', str(self.root)], text=True,
                                capture_output=True, timeout=10)
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn('LAW-NULLARY', result.stdout)
        self.assertNotIn('SOURCE-STYLE:', result.stdout)

    def test_cli_valid_and_missing_baseline(self):
        ok = subprocess.run([sys.executable, '-B', str(SCRIPT),
                             '--core', str(self.root)], text=True,
                            capture_output=True, timeout=10)
        self.assertEqual(ok.returncode, 0, ok.stdout + ok.stderr)
        self.assertIn('NO Monad compilation', ok.stdout)
        (self.root / 'Logic/Derivation.mon').unlink()
        missing = subprocess.run([sys.executable, '-B', str(SCRIPT),
                                  '--core', str(self.root)], text=True,
                                 capture_output=True, timeout=10)
        self.assertEqual(missing.returncode, 1)
        self.assertIn('MISSING', missing.stdout)

    def test_native_gate_checks_style_before_compiler_presence(self):
        source = (CORE / 'tests/run_derivation_cycle14_native.sh').read_text()
        self.assertIn('check_derivation_laws.py', source)
        self.assertLess(source.index('check_derivation_laws.py'),
                        source.index('if [[ ! -x "$MONAD_BIN"'))
        self.assertIn('"$MONAD_BIN" test "$source"', source)


if __name__ == '__main__':
    unittest.main()
