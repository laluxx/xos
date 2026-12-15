"""Cycle 18 reference tests: proof constructors, cut, and Kripke semantics.

The tests execute in Python, not Monad. Source fingerprint and gate assertions
are covered separately by check_cycle18_foundations.py.
"""
from __future__ import annotations

from dataclasses import replace
import random
import unittest

from nd_reference import (
    BOT, TOP, Formula, Term, Kripke, ProofError, abort, atom, app, case,
    check, check_finite_soundness, conj, cut, disj, example_and_commutes,
    example_compose, example_identity, example_or_commutes,
    finite_chain_frames, fst, hyp, identity_env, imp, inl, inr, lam, pair,
    rename, snd, substitute, unit, weaken,
)

P, Q, R = atom('P'), atom('Q'), atom('R')
MODELS = finite_chain_frames(('P','Q','R'), 3)


class Cycle18NaturalDeductionTests(unittest.TestCase):
    def test_identity(self):
        t = example_identity(P)
        self.assertEqual(check((), t), imp(P, P))
        self.assertTrue(check_finite_soundness((), t, MODELS))

    def test_composition(self):
        t = example_compose(P, Q, R)
        self.assertEqual(check((), t), imp(imp(Q, R), imp(imp(P, Q), imp(P, R))))
        self.assertTrue(check_finite_soundness((), t, MODELS))

    def test_conjunction_commutes(self):
        t = example_and_commutes(P, Q)
        self.assertEqual(check((), t), imp(conj(P, Q), conj(Q, P)))
        self.assertTrue(check_finite_soundness((), t, MODELS))

    def test_disjunction_branches_have_distinct_hypotheses(self):
        t = example_or_commutes(P, Q)
        self.assertEqual(check((), t), imp(disj(P, Q), disj(Q, P)))
        self.assertTrue(check_finite_soundness((), t, MODELS))

    def test_no_classical_excluded_middle(self):
        # At w₀, P is unknown and ¬P is refuted by future w₁.
        f = Kripke((frozenset((0,1)), frozenset((1,))),
                   (frozenset(), frozenset(('P',))))
        em = disj(P, imp(P, BOT))
        self.assertFalse(f.forces(0, em))
        self.assertTrue(f.forces(1, em))

    def test_no_constructor_for_arbitrary_atom(self):
        with self.assertRaises(ProofError):
            check((), hyp(0, P))
        with self.assertRaises(ProofError):
            check((), Term('postulate', P))

    def test_cannot_explode_from_truth(self):
        with self.assertRaisesRegex(ProofError, '⊥E'):
            check((), abort(unit(), P))

    def test_forged_annotation_is_rejected(self):
        with self.assertRaisesRegex(ProofError, 'forged'):
            check((P,), hyp(0, Q))
        with self.assertRaisesRegex(ProofError, '⇒I'):
            check((), Term('lam', imp(P, Q), (hyp(0, P),)))

    def test_disjunction_elimination_requires_matching_result(self):
        bad = case(hyp(0, disj(P, Q)), hyp(0, P), hyp(0, Q))
        with self.assertRaisesRegex(ProofError, 'branch goals differ'):
            check((disj(P,Q),), bad)

    def test_weakening_under_lambda_and_case(self):
        original = example_or_commutes(P, Q)
        moved = weaken(original, (), R)
        self.assertEqual(check((R,), moved), original.formula)
        self.assertTrue(check_finite_soundness((R,), moved, MODELS))

    def test_renaming_is_not_capture(self):
        # Source Γ=[P], in λ Q. ... the outer P is index 1.
        proof = lam(Q, hyp(1, P))
        check((P,), proof)
        moved = weaken(proof, (P,), R)
        self.assertEqual(check((P,R), moved), imp(Q,P))
        self.assertEqual(moved.args[0].args[0], 2)

    def test_identity_substitution(self):
        gamma = (P, Q)
        proof = pair(hyp(1,P), hyp(0,Q))
        self.assertEqual(substitute(proof, gamma, gamma, identity_env(gamma)), proof)

    def test_cut_elimination_under_lambda(self):
        # Γ=[P], a=P ; body is λQ.(older newest P)
        body = lam(Q, hyp(2,P))  # Γ ▷ P ▷ Q ; old P at distance 2
        witness = hyp(0, P)
        reduced = cut((P,), witness, body)
        self.assertEqual(check((P,), reduced), imp(Q,P))
        self.assertEqual(reduced.args[0].args[0], 1)

    def test_cut_elimination_under_case(self):
        gamma = (P,)
        witness = hyp(0, P)
        # Extended context [P, P]; case on an independently available P∨Q
        # is obtained by introduction, with separately bound branch variables.
        body = case(inl(hyp(0,P), Q), hyp(1,P), hyp(1,P))
        self.assertEqual(check(gamma+(P,), body), P)
        result = cut(gamma, witness, body)
        self.assertEqual(check(gamma, result), P)
        self.assertTrue(check_finite_soundness(gamma, result, MODELS))

    def test_substitution_rejects_bad_environment(self):
        proof = hyp(0, P)
        with self.assertRaises(ProofError):
            substitute(proof, (P,), (), ())
        with self.assertRaises(ProofError):
            substitute(proof, (P,), (), (unit(),))

    def test_randomized_renaming_and_substitution_preserve_indices(self):
        rng = random.Random(180518)
        formulas = [P,Q,R,TOP,conj(P,Q),disj(Q,R),imp(P,Q)]
        for _ in range(125):
            gamma = tuple(rng.choice(formulas) for _ in range(rng.randint(1,4)))
            a = rng.randrange(len(gamma))
            b = rng.randrange(len(gamma))
            proof = pair(hyp(a,gamma[-1-a]), hyp(b,gamma[-1-b]))
            check(gamma, proof)
            fresh = rng.choice(formulas)
            moved = weaken(proof, gamma, fresh)
            self.assertEqual(check(gamma+(fresh,),moved),proof.formula)
            self.assertEqual(substitute(proof, gamma, gamma, identity_env(gamma)), proof)
            self.assertTrue(check_finite_soundness(gamma, proof, MODELS))

    def test_nested_two_branch_cut_preserves_far_binder(self):
        gamma=(P,)
        body=lam(Q,case(inl(hyp(0,Q),R),
            pair(hyp(1,Q),hyp(3,P)),
            pair(hyp(1,Q),hyp(3,P))))
        # Gamma extended with P; then Q; branch locals; oldest P is 3.
        check(gamma+(P,),body)
        reduced=cut(gamma,hyp(0,P),body)
        self.assertEqual(check(gamma,reduced),imp(Q,conj(Q,P)))
        self.assertTrue(check_finite_soundness(gamma,reduced,MODELS))


if __name__ == '__main__':
    unittest.main()
