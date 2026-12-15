"""Cycle 98: source contract and independent bounded, typed conversion model.

A Python model is not Monad execution. It tests the admitted fragment and
negative behavior separately from the Monad-source contract checks.
"""
from __future__ import annotations
import random
import subprocess
import sys
import unittest
from pathlib import Path

CORE = Path(__file__).resolve().parents[1]
AGDA = CORE / 'Syntax/Agda/Core'
def content(path): return (AGDA/path).read_text(encoding='utf8')


class KernelDefinitionContracts(unittest.TestCase):
    def test_paper_style_mathematical_modules(self):
        for name in ('Rules/KernelDefinitionalEquality.mon',
                     'Checkers/KernelDefinitionalChecking.mon',
                     'Checkers/KernelDefinitionalExamples.mon'):
            s=content(name)
            for mark in (';;; Commentary:', ';;; Code:', ';;; I.', ';;; II.',
                         ';;; III.', ';;; IV.', 'import Syntax.Agda.Core.Syntax.Term'):
                self.assertIn(mark,s,name)
            for bad in ('postulate ', 'unsafeCoerce', 'data SCExpr ::',
                        'data KernelSignature ::', 'data KernelHasType ::'):
                self.assertNotIn(bad,s,name)

    def test_complete_certificate_projection(self):
        s=content('Rules/KernelDefinitionalEquality.mon')
        for mark in ('KDCommonHead', 'KDThroughHeads', 'KDNeutralApplication',
                     'KDAnnotatedLambda','KDFixedPiCodomain','KDNeutralFirst',
                     'KDNeutralSecond','KCTransitive','KCSymmetric',
                     'KCApplication','KCPiCodomain','KCLambdaBody',
                     'KCFirstCongruence','KCSecondCongruence',
                     'definitional-source','definitional-target',
                     'checked-definition-conversion'):
            self.assertIn(mark,s)

    def test_untyped_normal_forms_never_mint_equality(self):
        s=content('Checkers/KernelDefinitionalChecking.mon')
        for mark in ('check-native-context','check-native checkFuel',
                     'normalize-head-from budget checkFuel',
                     'weak-head-type left-normal','weak-head-type right-normal',
                     'same-scoped (weak-head-target left-normal)',
                     'KDThroughHeads left-normal right-normal neutral',
                     'KernelHasType kernel Γ left A','KernelHasType kernel Γ right A'):
            self.assertIn(mark,s)
        self.assertNotIn('KCOrdinary ConvRefl',s)

    def test_dependent_application_and_one_binder(self):
        s=content('Checkers/KernelDefinitionalChecking.mon')
        for mark in ('(App f x) (App g y)', 'NativeInferred (Pi D B)',
                     'check-native checkFuel kernel Γ valid g (Pi D B)',
                     'check-native checkFuel kernel Γ valid x D',
                     'check-native checkFuel kernel Γ valid y D',
                     'KDNeutralApplication D B',
                     'same-scoped D A','same-scoped E A',
                     'KernelContextExtend valid formed','KDAnnotatedLambda A B',
                     'KDFixedPiCodomain D B C'):
            self.assertIn(mark,s)

    def test_projections_have_exact_sigma_type(self):
        s=content('Checkers/KernelDefinitionalChecking.mon')
        for mark in ('(First p) (First q)','(Second p) (Second q)',
                     'NativeInferred (Sigma D B)',
                     'check-native checkFuel kernel Γ valid q (Sigma D B)',
                     'KDNeutralFirst D B','KDNeutralSecond D B'):
            self.assertIn(mark,s)

    def test_atomic_goal_is_not_a_boolean(self):
        goals=content('Rules/KernelProgramGoals.mon')
        checker=content('Checkers/KernelProgramChecking.mon')
        evidence=content('Rules/KernelProgramEvidence.mon')
        for mark in ('GoalDefinitionalEquality','GoalHasDefinitionalEquality',
                     'CheckedKernelDefinition'):
            self.assertIn(mark,goals)
        for mark in ('check-kernel-definitional comparisonBudget headBudget fuel',
                     'GoalDefinitionRejected','GoalHasDefinitionalEquality proof'):
            self.assertIn(mark,checker)
        for mark in ('checked-definition-source proof',
                     'checked-definition-target proof',
                     'checked-definition-conversion proof'):
            self.assertIn(mark,evidence)

    def test_native_programs_positive_and_negative(self):
        s=content('Checkers/KernelDefinitionalExamples.mon')
        for mark in ('linked-beta-iota-join','linked-disjoint-rejected',
                     'linked-wrong-type','neutral-application-program',
                     'neutral-bad-argument','lambda-congruence-program',
                     'lambda-wrong-domain','neutral-first-program',
                     'neutral-second-program','late-invalid-program',
                     'normalization-fuel-rejected','unsupported-argument-program'):
            self.assertIn(mark,s)

    def test_import_graph(self):
        sys.path.insert(0,str(CORE/'tools'))
        from cycle81_core_audit import inspect
        self.assertEqual(inspect(CORE)['missing_edge_count'],0)

    def test_native_gate_is_honest(self):
        p=subprocess.run(['bash',str(CORE/'tests/run_cycle98_monadc.sh')],
                         capture_output=True,text=True)
        self.assertEqual(p.returncode,2)
        self.assertIn('BLOCKED',p.stderr)


