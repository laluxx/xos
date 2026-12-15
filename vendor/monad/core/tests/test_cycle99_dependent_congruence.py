"""Cycle 99: source-contract tests plus an INDEPENDENT finite typed model.

The model is deliberately smaller than Monad's SCExpr and is not a compiler,
proof assistant, Agda checker, or native execution of any .mon definition.
"""
from __future__ import annotations
import random
import sys
import subprocess
import unittest
from pathlib import Path

CORE = Path(__file__).resolve().parents[1]
ROOT = CORE / 'Syntax/Agda/Core'


def source(rel: str) -> str:
    return (ROOT / rel).read_text(encoding='utf-8')


class DependentConversionContracts(unittest.TestCase):
    def test_paper_style_and_no_new_authority(self):
        for path in ('Rules/KernelCaseTyping.mon',
                     'Rules/KernelDefinitionalEquality.mon',
                     'Checkers/KernelDefinitionalChecking.mon',
                     'Checkers/KernelDependentCongruenceExamples.mon'):
            text = source(path)
            self.assertIn(';;; Commentary:', text)
            self.assertIn(';;; I.', text)
            self.assertNotIn('unsafeCoerce', text)
            self.assertNotIn('postulate ', text)
            self.assertNotIn('data SCExpr ::', text)
            self.assertNotIn('data KernelSignature ::', text)

    def test_original_conversion_is_extended_not_replaced(self):
        text = source('Rules/KernelCaseTyping.mon')
        for marker in ('KCSigmaCodomain', 'KCPairFixedFirst',
                       'KCIdentityEndpoints', 'KCReflexivityArgument',
                       'KCAscriptionCongruence',
                       'KernelConverts kernel Γ', 'KernelHasType kernel Γ'):
            self.assertIn(marker, text)

    def test_all_new_derivations_project_into_original_conversion(self):
        text = source('Rules/KernelDefinitionalEquality.mon')
        for marker in ('KDFixedSigmaCodomain', 'KDPairFixedFirst',
                       'KDIdentityFixedCarrier', 'KDReflFixedCarrier',
                       'KDAscription', 'definitional-converts',
                       'KCSigmaCodomain (definitional-converts bodies)',
                       'KCPairFixedFirst A B first (definitional-converts second)',
                       'KCIdentityEndpoints A (definitional-converts x)',
                       'KCReflexivityArgument A (definitional-converts x)',
                       'KCAscriptionCongruence A (definitional-converts inner)'):
            self.assertIn(marker, text)

    def test_projection_of_source_and_target_is_total(self):
        text = source('Rules/KernelDefinitionalEquality.mon')
        names = ('KDFixedSigmaCodomain', 'KDPairFixedFirst',
                 'KDIdentityFixedCarrier', 'KDReflFixedCarrier', 'KDAscription')
        for name in names:
            self.assertIn('definitional-source (' + name, text)
            self.assertIn('definitional-target (' + name, text)

    def test_exact_dependent_pair_fibre(self):
        text = source('Checkers/KernelDefinitionalChecking.mon')
        for marker in ('same-scoped x y', 'Just refl',
                       'same-scoped (Sigma D B) (Sigma A F)',
                       'instantiate n F x', 'KDPairFixedFirst A F x second',
                       'DefinitionPairFirst'):
            self.assertIn(marker, text)
        self.assertLess(text.index('same-scoped x y'),
                        text.index('KDPairFixedFirst A F x second'))

    def test_fixed_sigma_binder_and_two_identity_endpoints(self):
        text = source('Checkers/KernelDefinitionalChecking.mon')
        for marker in ('same-scoped D E',
                       'KernelContextExtend valid formed',
                       'compare-native-from fuel budget checkFuel',
                       '(Extend Γ D) extended B C (U k)',
                       'KDIdentityFixedCarrier D',
                       'DefinitionIdentityLeft', 'DefinitionIdentityRight',
                       'typed-x typed-u', 'typed-y typed-v'):
            self.assertIn(marker, text)

    def test_refl_does_not_assume_uip(self):
        text = source('Checkers/KernelDefinitionalChecking.mon')
        self.assertIn('KDReflFixedCarrier D same', text)
        self.assertIn('left-proof right-proof', text)
        self.assertNotIn('UIP', text.split(';;; IX. Refl congruence')[1].split(';;; X.')[0])

    def test_ascriptions_keep_the_annotation(self):
        text = source('Checkers/KernelDefinitionalChecking.mon')
        for marker in ('(Ascribe t D) (Ascribe u E)',
                       'same-scoped D A',
                       'DefinitionAnnotationMismatch',
                       'KDAscription A same'):
            self.assertIn(marker, text)

    def test_programs_carry_original_atomic_goal(self):
        text = source('Checkers/KernelDependentCongruenceExamples.mon')
        for marker in ('Program linked-declarations',
                       'GoalDefinitionalEquality',
                       'shade-computing-codomain', 'dependent-proof-sigma',
                       'dependent-proof-pair-program',
                       'pair-changing-first-rejected',
                       'identity-both-program', 'identity-disjoint-rejected',
                       'ascription-congruence-program',
                       'late-rejection-program', 'exhausted-equality-program',
                       'inspect-kernel-work', 'replay-program-report'):
            self.assertIn(marker, text)

    def test_import_graph(self):
        sys.path.insert(0, str(CORE / 'tools'))
        from cycle81_core_audit import inspect
        self.assertEqual(inspect(CORE)['missing_edge_count'], 0)

    def test_native_gate_is_explicit(self):
        run = subprocess.run(['bash', str(CORE / 'tests/run_cycle99_monadc.sh')],
                             capture_output=True, text=True)
        self.assertEqual(run.returncode, 2)
        self.assertIn('BLOCKED', run.stderr)


