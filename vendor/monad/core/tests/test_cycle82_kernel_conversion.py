"""Cycle 82: source contracts and independent finite-model challenges.

These tests DO NOT execute or typecheck Monad .mon modules. A finite toy
interpreter challenges the mathematical requirements independently; source
contracts catch accidental deletion of the actual Monad algorithms.
"""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import random
import unittest

CORE = Path(__file__).resolve().parents[1]
BASE = CORE / 'Syntax/Agda/Core'
MONAD = {
    'typing': 'Rules/KernelCaseTyping.mon',
    'conversion': 'Rules/KernelConversion.mon',
    'formation': 'Checkers/KernelTypeFormation.mon',
    'replay': 'Checkers/KernelConversionReplay.mon',
    'trace': 'Checkers/KernelConversionTrace.mon',
    'entry': 'Checkers/KernelBootstrap.mon',
}


def content(name):
    return (BASE / MONAD[name]).read_text(encoding='utf8')


class KernelSourceContracts(unittest.TestCase):
    def test_all_new_modules_are_substantial(self):
        for name in ('conversion', 'formation', 'replay', 'trace', 'entry'):
            source = content(name)
            self.assertGreaterEqual(len(source.splitlines()), 120, name)
            self.assertIn('module Syntax.Agda.Core.', source)

    def test_closed_iota_is_not_an_untyped_conversion_rule(self):
        source = content('typing')
        self.assertIn('data KernelConverts', source)
        self.assertIn('KCIota', source)
        self.assertIn('ClosedEliminator kernel Γ', source)
        self.assertIn('HasType Σ Γ (kernel-iota-target step) (closed-case-type case)', source)
        self.assertIn('closed-case-term case ≡ kernel-iota-source step', source)
        self.assertIn('KKernelConversion', source)
        self.assertIn('KApplication', source)
        self.assertIn('KPiFormation', source)
        self.assertNotIn('unsafeCoerce', source)

    def test_admitted_family_formation_is_signature_owned(self):
        source = content('formation')
        for token in ('lookup-kernel-data', 'FoundData (DataBody',
                      'KClosedFamily member certified', 'sort-proof',
                      'KPiFormation domain codomain', '(Extend Γ A)',
                      'KernelContextExtend valid typing'):
            self.assertIn(token, source)
        self.assertNotIn('postulate', source)

    def test_iota_conversion_reuses_cycle81_preservation(self):
        source = content('conversion')
        for token in ('TypedKernelReduction', 'IotaPreserved', 'KCIota',
                      'check-typed-kernel-iota', 'typed-target-proof',
                      'typed-source-proof', 'SameTypedTerm', 'same-scoped'):
            self.assertIn(token, source)
        self.assertNotIn('fromBool', source)

    def test_independent_raw_replay_reconstructs_all_case_premises(self):
        source = content('replay')
        for token in ('check-closed-eliminator', 'check-typed-iota-conversion',
                      'SameTypedTerm', 'same-scoped source found-source',
                      'same-scoped target found-target',
                      'same-scoped A found-type', 'ReplayedIota'):
            self.assertIn(token, source)

    def test_proof_replay_trace_checks_each_intermediate_expression(self):
        source = content('trace')
        for token in ('replay-inferred-iota', 'check-old-kernel-conversion',
                      'recheck-trace-step', 'replay-kernel-trace',
                      'KCTransitive first rest', 'TraceTargetChanged',
                      'TraceFuelExhausted', 'same-scoped final wanted'):
            self.assertIn(token, source)

    def test_native_dispatcher_contains_all_six_paths(self):
        source = content('entry')
        for token in ('verify-kernel-request', 'CheckSort', 'CheckConstructor',
                      'CheckCase', 'CheckIota', 'CheckConversion', 'CheckTrace',
                      'replay-inferred-iota', 'KernelCheckResult', 'check-outcome'):
            self.assertIn(token, source)
        self.assertNotIn('Bool → KernelCheckResult', source)

    def test_every_new_local_import_resolves(self):
        for name in ('conversion', 'formation', 'replay', 'trace', 'entry'):
            for line in content(name).splitlines():
                if line.startswith('import '):
                    target = Path(*line.split()[1].split('.')).with_suffix('.mon')
                    self.assertTrue((CORE / target).exists() or
                                    (CORE / 'prelude' / target).exists(),
                                    (name, target))

    def test_agda_proof_candidate_without_k_and_without_holes(self):
        proof = (CORE / 'proofs/Cycle82/ClosedIota.agda').read_text()
        for token in ('--safe --without-K', 'dependent-preservation',
                      'ι-yes', 'ι-no', 'refl'):
            self.assertIn(token, proof)
        self.assertNotIn('postulate', proof)
        self.assertNotIn('{!!}', proof)

    def test_import_audit_stays_closed(self):
        import sys
        sys.path.insert(0, str(CORE / 'tools'))
        from cycle81_core_audit import inspect
        report = inspect(CORE)
        self.assertEqual(report['missing_edge_count'], 0)
        self.assertGreaterEqual(report['modules'], 294)


class Rejected(ValueError):
    pass


@dataclass(frozen=True)
class Family:
    owner: int
    constructor: int
    fields: int


def original_telescope(family, args):
    if len(args) != family.fields:
        raise Rejected('unsaturated')
    if args[0] not in range(7):
        raise Rejected('bad domain')
    if args[1] not in {args[0], args[0] + 1}:
        raise Rejected('bad dependent field')
    if args[2] != args[0] + args[1]:
        raise Rejected('bad last dependent field')
    return ('Motive', family.owner, family.constructor, args)