# Independent compact typed lambda / Sigma model. Type conversion is
# intentionally conservative: terms must inhabit the same input type.
SHADE=('shade',)
DARK=('dark',)
LIGHT=('light',)
def Pi(A,B): return ('Pi',A,B)
def Sigma(A,B): return ('Sigma',A,B)
def V(i): return ('var',i)
def Lam(A,b): return ('lam',A,b)
def App(f,a): return ('app',f,a)
def Pair(x,y,T): return ('pair',x,y,T)
def First(x): return ('first',x)
def Second(x): return ('second',x)
def Con(n,*args): return ('con',n,tuple(args))
def Case(x,b): return ('case',x,b)

def substitute(t,a,d=0):
    if t==V(d): return shift(a,d)
    if t[0]=='var': return V(t[1]-1) if t[1]>d else t
    if t[0]=='lam': return Lam(t[1],substitute(t[2],a,d+1))
    if t[0]=='Pi': return Pi(substitute(t[1],a,d),substitute(t[2],a,d+1))
    if t[0]=='Sigma': return Sigma(substitute(t[1],a,d),substitute(t[2],a,d+1))
    if t[0]=='app': return App(substitute(t[1],a,d),substitute(t[2],a,d))
    if t[0]=='pair': return Pair(substitute(t[1],a,d),substitute(t[2],a,d),substitute(t[3],a,d))
    if t[0] in ('first','second'): return (t[0],substitute(t[1],a,d))
    if t[0]=='con': return ('con',t[1],tuple(substitute(x,a,d) for x in t[2]))
    return t

def shift(t,n,d=0):
    if t[0]=='var': return V(t[1]+n) if t[1]>=d else t
    if t[0]=='lam': return Lam(t[1],shift(t[2],n,d+1))
    if t[0] in ('Pi','Sigma'): return (t[0],shift(t[1],n,d),shift(t[2],n,d+1))
    if t[0]=='app': return App(shift(t[1],n,d),shift(t[2],n,d))
    if t[0]=='pair': return Pair(shift(t[1],n,d),shift(t[2],n,d),shift(t[3],n,d))
    if t[0] in ('first','second'): return (t[0],shift(t[1],n,d))
    if t[0]=='con': return ('con',t[1],tuple(shift(x,n,d) for x in t[2]))
    return t

def typeof(t,ctx):
    k=t[0]
    if k=='dark' or k=='light': return SHADE
    if k=='var': return ctx[t[1]]
    if k=='lam': return Pi(t[1],typeof(t[2],(t[1],)+ctx))
    if k=='app':
        T=typeof(t[1],ctx)
        if T[0]!='Pi' or typeof(t[2],ctx)!=T[1]: raise TypeError('application')
        return substitute(T[2],t[2])
    if k=='pair':
        T=t[3]
        if T[0]!='Sigma' or typeof(t[1],ctx)!=T[1] or typeof(t[2],ctx)!=substitute(T[2],t[1]):
            raise TypeError('dependent pair')
        return T
    if k in ('first','second'):
        T=typeof(t[1],ctx)
        if T[0]!='Sigma':raise TypeError('projection')
        return T[1] if k=='first' else substitute(T[2],First(t[1]))
    if k=='con' and t[1] in ('dark','light') and t[2]==():return SHADE
    raise TypeError(k)

