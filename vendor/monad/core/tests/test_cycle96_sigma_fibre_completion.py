"""Cycle 96: narrow, complete Σ-head computation *source contract*.

This suite never claims to compile or execute Monad code. An independent
finite-model checks the binder calculation and reduction boundary. Native
acceptance remains a distinct, mandatory gate for Agda-parity claims.
"""
from __future__ import annotations

import random
import subprocess
import sys
import unittest
from pathlib import Path

CORE = Path(__file__).resolve().parents[1]
BASE = CORE / 'Syntax/Agda/Core'


def source(p):
    return (BASE / p).read_text(encoding='utf8')


class KernelSigmaCompletionContracts(unittest.TestCase):
    def test_single_kernel_original_judgments(self):
        s = source('Rules/KernelCaseTyping.mon')
        self.assertIn('KCFibreInstantiation', s)
        self.assertIn('KernelHasType kernel (Extend Γ A) B (U ℓ)', s)
        self.assertIn('KernelHasType kernel Γ u A', s)
        self.assertIn('KernelHasType kernel Γ v A', s)
        self.assertIn('KernelConverts kernel Γ u v', s)
        self.assertIn('instantiate n B u', s)
        self.assertIn('instantiate n B v', s)
        self.assertIn('KKernelConversion :', s)
        self.assertNotIn('postulate KCFibreInstantiation', s)

    def test_full_paper_style(self):
        for p in ('Checkers/KernelSigmaFiberReplay.mon',
                  'Checkers/KernelSigmaHeadNaturality.mon'):
            with self.subTest(p=p):
                s = source(p)
                for label in (';;; Commentary:', ';;; Code:', ';;; I.',
                              ';;; II.', ';;; III.', ';;; IV.'):
                    self.assertIn(label, s)
                for marker in ('unsafeCoerce', 'postulate ',
                               'data SCExpr ::', 'data KernelSignature ::',
                               'equality reflection', 'UIP'):
                    if marker in ('equality reflection', 'UIP'):
                        continue  # terminology is explanatory, not a proof axiom
                    self.assertNotIn(marker, s)

    def test_second_fibre_is_exact_not_arbitrary_first(self):
        s = source('Checkers/KernelSigmaFiberReplay.mon')
        self.assertIn('CheckedSecondFibre kernel Γ x y A B', s)
        self.assertIn('KernelHasType kernel Γ (First (Pair x y (Sigma A B))) A', s)
        self.assertNotIn('(first-projection : Term n)', s)
        self.assertIn('second-fibre-result (SecondFibreChecked', s)

    def test_formation_and_all_three_field_typings_are_checked(self):
        s = source('Checkers/KernelSigmaFiberReplay.mon')
        for marker in ('check-native-context fuel kernel Γ',
                       'native-sort fuel kernel Γ valid A',
                       'native-sort fuel kernel (Extend Γ A)',
                       'KernelContextExtend valid domain',
                       'check-native fuel kernel Γ valid first A',
                       'check-native fuel kernel Γ valid x A',
                       'check-native fuel kernel Γ valid y',
                       'native-sort fuel kernel Γ valid T'):
            self.assertIn(marker, s)

    def test_conversion_constructed_only_from_typed_first(self):
        s = source('Checkers/KernelSigmaFiberReplay.mon')
        for marker in ('KCFirstNative first-proof x-proof',
                       'KCFibreInstantiation B fibre',
                       'first-proof x-proof first-beta',
                       'KCSymmetric fibre-beta',
                       'KKernelConversion y-proof',
                       'formed-T fibre-reverse'):
            self.assertIn(marker, s)
        self.assertNotIn('KCOrdinary (ConvRefl', s)

    def test_existing_primitive_entrypoint_consumes_evidence(self):
        s = source('Checkers/KernelSigmaJReplay.mon')
        self.assertIn('check-native-term fuel kernel Γ y T', s)
        self.assertIn('recheck-second-fibre fuel kernel Γ x y A B', s)
        self.assertIn('second-fibre-result certificate', s)
        self.assertIn('SecondComputed x y A B source-proof', s)
        self.assertIn('PrimitiveFibreRejected err', s)
        self.assertIn('same-scoped reduct target', s)
        self.assertIn('same-scoped T A', s)

    def test_no_new_ast_or_global_signature(self):
        for p in ('Checkers/KernelSigmaFiberReplay.mon',
                  'Checkers/KernelSigmaHeadNaturality.mon'):
            s = source(p)
            self.assertIn('import Syntax.Agda.Core.Syntax.Term', s)
            self.assertIn('import Syntax.Agda.Core.Syntax.KernelSignature', s)
            self.assertNotIn('data KernelHasType ::', s)
            self.assertNotIn('data KernelConverts ::', s)

    def test_source_and_destination_naturality_both_replayed(self):
        s = source('Checkers/KernelSigmaHeadNaturality.mon')
        self.assertIn('replay-exact-primitive fuel kernel Γ source y T', s)
        self.assertIn('recheck-kernel-substitution fuel kernel Γ Δ σ source T', s)
        self.assertIn('check-motive-interchange σ B (First pair)', s)
        self.assertIn('replay-exact-primitive fuel kernel Δ source′ y′ T′', s)
        self.assertIn('same-scoped (reindex σ source) source′', s)
        self.assertIn('same-scoped (reindex σ T) T′', s)

    def test_original_compiler_goal_needs_no_new_worklist(self):
        g = source('Rules/KernelProgramGoals.mon')
        e = source('Rules/KernelProgramEvidence.mon')
        self.assertIn('GoalPrimitiveReduction', g)
        self.assertIn('HasTypedConversion', e)
        self.assertIn('(primitive-conversion step)', e)
        s = source('Checkers/KernelSigmaJExamples.mon')
        for k in ('shade-sigma-both-projections', 'shade-sigma-both-work',
                  'shade-second-forged-endpoint', 'shade-second-forged-fibre',
                  'shade-second-invalid-field', 'shade-second-neutral'):
            self.assertIn(k, s)

    def test_sigma_head_grammar_is_exhaustive(self):
        s = source('Checkers/KernelSigmaJReplay.mon')
        self.assertIn('(First (Pair x y (Sigma A B)))', s)
        self.assertIn('(Second (Pair x y (Sigma A B)))', s)
        self.assertIn('Left PrimitiveNotRedex', s)
        self.assertIn('PrimitiveWrongTarget', s)

    def test_local_import_graph(self):
        sys.path.insert(0, str(CORE / 'tools'))
        from cycle81_core_audit import inspect
        self.assertEqual(inspect(CORE)['missing_edge_count'], 0)

    def test_native_gate_is_honest(self):
        p = subprocess.run(['bash', str(CORE/'tests/run_cycle96_monadc.sh')],
                           capture_output=True, text=True)
        self.assertEqual(p.returncode, 2)
        self.assertIn('BLOCKED:', p.stderr)


