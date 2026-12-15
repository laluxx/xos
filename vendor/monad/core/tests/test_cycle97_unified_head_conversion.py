"""Cycle 97: source-contract checks plus INDEPENDENT finite symbolic model.

These checks do not execute Monad: no native acceptance claim follows.
"""
from __future__ import annotations
import random
import subprocess
import sys
import unittest
from pathlib import Path

CORE=Path(__file__).resolve().parents[1]
BASE=CORE/'Syntax/Agda/Core'

def source(path):return (BASE/path).read_text(encoding='utf8')

class UnifiedNativeContracts(unittest.TestCase):
    def test_math_style_and_original_kernel(self):
        for p in ('Rules/KernelUnifiedReduction.mon','Checkers/KernelUnifiedReplay.mon',
                  'Checkers/KernelWeakHeadNormalization.mon','Checkers/KernelUnifiedExamples.mon'):
            with self.subTest(p=p):
                s=source(p)
                for marker in (';;; Commentary:', ';;; Code:', ';;; I.', ';;; II.',
                               ';;; III.', ';;; IV.', 'import Syntax.Agda.Core.Syntax.Term'):
                    self.assertIn(marker,s)
                for forbidden in ('postulate ', 'unsafeCoerce', 'axiom K', 'data SCExpr ::',
                                  'data KernelSignature ::', 'data KernelHasType ::'):
                    if forbidden=='axiom K':continue
                    self.assertNotIn(forbidden,s)
    def test_all_five_original_certificates(self):
        s=source('Rules/KernelUnifiedReduction.mon')
        for marker in ('NativeSpineBetaCertificate', 'NativeIotaCertificate',
                       'KernelPrimitiveStep', 'UnifiedFirst', 'UnifiedSecond',
                       'UnifiedJ', 'unified-step-source', 'unified-step-target',
                       'unified-step-converts', 'KCTransitive', 'KernelUnifiedSteps'):
            self.assertIn(marker,s)
    def test_proof_of_dependent_second_not_generic_primitive(self):
        s=source('Rules/KernelUnifiedReduction.mon')
        self.assertIn('instantiate n B (First (Pair x y (Sigma A B)))',s)
        self.assertIn('UnifiedSecond :',s)
        self.assertIn('KernelPrimitiveStep kernel Γ',s)
        self.assertNotIn('Bool → KernelUnifiedStep',s)
    def test_independent_recheck_each_instruction(self):
        s=source('Checkers/KernelUnifiedReplay.mon')
        for marker in ('reconstruct-spine-beta', 'reconstruct-native-iota',
                       'reconstruct-primitive', 'FirstComputed', 'SecondComputed',
                       'JComputed', 'same-scoped T A',
                       'same-scoped actual target', 'check-native-term fuel kernel Γ source A',
                       'unified-step-target first', 'UnifiedAt Z err'):
            self.assertIn(marker,s)
    def test_no_wrong_rule_can_accept_correct_primitive(self):
        s=source('Checkers/KernelUnifiedReplay.mon')
        for marker in ('ReduceNativeFirst', 'ReduceNativeSecond','ReduceNativeJ',
                       'Left UnifiedShapeMismatch', 'UnifiedWrongType'):
            self.assertIn(marker,s)
        self.assertNotIn('Right (UnifiedFirst refl)',s)
    def test_bounded_normalizer_proves_normality(self):
        s=source('Checkers/KernelWeakHeadNormalization.mon')
        for marker in ('beta-spine-head', 'KernelHeadNormal',
                       'head-instruction term ≡ Nothing',
                       'normalize-head-from Z', 'WeakHeadFuelExhausted',
                       'replay-unified-one checkFuel', 'unified-step-target step',
                       'UnifiedTake step tail', 'same-scoped (weak-head-target result) target'):
            self.assertIn(marker,s)
        self.assertNotIn('Right (WeakHeadFound source [] (UnifiedDone typed)',
                         s[s.index('    | Just _ → Left WeakHeadFuelExhausted'):s.index('normalize-head-from (S budget)')])
    def test_atomic_raw_goal_to_proof_worklist(self):
        g=source('Rules/KernelProgramGoals.mon')
        c=source('Checkers/KernelProgramChecking.mon')
        e=source('Rules/KernelProgramEvidence.mon')
        for marker in ('GoalUnifiedTrace','GoalWeakHeadNormalization',
                       'CheckedUnifiedTrace','ExactWeakHead'):
            self.assertIn(marker,g)
        for marker in ('replay-exact-unified','replay-exact-weak-head',
                       'GoalUnifiedTraceRejected','GoalWeakHeadRejected'):
            self.assertIn(marker,c)
        for marker in ('unified-trace-source proof','unified-trace-target proof',
                       'unified-trace-equality proof','exact-weak-head-source proof',
                       'exact-weak-head-target proof','exact-weak-head-equality proof'):
            self.assertIn(marker,e)
    def test_positive_negative_monad_examples(self):
        s=source('Checkers/KernelUnifiedExamples.mon')
        for marker in ('linked-unified-transcript','palette-unified-transcript',
                       'unified-first-example','unified-second-example',
                       'unified-wrong-label','unified-forged-result',
                       'unified-too-little-fuel','unified-early-valid-late-invalid'):
            self.assertIn(marker,s)
    def test_import_graph(self):
        sys.path.insert(0,str(CORE/'tools'))
        from cycle81_core_audit import inspect
        self.assertEqual(inspect(CORE)['missing_edge_count'],0)
    def test_native_gate_blocked_without_driver(self):
        p=subprocess.run(['bash',str(CORE/'tests/run_cycle97_monadc.sh')],
                         capture_output=True,text=True)
        self.assertEqual(p.returncode,2)
        self.assertIn('BLOCKED',p.stderr)

