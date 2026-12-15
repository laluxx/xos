"""Cycle 102: source contracts and a separately implemented finite model.

These tests do NOT compile Monad source, mechanically prove substitution
preservation, or establish production compiler self-hosting.
"""
from __future__ import annotations
import random
import re
import unittest
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / 'Syntax/Agda/Core'
FILES = (
    'Rules/KernelTelescopeAlignment.mon',
    'Checkers/KernelTelescopeAlignmentChecking.mon',
    'Checkers/KernelTelescopeProgram.mon',
    'Checkers/KernelTelescopeExamples.mon',
    'Rules/KernelTelescopeInstantiation.mon',
    'Checkers/KernelTelescopeInstantiationChecking.mon',
    'Checkers/KernelTelescopeInstantiationProgram.mon',
    'Checkers/KernelTelescopeInstantiationExamples.mon',
)


def read(relative):
    return (BASE/relative).read_text('utf-8')


class SourceContractTests(unittest.TestCase):
    def test_all_eight_modules_are_meaningful(self):
        for name in FILES:
            code = read(name)
            self.assertGreaterEqual(len(code.splitlines()), 145, name)
            self.assertIn(';;; Commentary:', code)
            self.assertIn(';;; Code:', code)
            self.assertIn(';;; I.', code)
            self.assertIn(';;; V.', code)
            for forbidden in ('postulate ', 'unsafeCoerce', 'admitProof',
                              'data SCExpr ::', 'data KernelConverts ::',
                              'data KernelHasType ::', 'data KernelSignature ::'):
                self.assertNotIn(forbidden, code, name)

    def test_local_imports_are_resolved(self):
        for name in FILES:
            for imported in re.findall(r'^import ([\w.]+)', read(name), re.M):
                relative = imported.replace('.', '/')+'.mon'
                self.assertTrue(any((ROOT/p/relative).is_file() for p in ('','prelude')),
                                f'{name} imports missing {imported}')

    def test_telescope_is_intrinsically_scoped_not_flat(self):
        code=read(FILES[0])
        self.assertIn('data KernelRawTelescope :: Nat → Nat → Set',code)
        self.assertIn('KernelRawTelescope n m →',code)
        self.assertIn('(A D : Term m)',code)
        self.assertIn('KernelRawTelescope n (S m)',code)
        self.assertNotIn('List (Term n)',code)

    def test_alignment_checks_two_domains_and_two_contexts(self):
        code=read(FILES[1])
        for x in ('(raw-left-context Γ prefix) A D',
                  '(raw-right-context Γ prefix) A D',
                  '(Extend (raw-left-context Γ prefix) A)',
                  '(Extend (raw-right-context Γ prefix) D)',
                  'TelescopeLeftDomainRejected','TelescopeRightDomainRejected',
                  'TelescopeLeftContextRejected','TelescopeRightContextRejected'):
            self.assertIn(x,code)

    def test_terminal_comparison_does_not_conflate_contexts(self):
        code=read(FILES[0]); check=read(FILES[1])
        self.assertIn('KernelConverts kernel (raw-left-context Γ raw) B C',code)
        self.assertIn('KernelConverts kernel (raw-right-context Γ raw) B C',code)
        self.assertIn('kernel (raw-left-context Γ raw) B C (U level)',check)
        self.assertIn('kernel (raw-right-context Γ raw) B C (U level)',check)

    def test_instantiation_uses_real_simultaneous_substitution(self):
        code=read(FILES[4])
        for x in ('import Syntax.Agda.Core.Syntax.Substitute',
                  'CMConsSubstitution x (left-environment-sub prefix)',
                  'CMConsSubstitution y (right-environment-sub prefix)',
                  'reindex (left-environment-sub values) A',
                  'reindex (right-environment-sub values) D',
                  'CheckedKernelDefinition kernel Γ'):
            self.assertIn(x,code)
        self.assertNotIn('data Sub ::',code)

    def test_each_argument_checked_at_its_dependent_type(self):
        code=read(FILES[5])
        for x in ('check-environment-with fuel kernel Γ validΓ prefix previous accepted',
                  'check-native fuel kernel Γ validΓ x',
                  'check-native fuel kernel Γ validΓ y',
                  'reindex (left-environment-sub previous) A',
                  'reindex (right-environment-sub previous) D',
                  'Right (EnvironmentStep verified aligned left right)'):
            self.assertIn(x,code)

    def test_atomic_replay_checks_all_parts(self):
        for name in (FILES[2], FILES[6]):
            code=read(name)
            for x in ('certify checkFuel Σ',
                      'admit-kernel-batch checkFuel (start-kernel certified) requests',
                      'check-native-context checkFuel kernel Γ',
                      'check-telescope-alignment comparisonFuel headBudget',
                      'Committed'):
                self.assertIn(x,code)
        self.assertIn('check-environment-with checkFuel kernel Γ validΓ',read(FILES[6]))
        self.assertIn('check-instance-goals-from Z',read(FILES[6]))

    def test_adversarial_examples_include_late_failure(self):
        s=read(FILES[3]); t=read(FILES[7])
        for x in ('three-binders','nested-identity-binder','late-invalid-family',
                  'late-invalid-term','foreign-second-binder','zero-budget-report'):
            self.assertIn(x,s)
        for x in ('different-third-arguments','distinct-three-binder-application',
                  'wrong-first-application','wrong-second-application',
                  'wrong-third-application','late-bad-application'):
            self.assertIn(x,t)

    def test_native_gate_must_not_report_unverified_success(self):
        script=(ROOT/'tests/run_cycle102_monadc.sh').read_text()
        self.assertIn('BLOCKED:',script)
        self.assertIn('monadc',script)


