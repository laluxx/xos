"""Cycle 100: source contracts and independently implemented finite semantics.

These tests do not execute .mon files or prove a theorem in Agda/Monad.
"""
from __future__ import annotations
import random
import subprocess
import unittest
import sys
from pathlib import Path

CORE = Path(__file__).resolve().parents[1]
SRC = CORE / 'Syntax/Agda/Core'

def mon(name):
    return (SRC/name).read_text(encoding='utf8')

class MonadFibreSourceContracts(unittest.TestCase):
    def test_one_canonical_kernel_and_scoped_grammar(self):
        for name in ('Rules/KernelCaseTyping.mon',
                     'Rules/KernelDefinitionalEquality.mon',
                     'Checkers/KernelFibreTransportChecking.mon',
                     'Checkers/KernelDefinitionalChecking.mon',
                     'Checkers/KernelFibreTransportExamples.mon'):
            s=mon(name)
            self.assertIn(';;; Commentary:',s)
            self.assertIn(';;; I.',s)
            for forbidden in ('unsafeCoerce','postulate ', 'data SCExpr ::', 'data KernelSignature ::'):
                self.assertNotIn(forbidden,s)

    def test_kernel_requires_original_pair_typings(self):
        s=mon('Rules/KernelCaseTyping.mon')
        at=s.index('    KCPairTransportedFirst :')
        end=s.index('    | A fixed identity carrier',at)
        section=s[at:end]
        for term in ('KernelConverts kernel Γ x y',
                     'KernelConverts kernel Γ (instantiate n B x) (instantiate n B y)',
                     'KernelConverts kernel Γ b c',
                     '(Pair x b (Sigma A B))', '(Pair y c (Sigma A B))',
                     'KernelHasType kernel Γ'):
            self.assertIn(term,section)

    def test_bridge_retains_formation_endpoints_and_second_field(self):
        s=mon('Rules/KernelDefinitionalEquality.mon')
        at=s.index('data KernelFibreBridge ::')
        end=s.index(';;; II.',at)
        fragment=s[at:end]
        for expected in ('KernelHasType kernel (Extend Γ A) B (U ℓ)',
                         'KernelHasType kernel Γ x A',
                         'KernelHasType kernel Γ y A',
                         'KernelConverts kernel Γ x y',
                         'KernelHasType kernel Γ b (instantiate n B x)',
                         'KernelHasType kernel Γ c (instantiate n B y)',
                         'KernelHasType kernel Γ c (instantiate n B x)'):
            self.assertIn(expected,fragment)

    def test_no_proof_reflection_or_silent_type_cast(self):
        s=mon('Checkers/KernelFibreTransportChecking.mon')
        self.assertIn('KCFibreInstantiation B formed-B',s)
        self.assertIn('KKernelConversion typed-c formed-left',s)
        self.assertIn('(KCSymmetric converted)',s)
        self.assertIn('(KernelContextExtend valid formed)',s)
        self.assertNotIn('KOld (',s)
        self.assertNotIn('IdElim',s)

    def test_comparison_recursive_order(self):
        s=mon('Checkers/KernelDefinitionalChecking.mon')
        a=s.index('  ;;; VII. Dependent pair comparison')
        b=s.index('  ;;; VIII. Identity endpoints',a)
        section=s[a:b]
        self.assertIn('same-scoped x y',section)
        self.assertIn('KDPairFixedFirst A F x second',section)
        self.assertIn('KDPairTransportedFirst A F',section)
        self.assertLess(section.index('compare-native-from fuel budget checkFuel\n                                          kernel Γ valid x y A'),
                        section.index('check-fibre-bridge checkFuel'))
        self.assertLess(section.index('check-fibre-bridge checkFuel'),
                        section.index('KDPairTransportedFirst A F'))
        self.assertIn('(fibre-bridge-right-in-left bridge)',section)

    def test_total_certificate_projections(self):
        s=mon('Rules/KernelDefinitionalEquality.mon')
        for marker in ('definitional-converts (KDPairTransportedFirst',
                       'definitional-source (KDPairTransportedFirst',
                       'definitional-target (KDPairTransportedFirst',
                       '(fibre-bridge-first-conversion bridge)',
                       '(fibre-bridge-type-conversion bridge)'):
            self.assertIn(marker,s)

    def test_examples_cover_atomic_valid_invalid(self):
        s=mon('Checkers/KernelFibreTransportExamples.mon')
        for term in ('fibre-transport-program', 'constant-fibre-program',
                     'nested-fibre-program', 'fibre-disjoint-first',
                     'fibre-invalid-target', 'fibre-invalid-annotation',
                     'fibre-no-fuel', 'fibre-late-rejection',
                     'GoalDefinitionalEquality', 'inspect-kernel-work',
                     'replay-program-report'):
            self.assertIn(term,s)

    def test_old_negative_example_stays_negative_for_valid_reason(self):
        s=mon('Checkers/KernelDependentCongruenceExamples.mon')
        self.assertIn('(Pair light dark shade-sigma) pair-canonical-second',s)

    def test_no_dangling_imports(self):
        sys.path.insert(0,str(CORE/'tools'))
        from cycle81_core_audit import inspect
        self.assertEqual(inspect(CORE)['missing_edge_count'],0)

    def test_native_gate_fails_closed(self):
        p=subprocess.run(['bash',str(CORE/'tests/run_cycle100_monadc.sh')],
                         capture_output=True,text=True)
        self.assertEqual(p.returncode,2)
        self.assertIn('BLOCKED',p.stderr)