# Typed finite syntax. A binder uses de Bruijn Var(0) and the second
# component type of Sigma A B is instantiated at the actual first value.
SHADE = ('Shade',)
U0 = ('U', 0)
DARK, LIGHT = ('dark',), ('light',)


def V(i): return ('V', i)
def Pi(a, b): return ('Pi', a, b)
def Lam(a, b): return ('Lam', a, b)
def App(f, a): return ('App', f, a)
def Sigma(a, b): return ('Sigma', a, b)
def Pair(a, b, t): return ('Pair', a, b, t)
def Id(a, x, y): return ('Id', a, x, y)
def Refl(a, x): return ('Refl', a, x)
def Ann(x, a): return ('Ann', x, a)


def shift(t, amount, cutoff=0):
    tag = t[0]
    if tag == 'V': return V(t[1] + amount) if t[1] >= cutoff else t
    if tag in ('Pi', 'Sigma', 'Lam'):
        return (tag, shift(t[1], amount, cutoff), shift(t[2], amount, cutoff + 1))
    if tag in ('App', 'Id'):
        return (tag, *(shift(x, amount, cutoff) for x in t[1:]))
    if tag == 'Pair':
        return Pair(*(shift(x, amount, cutoff) for x in t[1:]))
    if tag in ('Refl', 'Ann'):
        return (tag, *(shift(x, amount, cutoff) for x in t[1:]))
    return t


def subst(t, value, depth=0):
    tag = t[0]
    if tag == 'V':
        return shift(value, depth) if t[1] == depth else V(t[1] - 1) if t[1] > depth else t
    if tag in ('Pi', 'Sigma', 'Lam'):
        return (tag, subst(t[1], value, depth), subst(t[2], value, depth + 1))
    if tag in ('App', 'Id', 'Pair', 'Refl', 'Ann'):
        return (tag, *(subst(x, value, depth) for x in t[1:]))
    return t


def typeof(t, ctx=()):
    tag = t[0]
    if tag == 'Shade': return U0
    if tag == 'U': return ('U', t[1] + 1)
    if tag in ('dark', 'light'): return SHADE
    if tag == 'V': return ctx[t[1]]
    if tag in ('Pi', 'Sigma'):
        if typeof(t[1], ctx)[0] != 'U' or typeof(t[2], (t[1],) + ctx)[0] != 'U':
            raise TypeError('invalid dependent type')
        return U0  # the finite fragment uses one predicative data universe
    if tag == 'Lam': return Pi(t[1], typeof(t[2], (t[1],) + ctx))
    if tag == 'App':
        f = typeof(t[1], ctx)
        if f[0] != 'Pi' or typeof(t[2], ctx) != f[1]:
            raise TypeError('bad application')
        return subst(f[2], t[2])
    if tag == 'Id':
        a = t[1]
        if typeof(a, ctx)[0] != 'U' or typeof(t[2], ctx) != a or typeof(t[3], ctx) != a:
            raise TypeError('invalid identity endpoints')
        return U0
    if tag == 'Refl':
        a, x = t[1:]
        if typeof(x, ctx) != a:
            raise TypeError('ill-typed reflexivity')
        return Id(a, x, x)
    if tag == 'Pair':
        x, y, tpe = t[1:]
        if tpe[0] != 'Sigma' or typeof(x, ctx) != tpe[1] or typeof(y, ctx) != subst(tpe[2], x):
            raise TypeError('wrong pair fibre')
        return tpe
    if tag == 'Ann':
        if typeof(t[1], ctx) != t[2]: raise TypeError('wrong ascription')
        return t[2]
    raise TypeError(tag)


