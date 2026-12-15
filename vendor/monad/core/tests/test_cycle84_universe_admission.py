"""Cycle 84 vertical slice: Monad source contracts and finite semantic challenge.

This is NOT execution of monadc and NOT Agda proof checking. The independent
Python oracle challenges the source algorithm and its fail-closed behavior.
"""
from __future__ import annotations

import itertools
from pathlib import Path
import unittest

CORE = Path(__file__).resolve().parents[1]
SOURCE = CORE / 'Syntax/Agda/Core/Checkers/UniverseConstraintAdmission.mon'
BOOTSTRAP = CORE / 'Syntax/Agda/Core/Checkers/KernelBootstrap.mon'
AGDA = CORE / 'proofs/Cycle84/UniverseAdmission.agda'

from universe_levels_reference import Zero, Parameter, Successor, Maximum
from universe_constraints_reference import Meta, Constraint, Status, judge

Z = Zero()
S = Successor
M = Maximum
u = Parameter('ℓ')
v = Parameter('κ')


class BatchFailure(Exception):
    def __init__(self, kind, position=None):
        super().__init__(kind, position)
        self.kind = kind
        self.position = position


def independent_batch(assignments, obligations, fuel=100):
    """Independently enforce whole-environment and ordered-goal acceptance."""
    seen = set()
    for key, _ in assignments:
        if key in seen:
            raise BatchFailure('duplicate', key)
        seen.add(key)
    env = dict(assignments)
    # ALL assignment definitions are validated even when never used.
    for key, rhs in assignments:
        verdict = judge(Constraint('==', Meta(key), rhs), env, fuel=fuel)
        if verdict.status != Status.SOLVED:
            raise BatchFailure('invalid assignment', key)
    readbacks = []
    for i, (kind, lhs, rhs) in enumerate(obligations):
        verdict = judge(Constraint(kind, lhs, rhs), env, fuel=fuel)
        if verdict.status != Status.SOLVED:
            raise BatchFailure(verdict.status.name, i)
        readbacks.append((kind, lhs, rhs))
    return tuple(readbacks)


class MonadSourceContracts(unittest.TestCase):
    def test_real_monad_algorithms_not_only_contracts(self):
        text = SOURCE.read_text()
        for token in (
            'unique-universe-keys seen (AssignLevel id rhs ∷ rest)',
            'contains? id seen',
            'expand-level fuel [] env (DCMeta id)',
            'normalize-rigid? rigid',
            'check-universe-assignments fuel env rest',
            'check-universe-equality lhs rhs',
            'rigid-level≡? (rigid-of left) (rigid-of right)',
            'rigid-level≤? (rigid-of left) (rigid-of right)',
            'check-universe-conjunction fuel (S position) env rest',
            'check-one-universe-obligation fuel env head',
            'Right (UniverseBatchStep checked tail)',
            'InvalidUniverseEnvironment',
            'FailedUniverseObligation position err',
        ):
            with self.subTest(token=token):
                self.assertIn(token, text)
        for forbidden in ('postulate ', 'unsafeCoerce', 'admitAnything', 'axiom '):
            self.assertNotIn(forbidden, text)
        self.assertGreaterEqual(len(text.splitlines()), 250)

    def test_reuse_existing_algebra_no_new_level_term_ast(self):
        text = SOURCE.read_text()
        self.assertIn('import Logic.Derivation.LevelConstraints', text)
        self.assertIn('import Logic.Derivation.DependentCore', text)
        self.assertNotIn('data DCLevel', text)
        self.assertNotIn('data SCExpr', text)

    def test_dispatcher_replays_full_proposal(self):
        text = BOOTSTRAP.read_text()
        for token in ('CheckUniverseConstraints', 'replay-universe-request fuel env requests',
                      'UniverseConstraintsVerified requests checked',
                      'CheckUniverseFailed', 'UniverseConstraintsAccepted'):
            self.assertIn(token, text)
        self.assertNotIn('KernelHasType kernel Γ (DCMeta', text)

    def test_new_import_paths_close_in_uploaded_core(self):
        for line in SOURCE.read_text().splitlines() + BOOTSTRAP.read_text().splitlines():
            if line.startswith('import '):
                relative = Path(*line.split()[1].split('.')).with_suffix('.mon')
                self.assertTrue((CORE / relative).is_file() or
                                (CORE / 'prelude' / relative).is_file(), relative)

    def test_agda_proof_is_kept_without_unsafe_axioms(self):
        source = AGDA.read_text()
        for token in ('--safe --without-K', 'Interpret', 'All', 'append-valid',
                      'first-valid', 'successor-preserves-below', 'example-batch'):
            self.assertIn(token, source)
        for token in ('{!!}', 'primTrustMe', 'TERMINATING'):
            self.assertNotIn(token, source)
        self.assertNotIn('\npostulate ', source)