# Independent, fully deterministic bounded finite model (NOT Monad execution).
# Each first field is a Shade value possibly wrapped in typed identity β-redexes.
SHADE=('Shade',)
DARK=('dark',)
LIGHT=('light',)

def V(i):return ('V',i)
def Lam(t,b):return ('Lam',t,b)
def App(f,a):return ('App',f,a)
def Sigma(a,b):return ('Sigma',a,b)
def Id(a,x,y):return ('Id',a,x,y)
def Refl(a,x):return ('Refl',a,x)
def Pair(a,b,t):return ('Pair',a,b,t)

def sub(t,v,k=0):
    tag=t[0]
    if tag=='V':
        return v if t[1]==k else V(t[1]-1) if t[1]>k else t
    if tag in ('Lam','Sigma'):
        return (tag,sub(t[1],v,k),sub(t[2],v,k+1))
    if tag in ('App','Id','Refl','Pair'):
        return (tag,*[sub(c,v,k) for c in t[1:]])
    return t

def normalize(t,fuel=30):
    if fuel<=0:raise TimeoutError('fuel')
    tag=t[0]
    if tag in ('Lam','Sigma'):
        return (tag,normalize(t[1],fuel-1),normalize(t[2],fuel-1))
    if tag=='App':
        f=normalize(t[1],fuel-1)
        a=normalize(t[2],fuel-1)
        return normalize(sub(f[2],a),fuel-1) if f[0]=='Lam' else App(f,a)
    if tag in ('Id','Refl','Pair'):
        return (tag,*[normalize(c,fuel-1) for c in t[1:]])
    return t

def typecheck(t,ctx=()):
    tag=t[0]
    if tag=='Shade':return ('U',0)
    if tag in ('dark','light'):return SHADE
    if tag=='V':return ctx[t[1]]
    if tag=='Lam':return ('Pi',t[1],typecheck(t[2],(t[1],)+ctx))
    if tag=='App':
        tf=typecheck(t[1],ctx)
        if tf[0]!='Pi' or normalize(typecheck(t[2],ctx))!=normalize(tf[1]):
            raise TypeError('domain')
        return sub(tf[2],t[2])
    if tag=='Id':
        carrier,x,y=t[1:]
        if typecheck(x,ctx)!=carrier or typecheck(y,ctx)!=carrier:
            raise TypeError('identity endpoints')
        return ('U',0)
    if tag=='Refl':
        a,x=t[1:]
        if typecheck(x,ctx)!=a:raise TypeError('bad refl')
        return Id(a,x,x)
    if tag=='Sigma':
        if typecheck(t[1],ctx)[0]!='U' or typecheck(t[2],(t[1],)+ctx)[0]!='U':
            raise TypeError('bad sigma')
        return ('U',0)
    if tag=='Pair':
        x,b,sigma=t[1:]
        if sigma[0]!='Sigma':raise TypeError('pair requires sigma')
        if normalize(typecheck(x,ctx))!=normalize(sigma[1]):
            raise TypeError('first field')
        if normalize(typecheck(b,ctx))!=normalize(sub(sigma[2],x)):
            raise TypeError('dependent second field')
        return sigma
    raise TypeError(tag)

