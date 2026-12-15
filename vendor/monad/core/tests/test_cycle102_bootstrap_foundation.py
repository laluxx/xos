"""Cycle 102 source-integrity, staged closure, and independent finite-model tests.

DOES NOT execute .mon files or claim actual native compiler acceptance.
"""
from __future__ import annotations

import importlib.util
import json
import os
import random
import re
import sys
import subprocess
import tempfile
import unittest
from pathlib import Path

CORE = Path(__file__).resolve().parents[1]
TOOL = CORE / 'tools/cycle102_bootstrap_stages.py'
MANIFEST = CORE / 'bootstrap/cycle102-stages.json'
NATIVE = CORE / 'tests/run_cycle102_monadc.sh'
FOUNDATION = CORE / 'Syntax/Agda/Core/Checkers/KernelBootstrapFoundation.mon'
CANARIES = CORE / 'Syntax/Agda/Core/Checkers/KernelBootstrapFoundationCanaries.mon'

sys.path.insert(0, str(CORE / 'tools'))
spec = importlib.util.spec_from_file_location('cycle102_stages', TOOL)
assert spec and spec.loader
stages_tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(stages_tool)

class MonadFoundationContract(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.foundation = FOUNDATION.read_text('utf8')
        cls.canaries = CANARIES.read_text('utf8')

    def test_single_existing_scoped_syntax(self):
        for text in (self.foundation, self.canaries):
            self.assertIn('import Syntax.Agda.Core.Syntax.Term', text)
            self.assertIn('import Syntax.Agda.Core.Syntax.Substitute', text)
            for forbidden in ('postulate ', 'unsafeCoerce', 'data SCExpr ::',
                              'data KernelSignature ::', 'data KernelHasType ::'):
                self.assertNotIn(forbidden, text)

    def test_constructive_certificates_indexed_to_exact_goal(self):
        for token in ('FoundationCertificate :: FoundationGoal → Set',
                      'CompareScoped n left right', 'CompareMaps n m σ τ',
                      'CheckBinderSquares n m k σ τ',
                      'CheckStructuralFusion n m k σ τ t',
                      'EqualImages σ τ', 'CertifiedBinderFusion σ τ',
                      'FusionDerivation σ τ t'):
            self.assertIn(token, self.foundation)

    def test_proof_sources_from_existing_decisions(self):
        for token in ('same-scoped left right', 'Just refl',
                      'check-pointwise σ τ', 'check-binder-fusion σ τ',
                      'derive-fusion fuel σ τ t',
                      'substitution-extensionality images',
                      'binder-fusion-one witness',
                      'binder-fusion-two witness',
                      'fusion-identity derivation'):
            self.assertIn(token, self.foundation)

    def test_batch_rejects_atomically_and_preserves_goal_indices(self):
        for token in ('FoundationBatch :: List FoundationGoal → Set',
                      'FoundationCertificate goal → FoundationBatch rest',
                      'check-foundation-batch-at', 'FailedAt position err',
                      'Right (BatchCons certificate certified)'):
            self.assertIn(token, self.foundation)

    def test_36_distinct_actual_monad_canaries(self):
        cases = [int(n) for n in re.findall(r'FoundationCaseOf\s+(102\d\d)', self.canaries)]
        self.assertEqual(cases, list(range(10201, 10237)))
        self.assertIn('foundation-canaries = foundation-equality-cases ++ foundation-map-cases ++',
                      self.canaries)
        self.assertIn('foundation-other-syntax-cases', self.canaries)

    def test_negative_cases_are_reason_sensitive(self):
        for token in ('MustRejectScoped DifferentScopedTerms',
                      'MustRejectImage index', 'DifferentImage actual',
                      'same-foundation-number index actual',
                      'False → FailedFoundation number',
                      'MustCertify → FailedFoundation number'):
            self.assertIn(token, self.canaries)
        self.assertNotIn('MustRejectExhaustion', self.canaries)

    def test_dependent_J_two_binder_and_case_coverage(self):
        for token in ('dependent-J = ElimJ', 'V (FS (FS FZ))',
                      'dependent-sigma = Sigma',
                      'open-case = Case', 'open-record = Record',
                      'open-let = Let', 'open-projection = Proj',
                      'open-ascription = Ascribe',
                      'CheckStructuralFusion 1 0 0 σ τ dependent-J'):
            self.assertIn(token, self.canaries)

class BootstrapStages(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.current = stages_tool.stages(CORE)
        cls.pinned = json.loads(MANIFEST.read_text('utf8'))

    def test_manifest_matches_all_actual_modules_and_hashes(self):
        self.assertEqual(self.current, self.pinned)
        self.assertEqual(stages_tool.serialized(self.current), MANIFEST.read_bytes())

    def test_real_stage_counts(self):
        counts = [(s['stage'], s['module_count']) for s in self.current['stages']]
        self.assertEqual(counts, [('syntax', 22), ('equality', 24),
                                  ('algebra', 31), ('canaries', 32), ('full', 161)])

    def test_first_four_stages_are_strictly_cumulative(self):
        previous = set()
        for row in self.current['stages'][:4]:
            names = {m['module'] for m in row['modules']}
            self.assertLess(len(previous), len(names))
            self.assertTrue(previous.issubset(names))
            previous = names

    def test_full_bootstrap_is_explicitly_separate_entrypoint(self):
        row = self.current['stages'][-1]
        self.assertTrue(row['independent_entrypoint'])
        self.assertEqual(row['required_cases'], 24)
        self.assertEqual(self.current['stages'][-2]['required_cases'], 36)

    def test_every_staged_import_is_topologically_ordered(self):
        for stage in self.current['stages']:
            index = {r['module']: i for i, r in enumerate(stage['modules'])}
            for record in stage['modules']:
                for parent in record['imports']:
                    self.assertLess(index[parent], index[record['module']])

    def test_detect_stale_manifest(self):
        with tempfile.TemporaryDirectory() as folder:
            missing = Path(folder) / 'stale.json'
            missing.write_text('{}\n')
            result = subprocess.run(['python3', '-B', str(TOOL), '--core', str(CORE),
                                     '--manifest', str(missing), '--check'],
                                    text=True, capture_output=True)
            self.assertEqual(result.returncode, 1)
            self.assertIn('manifest stale', result.stderr)

    def test_topological_module_listing(self):
        result = subprocess.run(['python3', '-B', str(TOOL), '--core', str(CORE),
                                 '--list', '--stage', 'canaries'], text=True,
                                capture_output=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(len(result.stdout.splitlines()), 32)
        self.assertTrue(result.stdout.splitlines()[-1].endswith('KernelBootstrapFoundationCanaries.mon'))

    def test_no_native_driver_is_blocked_not_pass(self):
        env = os.environ.copy()
        env.pop('MONAD_CYCLE102_NATIVE_DRIVER', None)
        result = subprocess.run(['bash', str(NATIVE)], cwd=CORE.parent, env=env,
                                text=True, capture_output=True)
        self.assertEqual(result.returncode, 2, result.stdout + result.stderr)
        self.assertIn('BLOCKED:', result.stderr)

    def test_missing_native_driver_is_blocked(self):
        env = os.environ.copy()
        env['MONAD_CYCLE102_NATIVE_DRIVER'] = '/nonexistent/monadc'
        result = subprocess.run(['bash', str(NATIVE)], cwd=CORE.parent, env=env,
                                text=True, capture_output=True)
        self.assertEqual(result.returncode, 2, result.stdout + result.stderr)

    def test_native_driver_rejection_fails_closed(self):
        with tempfile.TemporaryDirectory() as folder:
            script = Path(folder) / 'reject.sh'
            script.write_text('#!/bin/sh\nexit 7\n')
            script.chmod(0o700)
            env = os.environ.copy()
            env['MONAD_CYCLE102_NATIVE_DRIVER'] = str(script)
            result = subprocess.run(['bash', str(NATIVE)], cwd=CORE.parent, env=env,
                                    text=True, capture_output=True)
            self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
            self.assertIn('FAIL: native compile/evaluation at syntax', result.stderr)

# Independent finite-model check of de Bruijn map composition and lifting.
# This is deliberately *not* claimed to execute the Monad functions.
def idx(sub: tuple[int, ...], i: int) -> int:
    return sub[i]

def map_compose(a: tuple[int, ...], b: tuple[int, ...]) -> tuple[int, ...]:
    return tuple(b[x] for x in a)

def map_lift(a: tuple[int, ...]) -> tuple[int, ...]:
    return (0,) + tuple(x + 1 for x in a)

class IndependentFiniteSubstitutionModel(unittest.TestCase):
    def test_random_10000_binder_composition_squares(self):
        rng = random.Random(102102)
        for _ in range(10000):
            n = rng.randrange(1, 7)
            m = rng.randrange(1, 7)
            k = rng.randrange(1, 7)
            a = tuple(rng.randrange(m) for _ in range(n))
            b = tuple(rng.randrange(k) for _ in range(m))
            self.assertEqual(map_compose(map_lift(a), map_lift(b)),
                             map_lift(map_compose(a, b)))
            self.assertEqual(map_compose(map_lift(map_lift(a)), map_lift(map_lift(b))),
                             map_lift(map_lift(map_compose(a, b))))

    def test_bad_substitution_image_is_not_equal(self):
        a = (0, 1, 2)
        b = (0, 1, 0)
        self.assertNotEqual(a, b)
        self.assertEqual(next(i for i, (x, y) in enumerate(zip(a, b)) if x != y), 2)

if __name__ == '__main__':
    unittest.main()