def head(t, fuel=12):
    while fuel:
        if t[0] == 'App' and t[1][0] == 'Lam':
            t = subst(t[1][2], t[2]); fuel -= 1; continue
        break
    if t[0] == 'App' and t[1][0] == 'Lam': raise TimeoutError('fuel')
    return t


def equal(t, u, expected, ctx=(), depth=20, budget=12):
    if depth <= 0 or budget < 0: return False
    try:
        if typeof(t, ctx) != expected or typeof(u, ctx) != expected: return False
        l, r = head(t, budget), head(u, budget)
    except (TypeError, IndexError, TimeoutError): return False
    if l == r: return True
    tag = l[0]
    if tag != r[0]: return False
    if tag == 'Sigma':
        a, b = l[1:]
        return a == r[1] and equal(b, r[2], U0, (a,) + ctx, depth-1, budget)
    if tag == 'Pair':
        x, b, tpe = l[1:]
        return (tpe == r[3] == expected and x == r[1] and
                equal(b, r[2], subst(tpe[2], x), ctx, depth-1, budget))
    if tag == 'Id':
        carrier, x, y = l[1:]
        return (carrier == r[1] and
                equal(x, r[2], carrier, ctx, depth-1, budget) and
                equal(y, r[3], carrier, ctx, depth-1, budget))
    if tag == 'Refl':
        carrier = l[1]
        return carrier == r[1] and equal(l[2], r[2], carrier, ctx, depth-1, budget)
    if tag == 'Ann':
        return l[2] == r[2] == expected and equal(l[1], r[1], expected, ctx, depth-1, budget)
    if tag == 'App':
        try:
            typ = typeof(l[1], ctx)
            return (typ[0] == 'Pi' and
                    equal(l[1], r[1], typ, ctx, depth-1, budget) and
                    equal(l[2], r[2], typ[1], ctx, depth-1, budget))
        except (TypeError, IndexError): return False
    return False


class IndependentFiniteModel(unittest.TestCase):
    def test_sigma_fixed_domain_codomain_beta(self):
        for _ in range(900):
            a = SHADE
            t = Sigma(a, App(Lam(U0, V(0)), a))
            self.assertTrue(equal(t, Sigma(a, a), U0))
            self.assertFalse(equal(t, Sigma(Id(a, DARK, DARK), a), U0))

    def test_dependent_pair_second_proof(self):
        fibre = Id(SHADE, V(0), V(0))
        s = Sigma(SHADE, fibre)
        exact_proof = Refl(SHADE, DARK)
        for _ in range(1100):
            proof_beta = App(Lam(Id(SHADE, DARK, DARK), V(0)), exact_proof)
            self.assertTrue(equal(Pair(DARK, proof_beta, s), Pair(DARK, exact_proof, s), s))
            self.assertFalse(equal(Pair(LIGHT, Refl(SHADE, LIGHT), s),
                                   Pair(DARK, exact_proof, s), s))

    def test_two_identity_endpoints(self):
        for _ in range(1300):
            x = DARK if random.getrandbits(1) else LIGHT
            beta = App(Lam(SHADE, V(0)), x)
            self.assertTrue(equal(Id(SHADE, beta, beta), Id(SHADE, x, x), U0))
            opposite = LIGHT if x == DARK else DARK
            self.assertFalse(equal(Id(SHADE, x, opposite), Id(SHADE, x, x), U0))

    def test_refl_does_not_imply_proof_irrelevance(self):
        for _ in range(1000):
            x = DARK if random.getrandbits(1) else LIGHT
            refl = Refl(SHADE, x)
            self.assertTrue(equal(refl, refl, Id(SHADE, x, x)))
            wrong = LIGHT if x == DARK else DARK
            self.assertFalse(equal(refl, Refl(SHADE, wrong), Id(SHADE, x, x)))

    def test_annotated_terms_and_false_types(self):
        for _ in range(1200):
            x = DARK if random.getrandbits(1) else LIGHT
            beta = App(Lam(SHADE, V(0)), x)
            self.assertTrue(equal(Ann(beta, SHADE), Ann(x, SHADE), SHADE))
            self.assertFalse(equal(Ann(beta, SHADE), Ann(x, U0), SHADE))

    def test_bounded_fuel_and_late_failure(self):
        for _ in range(300):
            beta = App(Lam(SHADE, V(0)), DARK)
            self.assertFalse(equal(Id(SHADE, beta, beta), Id(SHADE, DARK, DARK), U0, budget=0))
            sequence = [equal(Id(SHADE, beta, beta), Id(SHADE, DARK, DARK), U0),
                        equal(Id(SHADE, DARK, LIGHT), Id(SHADE, DARK, DARK), U0)]
            self.assertEqual(sequence, [True, False])


if __name__ == '__main__':
    unittest.main()