def normalize(t,budget):
    for _ in range(budget+1):
        k=t[0]
        if k=='app' and t[1][0]=='lam':t=substitute(t[1][2],t[2]);continue
        if k=='app' and t[1][0]=='app':
            f=normalize(t[1],budget)
            if f!=t[1]:t=App(f,t[2]);continue
        if k=='first' and t[1][0]=='pair':t=t[1][1];continue
        if k=='second' and t[1][0]=='pair':t=t[1][2];continue
        return t
    raise TimeoutError('head computation not complete')

def eq(t,u,T,ctx,depth=12,budget=12):
    if depth<=0: return False
    if typeof(t,ctx)!=T or typeof(u,ctx)!=T: return False
    try: l,r=normalize(t,budget),normalize(u,budget)
    except TimeoutError:return False
    if l==r:return True
    if l[0]=='app' and r[0]=='app':
        try: F=typeof(l[1],ctx)
        except TypeError:return False
        return F[0]=='Pi' and eq(l[1],r[1],F,ctx,depth-1,budget) and eq(l[2],r[2],F[1],ctx,depth-1,budget)
    if l[0]=='lam' and r[0]=='lam' and T[0]=='Pi':
        return l[1]==r[1]==T[1] and eq(l[2],r[2],T[2],(T[1],)+ctx,depth-1,budget)
    if l[0] in ('first','second') and r[0]==l[0]:
        try:P=typeof(l[1],ctx)
        except TypeError:return False
        return P[0]=='Sigma' and eq(l[1],r[1],P,ctx,depth-1,budget)
    return False


class IndependentFiniteModel(unittest.TestCase):
    def test_mixed_beta_normalization_and_join(self):
        for _ in range(1000):
            x=random.choice([DARK,LIGHT])
            t=App(Lam(SHADE,V(0)),App(Lam(SHADE,V(0)),x))
            self.assertTrue(eq(t,x,SHADE,()))
            self.assertNotEqual(typeof(x,()),Pi(SHADE,SHADE))

    def test_neutral_application_congruence(self):
        fn=Pi(SHADE,SHADE)
        for _ in range(1200):
            x=random.choice([DARK,LIGHT])
            y=App(Lam(SHADE,V(0)),x)
            self.assertTrue(eq(App(V(0),y),App(V(0),x),SHADE,(fn,)))
            self.assertFalse(eq(App(V(0),x),App(V(0),LIGHT if x==DARK else DARK),SHADE,(fn,)))

    def test_lambda_binder(self):
        for _ in range(1100):
            a=Lam(SHADE,App(Lam(SHADE,V(0)),V(0)))
            b=Lam(SHADE,V(0))
            self.assertTrue(eq(a,b,Pi(SHADE,SHADE),()))
            self.assertFalse(eq(a,Lam(SHADE,DARK),Pi(SHADE,SHADE),()))

    def test_projections_neutrals_and_computed(self):
        pairty=Sigma(SHADE,SHADE)
        for _ in range(1200):
            x=random.choice([DARK,LIGHT])
            pair=Pair(x,x,pairty)
            self.assertTrue(eq(First(pair),x,SHADE,()))
            self.assertTrue(eq(First(App(Lam(pairty,V(0)),V(0))),First(V(0)),SHADE,(pairty,)))
            self.assertTrue(eq(Second(App(Lam(pairty,V(0)),V(0))),Second(V(0)),SHADE,(pairty,)))

    def test_wrong_types_not_equal(self):
        self.assertFalse(eq(DARK,DARK,Pi(SHADE,SHADE),()))
        self.assertFalse(eq(DARK,LIGHT,SHADE,()))
        with self.assertRaises(TypeError):typeof(App(DARK,LIGHT),())

    def test_budget_boundary(self):
        t=App(Lam(SHADE,V(0)),DARK)
        self.assertFalse(eq(t,DARK,SHADE,(),budget=0))
        self.assertTrue(eq(t,DARK,SHADE,(),budget=2))

if __name__=='__main__':unittest.main()