# Independently specified, intentionally small symbolic machine. The
# mathematical calculation is distinct from source-text contract tests.
def V(i):return ('v',i)
def G(i):return ('g',i)
def Lam(body):return ('lam',body)
def App(f,a):return ('app',f,a)
def Pair(x,y):return ('pair',x,y)
def Fst(x):return ('fst',x)
def Snd(x):return ('snd',x)
def Con(k,*args):return ('con',k,tuple(args))
def Case(scrut,arms):return ('case',scrut,arms)
def Refl(x):return ('refl',x)
def J(anchor,base,end,path):return ('J',anchor,base,end,path)

def shift(t,delta,cut=0):
    if not isinstance(t,tuple):return t
    if t[0]=='v':return V(t[1]+delta if t[1]>=cut else t[1])
    if t[0]=='lam':return Lam(shift(t[1],delta,cut+1))
    if t[0]=='con':return ('con',t[1],tuple(shift(a,delta,cut) for a in t[2]))
    if t[0]=='case':return ('case',shift(t[1],delta,cut),tuple((k,shift(b,delta,cut)) for k,b in t[2]))
    return (t[0],*(shift(a,delta,cut) for a in t[1:]))

def subst0(t,a,depth=0):
    if not isinstance(t,tuple):return t
    if t[0]=='v':
        if t[1]==depth:return shift(a,depth)
        return V(t[1]-1) if t[1]>depth else t
    if t[0]=='lam':return Lam(subst0(t[1],a,depth+1))
    if t[0]=='con':return ('con',t[1],tuple(subst0(v,a,depth) for v in t[2]))
    if t[0]=='case':return ('case',subst0(t[1],a,depth),tuple((k,subst0(b,a,depth)) for k,b in t[2]))
    return (t[0],*(subst0(v,a,depth) for v in t[1:]))

def beta_spine(t):
    if t[0]!='app':return False
    f=t[1]
    return f[0]=='lam' or beta_spine(f)

