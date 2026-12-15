"""Independent reference-model regressions for the Cycle 65 core slice.

These tests exercise only the inherited Python oracle; they do not validate
Monad source compilation or behavior. Native acceptance requires the separate
compiler execution gate.
"""
from __future__ import annotations

import random
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
import scoped_kernel_reference as sk
import context_morphisms_reference as cm


def generated(rng, n, depth=3):
    if depth <= 0:
        options = [sk.Sort(0), sk.Unit(), sk.Star()]
        if n:
            options.append(sk.Var(rng.randrange(n)))
        return rng.choice(options)
    case = rng.randrange(16)
    f = lambda m: generated(rng, m, depth - 1)
    if case == 0 and n:
        return sk.Var(rng.randrange(n))
    if case == 1:
        return sk.Pi(f(n), f(n + 1))
    if case == 2:
        return sk.Lam(f(n), f(n + 1))
    if case == 3:
        return sk.Sigma(f(n), f(n + 1))
    if case == 4:
        return sk.App(f(n), f(n))
    if case == 5:
        return sk.Pair(f(n), f(n), f(n))
    if case == 6:
        return sk.Fst(f(n))
    if case == 7:
        return sk.Snd(f(n))
    if case == 8:
        return sk.Id(f(n), f(n), f(n))
    if case == 9:
        return sk.Refl(f(n), f(n))
    if case == 10:
        return sk.J(f(n), f(n), f(n + 2), f(n), f(n), f(n))
    if case == 11:
        return sk.Let(f(n), f(n), f(n + 1))
    if case == 12:
        return sk.Ann(f(n), f(n))
    return f(n)


class IndependentOracleChecks(unittest.TestCase):
    def test_beta(self):
        self.assertTrue(
            sk.convertible(sk.App(sk.Lam(sk.Unit(), sk.Var(0)), sk.Star()), sk.Star())
        )

    def test_sigma_beta(self):
        sigma = sk.Sigma(sk.Unit(), sk.Unit())
        value = sk.Pair(sk.Star(), sk.Star(), sigma)
        self.assertTrue(sk.convertible(sk.Fst(value), sk.Star()))
        self.assertTrue(sk.convertible(sk.Snd(value), sk.Star()))

    def test_zeta(self):
        self.assertTrue(sk.convertible(sk.Let(sk.Unit(), sk.Star(), sk.Var(0)), sk.Star()))

    def test_j_beta_and_two_binder_motive(self):
        j = sk.J(sk.Unit(), sk.Star(), sk.Var(1), sk.Star(), sk.Star(), sk.Refl(sk.Unit(), sk.Star()))
        self.assertTrue(sk.scoped(j, 0))
        self.assertTrue(sk.convertible(j, sk.Star()))

    def test_annotation_allows_bidirectional_lambda(self):
        ident = sk.Ann(sk.Lam(sk.Unit(), sk.Var(0)), sk.Pi(sk.Unit(), sk.Unit()))
        sk.check_closed(ident, sk.Pi(sk.Unit(), sk.Unit()))

    def test_bad_type_rejected(self):
        with self.assertRaises(sk.KernelError):
            sk.check_closed(sk.Star(), sk.Pi(sk.Unit(), sk.Unit()))

    def test_illegal_scope_rejected(self):
        self.assertFalse(sk.scoped(sk.Var(0), 0))

    def test_identity_substitution_random_indexed(self):
        rng = random.Random(65)
        for _ in range(125):
            n = rng.randrange(4)
            term = generated(rng, n)
            self.assertEqual(cm.substitute(term, cm.identity_substitution(n)), term)

    def test_substitution_fusion_random_indexed(self):
        rng = random.Random(6501)
        for _ in range(200):
            n, m, k = [rng.randrange(4) for _ in range(3)]
            term = generated(rng, n)
            sigma = cm.Substitution(n, m, tuple(generated(rng, m, 2) for _ in range(n)))
            tau = cm.Substitution(m, k, tuple(generated(rng, k, 2) for _ in range(m)))
            self.assertEqual(
                cm.substitute(cm.substitute(term, sigma), tau),
                cm.substitute(term, cm.compose_substitution(sigma, tau)),
            )

    def test_j_lift_reindexes_both_binders(self):
        motive = sk.App(sk.Var(1), sk.Var(0))
        term = sk.J(sk.Var(0), sk.Var(0), motive, sk.Var(0), sk.Var(0), sk.Var(0))
        sigma = cm.Substitution(1, 2, (sk.Var(1),))
        result = cm.substitute(term, sigma)
        self.assertEqual(result.motive, motive)
        self.assertTrue(sk.scoped(result, 2))


if __name__ == "__main__":
    unittest.main()
