"""Cycle 14 implementation-readiness gates; *not* native proof acceptance.

This tests integrity of the source-to-compiler contract and verifies that
missing native prerequisites cannot be misreported as a successful release.
"""
from __future__ import annotations
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

CORE = Path(__file__).resolve().parents[1]
DERIVATION = CORE / 'Logic/Derivation'
DOC = (CORE / 'docs/Derivation-Implementation-Readiness.org').read_text()
ACCEPTANCE = CORE / 'tests/derivation_cycle14_acceptance.mon'
POSITIVE = CORE / 'tests/derivation_cycle14_unicode_schema.mon'
NEGATIVE = CORE / 'tests/derivation_cycle14_reject_axiom.mon'
NATIVE = CORE / 'tests/run_derivation_cycle14_native.sh'


class DerivationImplementationReadiness(unittest.TestCase):
    def test_modules_are_present(self):
        needed = ('Indexed', 'Judgment', 'Schema', 'Admissibility', 'Notation',
                  'SymbolicSearch', 'ConcreteSearch', 'Refinement', 'Navigation',
                  'Session', 'Unification', 'Elaboration', 'Substitution')
        for name in needed:
            with self.subTest(name=name):
                self.assertTrue((DERIVATION / f'{name}.mon').is_file())
        self.assertTrue((CORE / 'Logic/Derivation.mon').is_file())

    def test_notation_is_only_source_until_reader_exists(self):
        source = (DERIVATION / 'Notation.mon').read_text()
        self.assertIn('data RuleDiagram', source)
        self.assertIn('SourceSpan', source)
        self.assertIn('reader-block schema_', DOC)
        self.assertIn('not a claim that it already compiles', DOC)

    def test_native_gate_fails_closed_without_compiler(self):
        with tempfile.TemporaryDirectory() as td:
            e = os.environ.copy()
            e['MONAD_BIN'] = td + '/missing_monad'
            e['CORE_MAKE'] = td + '/missing_make'
            result = subprocess.run(['bash', str(NATIVE)], cwd=CORE,
                                    env=e, text=True, capture_output=True,
                                    timeout=10)
        self.assertEqual(result.returncode, 2, result.stdout + result.stderr)
        self.assertIn('BLOCKED', result.stderr)
        self.assertNotIn('PASS:', result.stdout)

    def test_gate_orders_actual_native_dependency_checks(self):
        native = NATIVE.read_text()
        self.assertIn('set -euo pipefail', native)
        self.assertIn('"$MONAD_BIN" check "$source"', native)
        self.assertIn('"$MONAD_BIN" test "$source"', native)
        self.assertIn('"$CORE_MAKE" test-core', native)
        for file in (ACCEPTANCE.name, POSITIVE.name, NEGATIVE.name):
            self.assertIn(file, native)
        self.assertLess(native.index('derivation_cycle14_unicode_schema.mon'),
                        native.index('derivation_cycle14_reject_axiom.mon'))
        self.assertLess(native.index('derivation_cycle14_acceptance.mon'),
                        native.index('derivation_cycle14_unicode_schema.mon'))

    def test_reject_fixture_demands_admissibility_failure(self):
        self.assertIn('schema counterfeit where', NEGATIVE.read_text())
        native = NATIVE.read_text()
        self.assertRegex(native, r'UnadmittedRule\|inadmissib\|unadmitted.rule')
        self.assertIn('if "$MONAD_BIN" check core/tests/derivation_cycle14_reject_axiom.mon', native)
        self.assertIn('grep -Eiq', native)

    def test_graphical_rule_is_unicode_and_well_placed(self):
        source = POSITIVE.read_text()
        self.assertIn('schema plus where', source)
        self.assertIn('Γ ⊢ e₁ : Int', source)
        self.assertIn('Γ ⊢ e₂ : Int', source)
        self.assertIn('Γ ⊢ e₁ + e₂ : Int', source)
        bars = [line for line in source.splitlines() if '───────' in line]
        self.assertEqual(len(bars), 1)
        self.assertTrue(all(c == '─' for c in bars[0].strip().split('  Plus')[0].strip()))
        self.assertFalse(any(line.strip().startswith('---') for line in source.splitlines()))

    def test_acceptance_crosses_the_checked_derivation_boundary(self):
        source = ACCEPTANCE.read_text()
        for fragment in ('example-derivation', 'render-checked-tree',
                         'closed-addition-evidence', 'quotation-valid?',
                         'solve-schema example-schema-request'):
            self.assertIn(fragment, source)
        self.assertNotIn('unsafe-cast', source)
        self.assertNotIn('assume-axiom', source)

    def test_no_untrusted_proof_creation_in_new_fixtures(self):
        for p in (ACCEPTANCE, POSITIVE, NEGATIVE):
            with self.subTest(p=p.name):
                code = '\n'.join(line for line in p.read_text().splitlines()
                                 if not line.lstrip().startswith((';', '|')))
                self.assertNotRegex(code, r'\b(axiom|admit|trust-me|unsafe-cast)\b')
                self.assertNotRegex(code, r'\bcase\s+.*\s+of\b')

    def test_docs_have_precise_trust_contract(self):
        for fragment in ('Derives Γ e A', 'Proof', 'RulePlan',
                         'unverified', 'dependent', '0=', '1=', '2=',
                         'positivity', 'termination', 'source spans'):
            with self.subTest(fragment=fragment):
                self.assertIn(fragment, DOC)

    def test_source_stays_paper_style(self):
        for path in (CORE / 'Logic').rglob('*.mon'):
            if not path.name == 'Derivation.mon' and DERIVATION not in path.parents:
                continue
            with self.subTest(path=path.name):
                source = path.read_text()
                self.assertNotIn('`', source)
                code = source.split(';;; Code:', 1)[-1]
                code = '\n'.join(line for line in code.splitlines()
                                 if not line.lstrip().startswith('|'))
                self.assertNotRegex(code, r'\bcase\s+[^\n]+\s+of\b')
                self.assertNotRegex(code, r'\blaw\s+[^\n]+\s*::\s*Bool\s*\n\s*->')

    def test_core_queue_explicitly_marks_native_work_blocked(self):
        queue = (CORE / 'TODO.org').read_text()
        self.assertIn('BLOCKED Derivation: production indexed elaborator', queue)
        self.assertIn('tests/run_derivation_cycle14_native.sh', queue)
        self.assertIn('native', queue)
        self.assertIn('source spans', DOC)


if __name__ == '__main__':
    unittest.main()
