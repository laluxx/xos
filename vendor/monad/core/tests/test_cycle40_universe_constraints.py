"""Cycle 40: executable algebra and adversarial universe-conversion checks."""
import itertools
import random
import unittest

from universe_levels_reference import Zero, Parameter, Successor, Maximum, normal, evaluate
from universe_constraints_reference import (
    Meta, Constraint, Status, Fuel, Invalid, close, judge, judge_all,
    rigid_leq, rigid_equal,
)

Z = Zero()
u, v, w = Parameter('ℓ'), Parameter('κ'), Parameter('ν')
S = Successor
M = Maximum


def holds(a, b, op):
    return judge(Constraint(op, a, b)).status


class UniverseConstraintsTests(unittest.TestCase):
    def test_constructor_universe(self):
        self.assertIs(holds(Z, S(Z), '<='), Status.SOLVED)
        self.assertIs(holds(S(Z), Z, '<='), Status.REJECTED)
        self.assertIs(holds(Z, Z, '=='), Status.SOLVED)

    def test_agda_max_laws(self):
        for a, b, c in [(u, v, Z), (S(u), S(v), S(Z)), (M(u, v), w, Z)]:
            for left, right in [
                (M(a, Z), a), (M(a, a), a), (M(a, b), M(b, a)),
                (M(M(a, b), c), M(a, M(b, c))),
                (S(M(a, b)), M(S(a), S(b))),
                (M(a, S(a)), S(a)),
            ]:
                with self.subTest(left=left, right=right):
                    self.assertIs(holds(left, right, '=='), Status.SOLVED)

    def test_unbounded_parameters_are_not_constants(self):
        self.assertIs(holds(S(u), M(u, S(S(S(Z)))), '<='), Status.REJECTED)
        self.assertIs(holds(u, M(u, S(S(S(Z)))), '<='), Status.SOLVED)
        self.assertIs(holds(u, v, '<='), Status.REJECTED)
        self.assertIs(holds(u, v, '=='), Status.REJECTED)
        self.assertIs(holds(M(u, v), u, '<='), Status.REJECTED)

    def test_rigid_levels_do_not_require_specific_valuation(self):
        a = M(S(u), S(S(v)))
        b = S(M(u, S(v)))
        self.assertIs(holds(a, b, '=='), Status.SOLVED)

    def test_meta_never_defaults_to_zero_or_rigid(self):
        self.assertIs(holds(Meta(0), Z, '=='), Status.UNKNOWN)
        self.assertIs(holds(Meta(0), Meta(0), '=='), Status.UNKNOWN)
        self.assertIs(holds(Meta(1), u, '<='), Status.UNKNOWN)

    def test_explicit_meta_substitution(self):
        self.assertIs(judge(Constraint('==', Meta(0), S(u)), {0: S(Meta(1)), 1: u}).status,
                      Status.SOLVED)
        self.assertIs(judge(Constraint('==', Meta(0), u), {0: S(u)}).status,
                      Status.REJECTED)
        self.assertIs(judge(Constraint('<=', Meta(2), S(u)), {2: u}).status,
                      Status.SOLVED)

    def test_cyclic_metas_fail_closed(self):
        self.assertIs(judge(Constraint('==', Meta(0), Z), {0: Meta(0)}).status,
                      Status.UNKNOWN)
        self.assertIs(judge(Constraint('==', Meta(0), Z), {0: S(Meta(1)), 1: Meta(0)}).status,
                      Status.UNKNOWN)

    def test_malformed_inputs(self):
        malformed = [Parameter(''), Parameter('e\u0301'), Meta(-1), Meta(True)]
        for level in malformed:
            with self.subTest(level=level):
                self.assertIs(holds(level, Z, '=='), Status.REJECTED)
        self.assertIs(judge(Constraint('max', u, v)).status, Status.REJECTED)
        self.assertIs(judge(Constraint('==', u, v), {True: Z}).status, Status.REJECTED)
        self.assertIs(judge(Constraint('==', u, v), assignments='bad').status, Status.REJECTED)

    def test_budget_does_not_accept(self):
        expr = S(S(S(S(u))))
        self.assertIs(judge(Constraint('==', expr, expr), fuel=1).status, Status.UNKNOWN)
        self.assertIs(judge(Constraint('==', expr, expr), fuel=0).status, Status.UNKNOWN)
        self.assertIs(judge(Constraint('==', expr, expr), fuel=-1).status, Status.REJECTED)

    def test_conjunction_uses_three_values(self):
        self.assertIs(judge_all([Constraint('==', u, u), Constraint('<=', v, S(v))]).status,
                      Status.SOLVED)
        self.assertIs(judge_all([Constraint('==', u, u), Constraint('==', Meta(0), Z)]).status,
                      Status.UNKNOWN)
        self.assertIs(judge_all([Constraint('==', Meta(0), Z), Constraint('<=', S(u), u)]).status,
                      Status.REJECTED)
        self.assertIs(judge_all([]).status, Status.SOLVED)
        self.assertIs(judge_all('bad').status, Status.REJECTED)

    def test_full_small_expression_oracle(self):
        # Enumerated oracle is independent from the symbolic inequality algorithm.
        terms = [Z, u, v, S(Z), S(u), S(v)]
        terms += [M(a, b) for a in [Z, u, S(u)] for b in [Z, v, S(v)]]
        terms += [S(M(u, v)), M(S(u), S(v)), M(S(S(u)), v)]
        for a, b in itertools.product(terms, repeat=2):
            got = rigid_leq(normal(a), normal(b))
            expect = all(evaluate(a, {'ℓ': i, 'κ': j}) <=
                         evaluate(b, {'ℓ': i, 'κ': j})
                         for i in range(8) for j in range(8))
            self.assertEqual(got, expect, (a, b))

    def test_randomized_semantic_soundness(self):
        rng = random.Random(0xC040)
        def generate(depth):
            if depth == 0:
                return rng.choice([Z, u, v, w])
            return rng.choice([lambda: S(generate(depth - 1)),
                               lambda: M(generate(depth - 1), generate(depth - 1)),
                               lambda: rng.choice([Z, u, v, w])])()
        for _ in range(120):
            a, b = generate(3), generate(3)
            le, eq = rigid_leq(normal(a), normal(b)), rigid_equal(normal(a), normal(b))
            for _ in range(12):
                env = {x: rng.randint(0, 100_000) for x in ['ℓ', 'κ', 'ν']}
                if le:self.assertLessEqual(evaluate(a, env), evaluate(b, env))
                if eq:self.assertEqual(evaluate(a, env), evaluate(b, env))

    def test_all_previous_levels_still_normalize(self):
        self.assertEqual(normal(M(u, S(u))), normal(S(u)))
        self.assertEqual(normal(S(M(u,v))), normal(M(S(u),S(v))))


if __name__ == '__main__':
    unittest.main()
