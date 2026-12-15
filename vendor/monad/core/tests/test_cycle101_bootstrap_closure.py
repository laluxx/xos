"""Cycle 101: real source-import closure and native acceptance contract.

This test file never claims to compile Monad or validate a typing theorem.
It tests the deterministic source/import graph, certificate-owning boundary,
canary source contracts, strict manifest reproducibility, and native fail-closed
protocol. A passing Python suite is not a passing native bootstrap suite.
"""
from __future__ import annotations
import importlib.util
import json
import os
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

CORE = Path(__file__).resolve().parents[1]
SRC = CORE / 'Syntax/Agda/Core'
TOOL = CORE / 'tools/cycle101_bootstrap_closure.py'
MANIFEST = CORE / 'bootstrap/cycle101-closure.json'
GATE = CORE / 'tests/run_cycle101_monadc.sh'

spec = importlib.util.spec_from_file_location('c101_closure', TOOL)
assert spec and spec.loader
closure_tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(closure_tool)

class MonadBootstrapSource(unittest.TestCase):
    def text(self, name):
        return (SRC / name).read_text(encoding='utf-8')

    def test_no_second_grammar_or_unchecked_kernel_trust(self):
        for name in ('Checkers/KernelBootstrapConformance.mon',
                     'Checkers/KernelBootstrapCanaries.mon'):
            source = self.text(name)
            for mark in (';;; Commentary:', ';;; I.', ';;; II.', ';;; Code:'):
                self.assertIn(mark, source)
            for forbidden in ('postulate ', 'unsafeCoerce', 'data SCExpr ::',
                              'data KernelSignature ::', 'data KernelHasType ::'):
                self.assertNotIn(forbidden, source)

    def test_actual_kernel_source_replay_is_first_trust_boundary(self):
        source = self.text('Checkers/KernelBootstrapConformance.mon')
        self.assertIn('replay-raw-kernel-program fuel SigNil Empty program', source)
        self.assertIn('replay-to-kernel-work fuel SigNil Empty program', source)
        self.assertIn('VerifiedKernelProgram SigNil Empty', source)
        self.assertIn('committed-goal-count source-proof', source)
        self.assertIn('work-count work', source)
        self.assertIn('length (program-goals program)', source)
        self.assertLess(source.index('replay-raw-kernel-program fuel'),
                        source.index('replay-to-kernel-work fuel'))

    def test_negative_cases_require_correct_admission_phase(self):
        source = self.text('Checkers/KernelBootstrapConformance.mon')
        for token in ('GlobalSignatureRejected', 'DeclarationFailed',
                      'ContextFailed', 'GoalFailed', 'same-bootstrap-phase',
                      'IncorrectRejectionPhase', 'HandoffDisagreedOnFailure',
                      'HandoffAcceptedRejectedProgram', 'UnexpectedAcceptance'):
            self.assertIn(token, source)

    def test_positive_cases_require_consistent_typed_work_count(self):
        source = self.text('Checkers/KernelBootstrapConformance.mon')
        self.assertIn('WrongVerifiedGoalCount', source)
        self.assertIn('WrongHandoffGoalCount', source)
        self.assertIn('GoodCase number emitted', source)
        self.assertIn('BadCase number', source)

    def test_genuine_existing_fixtures_are_reused(self):
        source = self.text('Checkers/KernelBootstrapCanaries.mon')
        cases = re.findall(r'BootstrapCaseOf\s+(101\d{2})\s+', source)
        self.assertEqual(len(cases), 24)
        self.assertEqual(len(set(cases)), len(cases))
        self.assertEqual(len(re.findall(r'BootstrapCaseOf\s+101\d{2}\s+ExpectedGood', source)), 10)
        self.assertEqual(len(re.findall(r'BootstrapCaseOf\s+101\d{2}\s+\(ExpectedBad DeclarationPhase\)', source)), 4)
        self.assertEqual(len(re.findall(r'BootstrapCaseOf\s+101\d{2}\s+\(ExpectedBad GoalPhase\)', source)), 10)
        imported_sources = re.findall(r'^import Syntax\.Agda\.Core\.Checkers\.(\w+)', source, re.M)
        self.assertGreaterEqual(len(imported_sources), 8)
        for name in imported_sources:
            self.assertTrue((SRC / 'Checkers' / (name + '.mon')).is_file(), name)

    def test_operational_pure_reducer_cannot_depend_on_certifier(self):
        operational = self.text('Reduce/ConstructorCase.mon')
        certificate = self.text('Reduce/CertifiedIota.mon')
        self.assertNotIn('import Syntax.Agda.Core.Reduce.CertifiedIota', operational)
        for term in ('checked-iota-source', 'checked-iota-target',
                     'SomeIota Σ Γ cs P', 'source-of', 'target-of'):
            self.assertIn(term, certificate)

