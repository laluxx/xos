"""Cycle 57: dependent substitution fusion through all Cycle 20 binders.

Finite executable observations, NOT a universal metatheorem. In particular,
J's motive lives under TWO binders, so a one-binder lift is insufficient.
"""
import unittest
import scoped_kernel_reference as k
import cycle53_agda_modules_reference as m
import cycle56_agda_dependent_modules_reference as d
import cycle57_agda_module_fusion_reference as f
from test_cycle57_agda_module_fusion import GAMMA,DELTA,THETA,S,T

A=k.Var(1);x=k.Var(0)
ID=k.Id(A,x,x)
SIG=k.Sigma(A,k.Var(2))
MOTIVE=k.Id(k.Var(3),k.Var(2),k.Var(1))
EXAMPLES=(
    ('var',x),('sort',k.Sort(0)),('pi',k.Pi(A,k.Var(2))),
    ('pi-id',k.Pi(A,k.Id(k.Var(2),k.Var(0),k.Var(0)))),
    ('lambda',k.Lam(A,k.Var(0))),('app',k.App(k.Lam(A,k.Var(0)),x)),
    ('sigma',SIG),('pair',k.Pair(x,x,SIG)),('fst',k.Fst(k.Pair(x,x,SIG))),
    ('snd',k.Snd(k.Pair(x,x,SIG))),('unit',k.Unit()),('star',k.Star()),
    ('identity',ID),('refl',k.Refl(A,x)),
    ('J',k.J(A,x,MOTIVE,k.Refl(A,x),x,k.Refl(A,x))),
    ('let',k.Let(A,x,k.Var(0))),('annotation',k.Ann(x,A)),
    ('nested lambda',k.Lam(A,k.Lam(k.Var(2),k.Var(1)))),
    ('nested sigma',k.Sigma(A,k.Sigma(k.Var(2),k.Var(3))))
)

class FusionByConstructor(unittest.TestCase):
    def test_01_closed_under_source(self):
        for name,e in EXAMPLES:
            with self.subTest(name=name):self.assertTrue(k.scoped(e,len(GAMMA)))
    def test_02_source_infers(self):
        for name,e in EXAMPLES:
            with self.subTest(name=name):self.assertTrue(k.scoped(k.synth(GAMMA,e),len(GAMMA)))
    def test_03_fusion_literal(self):
        for name,e in EXAMPLES:
            with self.subTest(name=name):self.assertEqual(T.apply(S.apply(e)),S.compose(T).apply(e))
    def test_04_fusion_convertible(self):
        for name,e in EXAMPLES:
            with self.subTest(name=name):f._eq(THETA,T.apply(S.apply(e)),S.compose(T).apply(e),name)
    def test_05_type_preservation_first(self):
        for name,e in EXAMPLES:
            with self.subTest(name=name):self.assertTrue(S.transport(e,k.synth(GAMMA,e)))
    def test_06_type_preservation_second(self):
        for name,e in EXAMPLES:
            with self.subTest(name=name):self.assertTrue(T.transport(S.apply(e),k.synth(DELTA,S.apply(e))))
    def test_07_type_preservation_composition(self):
        for name,e in EXAMPLES:
            with self.subTest(name=name):self.assertTrue(S.compose(T).transport(e,k.synth(GAMMA,e)))
    def test_08_naturality_of_inferred_type(self):
        for name,e in EXAMPLES:
            with self.subTest(name=name):
                f._eq(THETA,S.compose(T).apply(k.synth(GAMMA,e)),k.synth(THETA,S.compose(T).apply(e)),name)
    def test_09_j_two_binders(self):
        j=EXAMPLES[14][1]
        self.assertEqual(j.motive,MOTIVE)
        self.assertEqual(S.apply(j).motive,k.Id(k.Var(4),k.Var(3),k.Var(1)))
    def test_10_j_proof_result(self):
        j=EXAMPLES[14][1]
        self.assertEqual(k.synth(GAMMA,j),ID)
        self.assertEqual(k.normal(j,len(GAMMA)),k.Refl(A,x))
    def test_11_pi_no_capture(self):
        self.assertEqual(S.apply(k.Pi(A,k.Var(2))),k.Pi(k.Var(2),k.Var(3)))
    def test_12_sigma_no_capture(self):
        self.assertEqual(S.apply(SIG),k.Sigma(k.Var(2),k.Var(3)))
    def test_13_let_no_capture(self):
        self.assertEqual(S.apply(k.Let(A,x,k.Var(0))),k.Let(k.Var(2),k.Var(1),k.Var(0)))
    def test_14_bad_binding_index_reject(self):
        with self.assertRaises(m.ModuleError):S.apply(k.J(A,x,k.Var(5),x,x,k.Refl(A,x)))
    def test_15_inconsistent_fibre_reject(self):
        with self.assertRaises(m.ModuleError):d.ContextMorphism(GAMMA,THETA,(k.Unit(),k.Var(3)))
    def test_16_staged_lifts_have_correct_arities(self):
        for e in (EXAMPLES[2][1],EXAMPLES[3][1],EXAMPLES[14][1]):
            self.assertTrue(k.scoped(S.compose(T).apply(e),len(THETA)))

class NontrivialSubstitution(unittest.TestCase):
    """A genuine contraction map, not just repeated weakenings."""
    def test_17_contraction(self):
        ctx=(k.Sort(0),k.Var(0),k.Var(1))
        sub=d.ContextMorphism(ctx,GAMMA,(k.Var(1),k.Var(0),k.Var(0)))
        self.assertEqual(sub.apply(k.Var(0)),k.Var(0))
        self.assertEqual(sub.apply(k.Var(1)),k.Var(0))
    def test_18_contraction_under_pi(self):
        ctx=(k.Sort(0),k.Var(0),k.Var(1))
        sub=d.ContextMorphism(ctx,GAMMA,(k.Var(1),k.Var(0),k.Var(0)))
        self.assertEqual(sub.apply(k.Pi(k.Var(2),k.Var(3))),k.Pi(k.Var(1),k.Var(2)))
    def test_19_contraction_associates(self):
        ctx=(k.Sort(0),k.Var(0),k.Var(1))
        sub=d.ContextMorphism(ctx,GAMMA,(k.Var(1),k.Var(0),k.Var(0)))
        self.assertEqual(sub.compose(S).compose(T),sub.compose(S.compose(T)))
    def test_20_contraction_preserves_type(self):
        ctx=(k.Sort(0),k.Var(0),k.Var(1))
        sub=d.ContextMorphism(ctx,GAMMA,(k.Var(1),k.Var(0),k.Var(0)))
        self.assertTrue(sub.transport(k.Var(0),k.Var(2)))

if __name__=='__main__':unittest.main()
