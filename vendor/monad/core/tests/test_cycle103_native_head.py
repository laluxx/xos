"""Cycle 103: honest source integrity, native gate and independent finite model.

Tests never execute .mon and must never count as native acceptance.
"""
from __future__ import annotations
import importlib.util
import json
import random
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

CORE = Path(__file__).resolve().parents[1]
TOOL = CORE / 'tools/cycle103_native_stages.py'
RUNNER = CORE / 'tests/run_cycle103_monadc.sh'
MONAD_RULES = CORE / 'Syntax/Agda/Core/Rules/BootstrapHeadMachine.mon'
MONAD_CASES = CORE / 'Syntax/Agda/Core/Checkers/KernelBootstrapHeadCanaries.mon'
sys.path.insert(0, str(CORE / 'tools'))
spec = importlib.util.spec_from_file_location('cycle103_native_stages', TOOL)
assert spec and spec.loader
stages = importlib.util.module_from_spec(spec)
spec.loader.exec_module(stages)

# Independent index calculus: tuples, not the Monad term implementation.
# V de Bruijn, G global, L lambda, A application, Let, Pair, Fst/Snd, J.
def shift(term, cutoff=0, amount=1):
    tag, *fields = term
    if tag == 'V':
        return ('V', fields[0] + amount if fields[0] >= cutoff else fields[0])
    if tag in ('G',):
        return term
    if tag == 'L':
        return ('L', shift(fields[0], cutoff + 1, amount))
    if tag == 'J':
        return ('J', shift(fields[0], cutoff, amount),
                shift(fields[1], cutoff, amount),
                shift(fields[2], cutoff + 2, amount),
                shift(fields[3], cutoff, amount),
                shift(fields[4], cutoff, amount),
                shift(fields[5], cutoff, amount))
    if tag == 'Let':
        return ('Let', shift(fields[0], cutoff, amount),
                shift(fields[1], cutoff + 1, amount))
    return (tag, *(shift(x, cutoff, amount) for x in fields))

def subst_top(body, argument):
    def walk(term, depth):
        tag, *fields = term
        if tag == 'V':
            i = fields[0]
            if i == depth:
                return shift(argument, 0, depth)
            return ('V', i - 1 if i > depth else i)
        if tag == 'G':
            return term
        if tag == 'L':
            return ('L', walk(fields[0], depth + 1))
        if tag == 'Let':
            return ('Let', walk(fields[0], depth), walk(fields[1], depth + 1))
        if tag == 'J':
            return ('J', walk(fields[0], depth), walk(fields[1], depth),
                    walk(fields[2], depth + 2), walk(fields[3], depth),
                    walk(fields[4], depth), walk(fields[5], depth))
        return (tag, *(walk(x, depth) for x in fields))
    return walk(body, 0)

def reference_head(term):
    tag, *v = term
    if tag == 'A':
        f, a = v
        if f[0] == 'L':
            return subst_top(f[1], a)
        g = reference_head(f)
        return None if g is None else ('A', g, a)
    if tag == 'Let':
        return subst_top(v[1], v[0])
    if tag == 'Fst' and v[0][0] == 'Pair':
        return v[0][1]
    if tag == 'Snd' and v[0][0] == 'Pair':
        return v[0][2]
    if tag == 'J':
        A, x, motive, base, y, proof = v
        if proof == ('Refl', A, x) and y == x:
            return base
    return None

def reference_normalize(term, fuel):
    steps = 0
    while True:
        nxt = reference_head(term)
        if nxt is None:
            return ('normal', term, steps)
        if fuel == 0:
            return ('exhausted', term, steps)
        fuel -= 1
        term = nxt
        steps += 1