# A finite reference calculus, implemented without reading or invoking the
# Monad source. This is a specification smoke-test, NOT theorem-prover output.
@dataclass(frozen=True)
class E:
    op: str
    args: tuple=()


def N(o,*args):return E(o,args)
def V(i):return N('var',i)
def U(i):return N('U',i)
def Id(a,x,y):return N('Id',a,x,y)
def Lam(a,b):return N('lam',a,b)
def App(f,x):return N('app',f,x)
def Refl(a,x):return N('refl',a,x)
SHADE=N('type','Shade'); INK=N('type','Ink')
DARK=N('atom','Shade','dark'); LIGHT=N('atom','Shade','light')

class Bad(Exception): pass


def shift(e,d=1,cut=0):
    if e.op=='var':
        i=e.args[0]
        return V(i+d) if i>=cut else e
    if e.op=='lam':return Lam(shift(e.args[0],d,cut),shift(e.args[1],d,cut+1))
    if e.op in ('app','Id','refl'):
        return E(e.op,tuple(shift(x,d,cut) for x in e.args))
    return e


def subst_one(e,r,depth=0):
    if e.op=='var':
        i=e.args[0]
        return shift(r,depth) if i==depth else V(i-1) if i>depth else e
    if e.op=='lam':return Lam(subst_one(e.args[0],r,depth),subst_one(e.args[1],r,depth+1))
    if e.op in ('app','Id','refl'):
        return E(e.op,tuple(subst_one(x,r,depth) for x in e.args))
    return e


def norm(e,fuel=16):
    if e.op=='app':
        f=norm(e.args[0],fuel);x=norm(e.args[1],fuel)
        if f.op=='lam':
            if not fuel: raise Bad('beta fuel')
            return norm(subst_one(f.args[1],x),fuel-1)
        return App(f,x)
    if e.op in ('Id','refl'):
        return E(e.op,tuple(norm(x,fuel) for x in e.args))
    return e


def eq(a,b,fuel=16):return norm(a,fuel)==norm(b,fuel)


def infer(e,ctx=(),fuel=16):
    e=norm(e,fuel)
    if e.op=='U':return U(e.args[0]+1)
    if e.op=='type':
        if e.args[0] not in ('Shade','Ink'):raise Bad('unknown family')
        return U(0)
    if e.op=='atom':
        if e.args[0]!='Shade' or e.args[1] not in ('dark','light'):raise Bad('unknown constructor')
        return SHADE
    if e.op=='var':
        i=e.args[0]
        if i>=len(ctx):raise Bad('unbound variable')
        return shift(ctx[i],i+1)
    if e.op=='Id':
        A,x,y=e.args
        if infer(A,ctx,fuel).op!='U':raise Bad('Id carrier not a type')
        if not eq(infer(x,ctx,fuel),A,fuel):raise Bad('Id left endpoint')
        if not eq(infer(y,ctx,fuel),A,fuel):raise Bad('Id right endpoint')
        return U(0)
    if e.op=='refl':
        A,x=e.args
        if not eq(infer(x,ctx,fuel),A,fuel):raise Bad('ill-typed refl')
        return Id(A,x,x)
    if e.op=='lam':
        A,b=e.args
        if infer(A,ctx,fuel).op!='U':raise Bad('bad lambda binder')
        return N('pi',A,infer(b,(A,)+ctx,fuel))
    if e.op=='app':
        f,x=e.args
        F=infer(f,ctx,fuel)
        if F.op!='pi' or not eq(infer(x,ctx,fuel),F.args[0],fuel):
            raise Bad('bad application')
        return subst_one(F.args[1],x)
    raise Bad('unsupported term')