class AdversarialUniverseSemantics(unittest.TestCase):
    def test_open_metas_must_fail(self):
        with self.assertRaises(BatchFailure):
            independent_batch([], [('==', Meta(0), Z)])
        with self.assertRaises(BatchFailure):
            independent_batch([], [('<=', Z, Meta(2))])

    def test_duplicate_even_when_identical(self):
        for definitions in ([(0, Z), (0, Z)], [(0, Z), (0, S(Z))]):
            with self.subTest(definitions=definitions), self.assertRaises(BatchFailure) as ctx:
                independent_batch(definitions, [])
            self.assertEqual(ctx.exception.kind, 'duplicate')

    def test_unused_cyclic_and_unassigned_definitions_fail(self):
        for definitions in ([(0, Meta(0))], [(1, Meta(2))],
                            [(0, Meta(1)), (1, Meta(0))]):
            with self.subTest(definitions=definitions), self.assertRaises(BatchFailure):
                independent_batch(definitions, [('==', Z, Z)])

    def test_forward_metavariable_dependencies(self):
        assignments = [(0, S(Meta(1))), (1, M(u, v))]
        goals = [('==', Meta(0), S(M(u, v))),
                 ('<=', Meta(1), Meta(0)),
                 ('==', M(Meta(1), Z), M(u, v))]
        self.assertEqual(len(independent_batch(assignments, goals)), 3)

    def test_rejected_goal_does_not_commit_partial_batch(self):
        assignments = [(0, u)]
        obligations = [('==', Meta(0), u), ('<=', S(u), u), ('==', Z, Z)]
        with self.assertRaises(BatchFailure) as err:
            independent_batch(assignments, obligations)
        self.assertEqual(err.exception.position, 1)

    def test_noncanonical_max_expressions_are_equal(self):
        a = M(S(M(u, v)), Z)
        b = M(S(v), S(u))
        goals = [('==', a, b), ('<=', u, b), ('==', M(a, a), a)]
        self.assertEqual(len(independent_batch([], goals)), 3)

    def test_constraints_are_not_satisfied_by_high_constant(self):
        for i in range(1, 8):
            const = Z
            for _ in range(i):
                const = S(const)
            with self.assertRaises(BatchFailure):
                independent_batch([], [('<=', S(u), M(u, const))])

    def test_bounded_fuel_never_accepts_exhaustion(self):
        with self.assertRaises(BatchFailure):
            independent_batch([(0, S(S(u)))], [('==', Meta(0), S(S(u)))], fuel=0)

    def test_exhaustive_finite_challenge_against_independent_judge(self):
        terms = [Z, u, v, S(Z), S(u), M(u, v), M(S(u), v), S(M(u, v))]
        for a, b in itertools.product(terms, repeat=2):
            expected = judge(Constraint('<=', a, b)).status == Status.SOLVED
            if expected:
                self.assertEqual(len(independent_batch([], [('<=', a, b)])), 1)
            else:
                with self.assertRaises(BatchFailure):
                    independent_batch([], [('<=', a, b)])


if __name__ == '__main__':
    unittest.main()