def compare_pairs(left,right,expected,fuel=30):
    try:
        if fuel<=0:return False
        if typecheck(left)!=expected or typecheck(right)!=expected:return False
        if left[0]!='Pair' or right[0]!='Pair':return False
        x,b,t=left[1:];y,c,u=right[1:]
        if t!=u or t!=expected:return False
        if normalize(x,fuel)!=normalize(y,fuel):return False
        bx,by=sub(t[2],x),sub(t[2],y)
        if normalize(bx,fuel)!=normalize(by,fuel):return False
        if normalize(typecheck(b),fuel)!=normalize(bx,fuel):return False
        if normalize(typecheck(c),fuel)!=normalize(by,fuel):return False
        return normalize(b,fuel)==normalize(c,fuel)
    except (TimeoutError,IndexError,TypeError):
        return False

class IndependentFibreModel(unittest.TestCase):
    def test_dependent_positive(self):
        sigma=Sigma(SHADE,Id(SHADE,V(0),V(0)))
        random.seed(100100)
        for _ in range(1500):
            v=random.choice((DARK,LIGHT))
            x=App(Lam(SHADE,V(0)),v)
            b=Refl(SHADE,x);c=Refl(SHADE,v)
            self.assertTrue(compare_pairs(Pair(x,b,sigma),Pair(v,c,sigma),sigma))

    def test_multiple_beta_steps(self):
        sigma=Sigma(SHADE,Id(SHADE,V(0),V(0)))
        random.seed(100101)
        for _ in range(800):
            v=random.choice((DARK,LIGHT))
            x=App(Lam(SHADE,V(0)),App(Lam(SHADE,V(0)),v))
            self.assertTrue(compare_pairs(Pair(x,Refl(SHADE,x),sigma),
                                          Pair(v,Refl(SHADE,v),sigma),sigma))

    def test_unrelated_first_is_never_equal(self):
        sigma=Sigma(SHADE,Id(SHADE,V(0),V(0)))
        random.seed(100102)
        for _ in range(1000):
            v=random.choice((DARK,LIGHT))
            w=LIGHT if v==DARK else DARK
            self.assertFalse(compare_pairs(Pair(v,Refl(SHADE,v),sigma),
                                           Pair(w,Refl(SHADE,w),sigma),sigma))

    def test_false_second_proof_is_never_retyped(self):
        sigma=Sigma(SHADE,Id(SHADE,V(0),V(0)))
        for _ in range(600):
            x=App(Lam(SHADE,V(0)),DARK)
            self.assertFalse(compare_pairs(Pair(x,Refl(SHADE,x),sigma),
                                           Pair(DARK,Refl(SHADE,LIGHT),sigma),sigma))

    def test_constant_fibre_comparison(self):
        sigma=Sigma(SHADE,SHADE)
        random.seed(100103)
        for _ in range(900):
            v=random.choice((DARK,LIGHT))
            x=App(Lam(SHADE,V(0)),v)
            self.assertTrue(compare_pairs(Pair(x,v,sigma),Pair(v,v,sigma),sigma))
            w=LIGHT if v==DARK else DARK
            self.assertFalse(compare_pairs(Pair(x,v,sigma),Pair(v,w,sigma),sigma))

    def test_rejection_on_fuel_or_annotation(self):
        sigma=Sigma(SHADE,Id(SHADE,V(0),V(0)))
        x=App(Lam(SHADE,V(0)),DARK)
        left=Pair(x,Refl(SHADE,x),sigma)
        right=Pair(DARK,Refl(SHADE,DARK),sigma)
        for _ in range(300):
            self.assertFalse(compare_pairs(left,right,sigma,0))
            self.assertFalse(compare_pairs(left,right,Sigma(SHADE,SHADE)))

if __name__=='__main__': unittest.main()