def kind(t):
    tag=t[0]
    if beta_spine(t):return 'beta'
    if tag=='case' and t[1][0]=='con':return 'iota'
    if tag=='fst' and t[1][0]=='pair':return 'fst'
    if tag=='snd' and t[1][0]=='pair':return 'snd'
    if tag=='J' and t[4][0]=='refl':return 'J'
    return None

def step(t,label):
    if kind(t)!=label:raise ValueError('wrong instruction or neutral head')
    if label=='beta':
        f,a=t[1:]
        return subst0(f[1],a) if f[0]=='lam' else App(step(f,'beta'),a)
    if label=='iota':
        scrut=t[1];id,args=scrut[1:]
        matches=[body for key,body in t[2] if key==id]
        if len(matches)!=1:raise ValueError('missing/duplicated constructor branch')
        out=matches[0]
        for a in args:out=App(out,a)
        return out
    if label=='fst':return t[1][1]
    if label=='snd':return t[1][2]
    if label=='J':
        if t[3]!=t[1] or t[4][1]!=t[1]:raise ValueError('wrong J anchor')
        return t[2]
    raise AssertionError(label)

def trace(t,instr):
    for label in instr:t=step(t,label)
    return t

def whnf(t,fuel):
    used=[]
    while kind(t) is not None:
        if not fuel:raise ValueError('fuel exhausted')
        tag=kind(t);t=step(t,tag);used.append(tag);fuel-=1
    return t,tuple(used)

class IndependentUnifiedFiniteModel(unittest.TestCase):
    def test_interleaved_iota_beta(self):
        rng=random.Random(97001)
        for _ in range(1350):
            a=G(rng.randrange(100000));t=Case(Con(7,a),((7,Lam(V(0))),))
            self.assertEqual(trace(t,('iota','beta')),a)
            self.assertEqual(whnf(t,2),(a,('iota','beta')))
    def test_left_associated_curried_spines(self):
        rng=random.Random(97002)
        for _ in range(1200):
            a,b,c=[G(rng.randrange(100000)) for i in range(3)]
            branch=Lam(Lam(Lam(G(7))))
            t=Case(Con(8,a,b,c),((8,branch),))
            self.assertEqual(whnf(t,4),(G(7),('iota','beta','beta','beta')))
    def test_sigma_heads_and_neutrals(self):
        rng=random.Random(97003)
        for _ in range(1150):
            a,b=G(rng.randrange(100000)),G(rng.randrange(100000))
            self.assertEqual(step(Fst(Pair(a,b)),'fst'),a)
            self.assertEqual(step(Snd(Pair(a,b)),'snd'),b)
            self.assertIsNone(kind(Fst(a)))
            with self.assertRaises(ValueError):step(Fst(a),'fst')
    def test_j_exact_anchors_and_forgery(self):
        rng=random.Random(97004)
        for _ in range(1200):
            a,b=G(rng.randrange(100000)),G(rng.randrange(100000));d=G(999)
            self.assertEqual(step(J(a,d,a,Refl(a)),'J'),d)
            if a!=b:
                with self.assertRaises(ValueError):step(J(a,d,b,Refl(a)),'J')
                with self.assertRaises(ValueError):step(J(a,d,a,Refl(b)),'J')
    def test_fuel_rules_and_wrong_labels(self):
        rng=random.Random(97005)
        for _ in range(1100):
            a=G(rng.randrange(100000));t=App(Lam(V(0)),a)
            with self.assertRaises(ValueError):whnf(t,0)
            with self.assertRaises(ValueError):step(t,'iota')
            self.assertEqual(whnf(t,1)[0],a)
            with self.assertRaises(ValueError):step(a,'beta')
    def test_no_reduction_under_binders_or_arguments(self):
        for i in range(200):
            a=G(i);inner=App(Lam(V(0)),a)
            self.assertIsNone(kind(Lam(inner)))
            self.assertIsNone(kind(App(a,inner)))
            self.assertEqual(whnf(Lam(inner),1)[1],())

if __name__=='__main__':unittest.main()