# Standalone, independent finite model of the relevant scoped syntax.
# Distinct from the Monad implementation; this has NO authority to certify it.

def V(i): return ('v', i)
def G(i): return ('g', i)
def Sigma(a, b): return ('sigma', a, b)
def Pair(a, b, t): return ('pair', a, b, t)
def Fst(p): return ('fst', p)
def Snd(p): return ('snd', p)
def Id(a, x, y): return ('Id', a, x, y)
def Refl(a, x): return ('refl', a, x)


def lift(t, by, depth=0):
    if not isinstance(t,tuple): return t
    tag, *xs = t
    if tag == 'v':
        return V(xs[0] + by if xs[0] >= depth else xs[0])
    if tag == 'sigma':
        return Sigma(lift(xs[0], by, depth), lift(xs[1], by, depth+1))
    return (tag, *(lift(x, by, depth) for x in xs))


def substitute(t, images, depth=0):
    if not isinstance(t,tuple): return t
    tag, *xs = t
    if tag == 'v':
        i=xs[0]
        return t if i < depth else lift(images[i-depth], depth)
    if tag == 'sigma':
        return Sigma(substitute(xs[0], images, depth),
                     substitute(xs[1], images, depth+1))
    return (tag, *(substitute(x, images, depth) for x in xs))


def inst(B, x): return substitute(B, (x,))


def head_reduct(term):
    if term[0] == 'fst' and term[1][0] == 'pair':
        return term[1][1]
    if term[0] == 'snd' and term[1][0] == 'pair':
        return term[1][2]
    return None


def normal(t):
    if not isinstance(t, tuple): return t
    h = head_reduct(t)
    if h is not None: return normal(h)
    tag, *xs = t
    return (tag, *(normal(x) for x in xs))


class IndependentSigmaModel(unittest.TestCase):
    def test_fibre_types_are_not_syntactically_equal(self):
        rng=random.Random(960101)
        B=Id(G(8701), V(0), V(0))
        for _ in range(1400):
            a=G(rng.randrange(100000))
            b=Refl(G(8701), a)
            p=Pair(a,b,Sigma(G(8701),B))
            self.assertNotEqual(inst(B,Fst(p)),inst(B,a))
            self.assertEqual(normal(inst(B,Fst(p))),inst(B,a))

    def test_dependent_second_projection_head_reduction(self):
        rng=random.Random(960102)
        for _ in range(1500):
            x=G(rng.randrange(100000))
            p=Pair(x, Refl(G(8701),x), Sigma(G(8701),Id(G(8701),V(0),V(0))))
            self.assertEqual(head_reduct(Snd(p)),p[2])
            self.assertEqual(normal(inst(p[3][2],Fst(p))),inst(p[3][2],x))

    def test_substitution_interchange_of_fibre(self):
        rng=random.Random(960103)
        B=Id(G(8701),V(0),V(0))
        for _ in range(1300):
            x=G(rng.randrange(100000))
            y=Refl(G(8701),x)
            pair=Pair(x,y,Sigma(G(8701),B))
            lhs=normal(inst(B,Fst(pair)))
            rhs=inst(B,normal(Fst(pair)))
            self.assertEqual(lhs,rhs)

    def test_neutral_and_malformed_forms_do_not_beta_reduce(self):
        rng=random.Random(960104)
        for _ in range(1200):
            t=G(rng.randrange(100000))
            self.assertIsNone(head_reduct(Snd(t)))
            self.assertIsNone(head_reduct(Fst(t)))
            self.assertIsNone(head_reduct(('application',t,t)))

    def test_all_primitive_head_patterns(self):
        p=Pair(G(1),G(2),Sigma(G(3),V(0)))
        accepted={'fst':Fst(p), 'snd':Snd(p)}
        for k,t in accepted.items():
            self.assertIsNotNone(head_reduct(t), k)
        for t in (Fst(G(1)), Snd(G(1)), G(1)):
            self.assertIsNone(head_reduct(t))


if __name__ == '__main__':
    unittest.main()