class BootstrapGraph(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.manifest = json.loads(MANIFEST.read_text('utf-8'))
        cls.actual = closure_tool.closure(CORE)

    def test_real_transitive_dependency_closure(self):
        self.assertEqual(self.actual['entry'],
                         'Syntax.Agda.Core.Checkers.KernelBootstrapCanaries')
        self.assertGreaterEqual(self.actual['count'], 125)
        self.assertEqual(self.actual['modules'], self.manifest['modules'])

    def test_order_is_topological_and_references_resolve(self):
        modules = self.actual['modules']
        positions = {m['module']: i for i, m in enumerate(modules)}
        self.assertEqual(len(modules), len(positions))
        for item in modules:
            for imported in item['imports']:
                self.assertLess(positions[imported], positions[item['module']])

    def test_hashes_pin_exact_source_bytes(self):
        for item in self.actual['modules']:
            path = CORE / item['path']
            self.assertEqual(closure_tool.digest(path.read_bytes()), item['sha256'])

    def test_deterministic_manifest_bytes(self):
        self.assertEqual(MANIFEST.read_bytes(), closure_tool.bytes_for(self.actual))

    def test_a_missing_import_fails(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)
            (p / 'A.mon').write_text('import B\nmodule A where\n')
            with self.assertRaisesRegex(ValueError, 'unresolved bootstrap imports'):
                closure_tool.closure(p, 'A')

    def test_an_import_cycle_fails(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)
            (p / 'A.mon').write_text('import B\nmodule A where\n')
            (p / 'B.mon').write_text('import A\nmodule B where\n')
            with self.assertRaisesRegex(ValueError, 'module import cycle'):
                closure_tool.closure(p, 'A')

    def test_a_duplicate_module_identity_fails(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)
            (p / 'A.mon').write_text('module A where\n')
            (p / 'other.mon').write_text('module A where\n')
            with self.assertRaisesRegex(ValueError, 'duplicate module'):
                closure_tool.closure(p, 'A')

    def test_dependency_order(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)
            (p / 'A.mon').write_text('import B\nimport C\nmodule A where\n')
            (p / 'B.mon').write_text('import C\nmodule B where\n')
            (p / 'C.mon').write_text('module C where\n')
            self.assertEqual([m['module'] for m in closure_tool.closure(p, 'A')['modules']],
                             ['C', 'B', 'A'])

    def test_stale_manifest_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            fake = Path(tmp) / 'bad.json'
            fake.write_text('{}\n')
            cmd = ['python3', '-B', str(TOOL), '--core', str(CORE),
                   '--manifest', str(fake), '--check']
            proc = subprocess.run(cmd, text=True, capture_output=True)
            self.assertEqual(proc.returncode, 1)
            self.assertIn('closure or source digests changed', proc.stderr)

    def test_cli_graph_verification(self):
        cmd = ['python3', '-B', str(TOOL), '--core', str(CORE),
               '--manifest', str(MANIFEST), '--check']
        proc = subprocess.run(cmd, text=True, capture_output=True)
        self.assertEqual(proc.returncode, 0, proc.stderr)
        self.assertIn('BOOTSTRAP CLOSURE:', proc.stdout)

class NativeGate(unittest.TestCase):
    def test_no_driver_is_a_blocker_not_a_pass(self):
        env = os.environ.copy()
        env.pop('MONAD_CYCLE101_NATIVE_DRIVER', None)
        proc = subprocess.run(['bash', str(GATE)], cwd=CORE.parent,
                              env=env, text=True, capture_output=True)
        self.assertEqual(proc.returncode, 2, proc.stdout + proc.stderr)
        self.assertIn('BLOCKED: no native driver', proc.stderr)

    def test_nonexistent_driver_is_a_blocker(self):
        env = os.environ.copy()
        env['MONAD_CYCLE101_NATIVE_DRIVER'] = '/unavailable/not-a-native-compiler'
        proc = subprocess.run(['bash', str(GATE)], cwd=CORE.parent,
                              env=env, text=True, capture_output=True)
        self.assertEqual(proc.returncode, 2)
        self.assertIn('not executable', proc.stderr)

    def test_native_gate_requires_real_compiled_results(self):
        src = GATE.read_text()
        self.assertIn('MONAD_C101_NATIVE_PASS 24', src)
        self.assertIn('bootstrap-result', src)
        self.assertIn('cycle101_bootstrap_closure.py --check', src)
        self.assertIn('exit 2', src)

if __name__ == '__main__':
    unittest.main()