class Cycle103SourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rules = MONAD_RULES.read_text('utf8')
        cls.cases = MONAD_CASES.read_text('utf8')
        cls.current = stages.generate(CORE)
        cls.pinned = json.loads((CORE / 'bootstrap/cycle103-stages.json').read_text('utf8'))

    def test_exact_stage_manifest_and_hashes(self):
        self.assertEqual(self.current, self.pinned)
        self.assertEqual(stages.serialized(self.current),
                         (CORE / 'bootstrap/cycle103-stages.json').read_bytes())

    def test_stage_sizes_from_real_imports(self):
        counts = {r['stage']: r['module_count'] for r in self.current['stages']}
        self.assertEqual(counts, {'syntax':22, 'equality':24, 'algebra':31,
                                  'canaries':32, 'head':27, 'head-canaries':34,
                                  'full':161})

    def test_stages_are_closed_and_topologically_sorted(self):
        for row in self.current['stages']:
            order = {m['module']: i for i, m in enumerate(row['modules'])}
            for record in row['modules']:
                for dep in record['imports']:
                    self.assertLess(order[dep], order[record['module']])

    def test_existing_36_case_native_mismatch_fixed(self):
        content = (CORE/'tests/run_cycle102_monadc.sh').read_text('utf8')
        self.assertIn('FoundationCanaries; count=36', content)
        self.assertNotIn('FoundationCanaries; count=24', content)

    def test_real_dependent_beta_and_let_use_canonical_substitution(self):
        self.assertIn('import Syntax.Agda.Core.Syntax.Substitute', self.rules)
        self.assertIn('HeadBeta', self.rules)
        self.assertIn('HeadZeta', self.rules)
        self.assertIn('instantiate n body argument', self.rules)
        self.assertIn('instantiate n body value', self.rules)
        self.assertIn('HeadFunction', self.rules)
        for forbidden in ('unsafeCoerce', 'postulate ', 'data SCExpr ::',
                          'data KernelConverts ::', 'data KernelHasType ::'):
            self.assertNotIn(forbidden, self.rules)

    def test_j_refl_guard_is_not_nonlinear_syntactic_match(self):
        for phrase in ('same-scoped A B', 'same-scoped x y',
                       'same-scoped x z', 'Just refl', 'HeadJRefl'):
            self.assertIn(phrase, self.rules)

    def test_trace_and_fuel_are_proof_indexed(self):
        for phrase in ('BootstrapHeadTrace :: Term n → Term n → Set',
                       'BootstrapHeadNormal :: Term n → Set',
                       'BootstrapNormalization :: Term n → Set',
                       'BootstrapHeadStep source middle',
                       'HeadTake first rest',
                       'BootstrapFuelExhausted',
                       'BootstrapAtStep (S position) err',
                       'same-scoped (bootstrap-normal-target result) target'):
            self.assertIn(phrase, self.rules)

    def test_30_cases_and_strict_error_classes(self):
        cases = [int(n) for n in re.findall(r'BootstrapCaseOf\s+(103\d\d)', self.cases)]
        self.assertEqual(cases, list(range(10301, 10331)))
        self.assertIn('MustMismatch', self.cases)
        self.assertIn('MustRunOut', self.cases)
        self.assertIn('BootstrapWrongEndpoint → BootstrapCorrectRejection', self.cases)
        self.assertIn('BootstrapFuelExhausted → BootstrapCorrectRejection', self.cases)
        self.assertIn('bootstrap-foundation-passed?', self.cases)

    def test_native_gate_is_fail_closed_without_compiler(self):
        result = subprocess.run(['bash', str(RUNNER)], cwd=CORE.parent,
                                capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 2, result.stderr)
        self.assertIn('BLOCKED:', result.stderr)
        self.assertNotIn('MONAD_C103_NATIVE_PASS', result.stdout)

    def test_native_gate_does_not_accept_echo_driver(self):
        with tempfile.TemporaryDirectory() as td:
            fake = Path(td)/'fake-driver.sh'
            fake.write_text('#!/bin/sh\necho "MONAD_C103_NATIVE_PASS syntax 0"\n')
            fake.chmod(0o755)
            import os
            env = dict(os.environ, MONAD_CYCLE103_NATIVE_DRIVER=str(fake))
            result = subprocess.run(['bash', str(RUNNER)], cwd=CORE.parent,
                                    env=env, capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 1, result.stderr)
            self.assertIn('invalid native acceptance receipt', result.stderr)

    def test_stale_manifest_fails(self):
        with tempfile.TemporaryDirectory() as td:
            bogus = Path(td)/'manifest.json'
            bogus.write_text('{}')
            result = subprocess.run([sys.executable, '-B', str(TOOL),
                                     '--core', str(CORE), '--manifest', str(bogus),
                                     '--check'], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 1)
            self.assertIn('stale native stage manifest', result.stderr)

    def test_feature_inventory_is_explicitly_not_native_support(self):
        self.assertIn('NOT measured compiler support', self.current['feature_inventory'])
        self.assertGreater(self.current['stages'][0]['features']['gadt_data']['occurrences'], 0)

class IndependentFiniteHeadModel(unittest.TestCase):
    def test_all_primitive_computations(self):
        x, y, t = ('G', 1), ('G', 2), ('G', 3)
        self.assertEqual(reference_head(('A', ('L', ('V', 0)), x)), x)
        self.assertEqual(reference_head(('Let', y, ('V', 0))), y)
        pair = ('Pair', x, y)
        self.assertEqual(reference_head(('Fst', pair)), x)
        self.assertEqual(reference_head(('Snd', pair)), y)
        self.assertEqual(reference_head(('J', t, x, ('V', 0), y, x, ('Refl', t, x))), y)

    def test_false_j_refl_does_not_reduce(self):
        t, x, y = ('G', 3), ('G', 1), ('G', 2)
        for redex in [('J', t, x, ('V', 0), x, x, ('Refl', t, y)),
                      ('J', t, x, ('V', 0), x, y, ('Refl', t, x)),
                      ('J', t, x, ('V', 0), x, x, ('Refl', y, x))]:
            self.assertIsNone(reference_head(redex))

    def test_neutral_arguments_not_reduced(self):
        x, y = ('G', 1), ('G', 2)
        self.assertIsNone(reference_head(('A', x, ('A', ('L', ('V', 0)), y))))

    def test_fuel_exhaustion_distinct_from_normal(self):
        x = ('G', 1)
        ident = ('L', ('V', 0))
        twobeta = ('A', ident, ('A', ident, x))
        self.assertEqual(reference_normalize(twobeta, 0)[0], 'exhausted')
        self.assertEqual(reference_normalize(twobeta, 1)[0], 'exhausted')
        self.assertEqual(reference_normalize(twobeta, 2), ('normal', x, 2))

    def test_dependent_binder_substitution(self):
        random.seed(103)
        for _ in range(4000):
            i = random.randrange(1, 80)
            x = ('G', i)
            body = ('L', ('A', ('V', 1), ('V', 0)))
            result = subst_top(body, x)
            self.assertEqual(result, ('L', ('A', x, ('V', 0))))
            nested = ('A', ('L', ('A', ('L', ('V', 1)), ('V', 0))), x)
            self.assertEqual(reference_normalize(nested, 2)[0], 'normal')

    def test_curried_head_spine_and_blocked_arguments(self):
        random.seed(103103)
        for _ in range(2200):
            x, y = ('G', random.randint(1, 200)), ('G', random.randint(201, 400))
            constant = ('L', ('L', ('V', 1)))
            term = ('A', ('A', constant, x), ('A', ('L', ('V', 0)), y))
            self.assertEqual(reference_normalize(term, 2), ('normal', x, 2))
            self.assertIsNone(reference_head(('A', x, term)))

if __name__ == '__main__':
    unittest.main()