def raw_case(family, head, args, branches, claimed_target=None, claimed_type=None):
    if head != family.constructor:
        raise Rejected('foreign constructor')
    if set(branches) != {family.constructor}:
        raise Rejected('inventory mismatch')
    typ = original_telescope(family, args)
    source = ('Case', family.owner, head, args)
    target = ('Application', head, args)
    if claimed_target is not None and claimed_target != target:
        raise Rejected('target mismatch')
    if claimed_type is not None and claimed_type != typ:
        raise Rejected('type mismatch')
    return source, target, typ


def old_conversion(a, b):
    if a == b:
        return (a, b)
    if isinstance(a, tuple) and len(a) == 3 and a[0] == 'Beta':
        if ('Result', a[1], a[2]) == b:
            return (a, b)
    raise Rejected('ordinary conversion failed')


def replay(family, start, steps, fuel):
    current = start
    proof = []
    for kind, payload in steps:
        if fuel <= 0:
            raise Rejected('fuel exhausted')
        fuel -= 1
        if kind == 'ordinary':
            old_conversion(current, payload)
            proof.append(('Ordinary', current, payload))
        elif kind == 'iota':
            if not (isinstance(current, tuple) and len(current) == 4 and current[0] == 'Case'):
                raise Rejected('noncase iota')
            _, owner, head, args = current
            if owner != family.owner:
                raise Rejected('wrong owner')
            src, target, typ = raw_case(family, head, args,
                                        {head: lambda *a: a}, payload)
            if src != current:
                raise Rejected('changed source')
            proof.append(('Iota', src, target, typ))
        else:
            raise Rejected('unknown instruction')
        current = payload
    return current, tuple(proof)


class IndependentFiniteModel(unittest.TestCase):
    def setUp(self):
        self.family = Family(81, 82, 3)
        self.good = (3, 4, 7)
        self.start = ('Case', 81, 82, self.good)
        self.target = ('Application', 82, self.good)

    def test_valid_dependent_iota_has_preserved_type(self):
        source, target, typ = raw_case(self.family, 82, self.good,
                                        {82: lambda *args: args})
        self.assertEqual(source, self.start)
        self.assertEqual(target, self.target)
        self.assertEqual(typ, ('Motive', 81, 82, self.good))

    def test_wrong_type_and_target_both_rejected(self):
        with self.assertRaises(Rejected):
            raw_case(self.family, 82, self.good, {82: 1},
                     claimed_type=('Motive', 12, 82, self.good))
        with self.assertRaises(Rejected):
            raw_case(self.family, 82, self.good, {82: 1},
                     claimed_target=('Application', 82, (3, 3, 6)))

    def test_missing_extra_or_wrong_constructor_rejected(self):
        for inv in ({}, {82: 1, 83: 2}, {83: 1}):
            with self.subTest(inv=inv), self.assertRaises(Rejected):
                raw_case(self.family, 82, self.good, inv)
        with self.assertRaises(Rejected):
            raw_case(self.family, 83, self.good, {82: 1})

    def test_dependent_field_errors_and_saturation(self):
        for args in ((), (3,), (3, 4), (3, 4, 7, 1),
                     (3, 5, 8), (3, 4, 6), (9, 10, 19)):
            with self.subTest(args=args), self.assertRaises(Rejected):
                raw_case(self.family, 82, args, {82: 1})

    def test_iota_trace_replays_to_exact_goal(self):
        end, trace = replay(self.family, self.start,
                            [('iota', self.target)], fuel=3)
        self.assertEqual(end, self.target)
        self.assertEqual(len(trace), 1)
        self.assertEqual(trace[0][0], 'Iota')

    def test_following_beta_requires_an_independent_step(self):
        first = self.target
        beta = ('Beta', 4, 7)
        result = ('Result', 4, 7)
        with self.assertRaises(Rejected):
            replay(self.family, self.start,
                   [('iota', first), ('ordinary', result)], fuel=2)
        self.assertEqual(replay(self.family, beta, [('ordinary', result)], 3)[0], result)

    def test_forged_endpoint_cannot_replace_a_valid_prefix(self):
        with self.assertRaises(Rejected):
            replay(self.family, self.start,
                   [('iota', ('Application', 82, (3, 3, 6)))], 2)

    def test_trace_rejects_wrong_family_and_noncase(self):
        with self.assertRaises(Rejected):
            replay(Family(999, 82, 3), self.start, [('iota', self.target)], 2)
        with self.assertRaises(Rejected):
            replay(self.family, self.target, [('iota', self.target)], 2)

    def test_trace_consumes_fuel_and_never_guesses_conversion(self):
        for fuel in (0, -1):
            with self.assertRaises(Rejected):
                replay(self.family, self.start, [('iota', self.target)], fuel)
        with self.assertRaises(Rejected):
            replay(self.family, self.target, [('ordinary', ('Other',))], 2)

    def test_randomized_counterexamples_are_deterministic(self):
        rng = random.Random(82082)
        valid = rejected = 0
        for _ in range(4000):
            x, y, z = (rng.randrange(0, 10) for _ in range(3))
            args = (x, y, z)
            try:
                _, target, typ = raw_case(self.family, 82, args, {82: 1})
                self.assertEqual(typ, ('Motive', 81, 82, args))
                valid += 1
            except Rejected:
                rejected += 1
        self.assertEqual(valid + rejected, 4000)
        self.assertGreater(valid, 10)
        self.assertGreater(rejected, 3800)


if __name__ == '__main__':
    unittest.main()