def sort(e,ctx,fuel):
    s=infer(e,ctx,fuel)
    if s.op!='U':raise Bad('not a type')
    return s


def align(binders,fuel=16):
    l=r=()
    for j,(A,D) in enumerate(binders):
        for ctx in (l,r):
            LA=sort(A,ctx,fuel);RD=sort(D,ctx,fuel)
            if not eq(LA,RD,fuel) or not eq(A,D,fuel):raise Bad(f'binder {j}')
        l=(A,)+l;r=(D,)+r
    return (l,r)


def simultaneous(e,values,depth=0):
    if e.op=='var':
        i=e.args[0]-depth
        if i<0:return e
        if i>=len(values):raise Bad('environment arity')
        return shift(values[-1-i],depth)
    if e.op=='lam':return Lam(simultaneous(e.args[0],values,depth),
                              simultaneous(e.args[1],values,depth+1))
    if e.op in ('app','Id','refl'):
        return E(e.op,tuple(simultaneous(x,values,depth) for x in e.args))
    return e


def apply(binders,left,right,fuel=16):
    align(binders,fuel)
    if len(binders)!=len(left) or len(binders)!=len(right):raise Bad('arity')
    lv=[];rv=[]
    for j,((A,D),x,y) in enumerate(zip(binders,left,right)):
        for term,expected in ((x,simultaneous(A,lv)),(y,simultaneous(D,rv))):
            if not eq(infer(term,(),fuel),expected,fuel):raise Bad(f'argument {j}')
        lv.append(x);rv.append(y)
    return lv,rv


def compare_terminal(binders,left,right,T,t,u,fuel=16):
    lv,rv=apply(binders,left,right,fuel)
    TL=simultaneous(T,lv);TR=simultaneous(T,rv)
    if not eq(sort(TL,(),fuel),sort(TR,(),fuel),fuel) or not eq(TL,TR,fuel):
        raise Bad('terminal type mismatch')
    l=simultaneous(t,lv);r=simultaneous(u,rv)
    if not eq(infer(l,(),fuel),TL,fuel) or not eq(infer(r,(),fuel),TL,fuel):
        raise Bad('terminal not typed at common type')
    if not eq(l,r,fuel):raise Bad('terminal not convertible')
    return (l,r)


def example():
    def beta(x):return App(Lam(U(0),V(0)),x)
    I=Id(SHADE,V(0),V(0))
    J=Id(Id(SHADE,V(1),V(1)),V(0),V(0))
    return [(beta(SHADE),SHADE),(beta(I),I),(beta(J),J)]


def values(v):
    p=Refl(SHADE,v)
    q=Refl(Id(SHADE,v,v),p)
    return [v,p,q]


class FiniteSemantics(unittest.TestCase):
    def test_three_dependent_binders_are_well_scoped(self):
        left,right=align(example())
        self.assertEqual(len(left),3)
        self.assertEqual(sort(right[2],right[1:],16),U(0))

    def test_three_step_instantiation_and_terminal_equality(self):
        for _ in range(400):
            a=values(DARK)
            self.assertEqual(compare_terminal(example(),a,a,SHADE,V(2),V(2)),(DARK,DARK))

    def test_two_distinct_typed_environments_do_not_equate_values(self):
        for _ in range(400):
            with self.assertRaises(Bad):
                compare_terminal(example(),values(DARK),values(LIGHT),SHADE,V(2),V(2))

    def test_wrong_proof_at_each_position_rejected(self):
        good=values(DARK)
        for j,wrong in enumerate((U(0),DARK,DARK)):
            corrupt=list(good);corrupt[j]=wrong
            with self.assertRaises(Bad,msg=f'argument {j}'):
                apply(example(),corrupt,good)

    def test_terminal_bad_type_rejected(self):
        with self.assertRaises(Bad):
            compare_terminal(example(),values(DARK),values(DARK),SHADE,U(0),V(2))

    def test_domain_mismatch_and_exhausted_fuel(self):
        with self.assertRaises(Bad):align([(SHADE,INK)])
        with self.assertRaises(Bad):align(example(),fuel=0)

    def test_randomized_constructor_comparison(self):
        rng=random.Random(102)
        for _ in range(1100):
            l=rng.choice((DARK,LIGHT));r=rng.choice((DARK,LIGHT))
            if l==r:
                self.assertEqual(compare_terminal(example(),values(l),values(r),SHADE,V(2),V(2)),(l,r))
            else:
                with self.assertRaises(Bad):
                    compare_terminal(example(),values(l),values(r),SHADE,V(2),V(2))


if __name__=='__main__':unittest.main()
