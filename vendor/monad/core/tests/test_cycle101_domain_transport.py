"""Cycle 101: source-contract tests and a deliberately independent finite model.

Passing these tests does NOT establish monadc acceptance or mechanically
verified subject reduction. They check the source's safety structure and the
expected mathematical behavior of a small, explicit reference fragment.
"""
from __future__ import annotations
import random
import re
import unittest
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CORE = ROOT / 'Syntax/Agda/Core'


def source(relative):
    return (CORE / relative).read_text(encoding='utf8')


class SourceContract(unittest.TestCase):
    FILES = (
        'Rules/KernelDomainTransport.mon',
        'Checkers/KernelDomainTransportChecking.mon',
        'Checkers/KernelBinderProgram.mon',
        'Checkers/KernelDomainTransportExamples.mon',
    )

    def test_architecture_reuses_unique_kernel(self):
        for name in self.FILES:
            body = source(name)
            self.assertIn('import Syntax.Agda.Core.Syntax.Term', body)
            self.assertIn(';;; Commentary:', body)
            self.assertIn(';;; Code:', body)
            self.assertIn(';;; I.', body)
            self.assertIn(';;; IV.', body)
            for forbidden in ('postulate ', 'unsafeCoerce', 'admitProof',
                              'data SCExpr ::', 'data KernelConverts ::',
                              'data KernelHasType ::', 'data KernelSignature ::'):
                self.assertNotIn(forbidden, body)

    def test_certificates_are_not_boolean_admissions(self):
        rule = source(self.FILES[0])
        for key in ('CheckedKernelDefinition kernel Γ A D (U ℓ)',
                    'KernelHasType kernel (Extend Γ D) C (U k)',
                    'CheckedKernelDefinition kernel (Extend Γ A) B C (U k)',
                    'checked-definition-conversion proof',
                    'KPiFormation', 'KSigmaFormation',
                    'KernelPiDomainAgreement', 'KernelSigmaDomainAgreement'):
            self.assertIn(key, rule)
        self.assertNotIn('KCOrdinary ConvRefl', rule)
        self.assertNotIn('KCPiDomain', rule)
        self.assertNotIn('KCSigmaDomain', rule)

    def test_all_three_reclassifications_exist(self):
        checker = source(self.FILES[1])
        for key in ('check-kernel-definitional (S comparisonFuel)',
                    'kernel Γ A D (U ℓ)',
                    'native-sort checkFuel kernel (Extend Γ A)',
                    'kernel (Extend Γ A) B C (U k)',
                    'check-native-context checkFuel kernel (Extend Γ D)',
                    'target-context C (U k)',
                    'Right (CodomainBridge domains k'):
            self.assertIn(key, checker)
        self.assertLess(checker.index('kernel (Extend Γ A) B C (U k)'),
                        checker.index('target-context C (U k)'))

    def test_atomic_replay_rechecks_raw_signature(self):
        program = source(self.FILES[2])
        for key in ('certify checkFuel Σ',
                    'admit-kernel-batch checkFuel (start-kernel checked) requests',
                    'check-native-context checkFuel kernel Γ',
                    'check-binder-batch-from Z comparisonFuel headBudget',
                    'BinderProgramCommitted',
                    'BinderGoalsRejected', 'MoreBinderGoals head tail'):
            self.assertIn(key, program)
        self.assertIn('BinderGoalRejected index err', program)

    def test_examples_mix_positive_and_negative(self):
        s = source(self.FILES[3])
        for key in ('computed-shade-domain', 'reflexive-shade-codomain',
                    'constant-pi', 'constant-sigma', 'dependent-pi',
                    'dependent-sigma', 'foreign-domain', 'wrong-universe',
                    'invalid-binder-context', 'late-invalid',
                    'adversarial-reports'):
            self.assertIn(key, s)

    def test_imports_resolve_in_base_or_delta(self):
        # Bounded to introduced files; inherited archive is known to have
        # independent missing-import issues not fixed by this delta.
        for file in self.FILES:
            for imported in re.findall(r'^import ([\w.]+)', source(file), re.M):
                relative = imported.replace('.', '/') + '.mon'
                self.assertTrue(any((ROOT / prefix / relative).is_file() for prefix in ('', 'prelude')),
                                f'{file} -> {imported}')

    def test_native_gate_does_not_claim_success(self):
        sh = ROOT/'tests/run_cycle101_monadc.sh'
        self.assertTrue(sh.is_file())
        self.assertIn('BLOCKED:', sh.read_text())


@dataclass(frozen=True)
class T:
    tag: str
    args: tuple = ()


def app(f, x): return T('app', (f, x))
def lam(A, body): return T('lam', (A, body))
def v(i): return T('v', (i,))
def ty(i): return T('U', (i,))
def family(i): return T('family', (i,))
def ident(A, x, y): return T('id', (A, x, y))
SHADE = family('shade')
INK = family('ink')


def shift(t, delta, cutoff=0):
    if t.tag == 'v':
        i = t.args[0]
        return v(i+delta) if i>=cutoff else t
    if t.tag == 'lam':
        return lam(shift(t.args[0], delta, cutoff),
                   shift(t.args[1], delta, cutoff+1))
    if t.tag == 'app':
        return app(*(shift(a, delta, cutoff) for a in t.args))
    if t.tag == 'id':
        return ident(*(shift(a, delta, cutoff) for a in t.args))
    return t


def inst(t, replacement, depth=0):
    if t.tag == 'v':
        i = t.args[0]
        if i == depth: return shift(replacement, depth)
        return v(i-1) if i>depth else t
    if t.tag == 'lam':
        return lam(inst(t.args[0], replacement, depth),
                   inst(t.args[1], replacement, depth+1))
    if t.tag == 'app':
        return app(*(inst(a, replacement, depth) for a in t.args))
    if t.tag == 'id':
        return ident(*(inst(a, replacement, depth) for a in t.args))
    return t


class Rejected(Exception): pass


def normal(t, fuel):
    while t.tag == 'app' and t.args[0].tag == 'lam':
        if fuel == 0: raise Rejected('exhausted beta fuel')
        fuel -= 1
        t = inst(t.args[0].args[1], t.args[1])
    return t


def equal(a,b,fuel): return normal(a,fuel)==normal(b,fuel)


def infer_type(t, context, fuel):
    t = normal(t, fuel)
    if t.tag == 'U': return ty(t.args[0]+1)
    if t.tag == 'family':
        if t.args[0] not in {'shade','ink'}: raise Rejected('unknown family')
        return ty(0)
    if t.tag == 'v': return context[t.args[0]]
    if t.tag == 'id':
        A,x,y = t.args
        if normal(infer_type(A,context,fuel),fuel).tag != 'U':
            raise Rejected('non-type identity family')
        if not equal(infer_type(x,context,fuel), A, fuel):
            raise Rejected('left endpoint')
        if not equal(infer_type(y,context,fuel), A, fuel):
            raise Rejected('right endpoint')
        return ty(0)
    if t.tag == 'lam':
        return T('pi',(t.args[0],infer_type(t.args[1],(t.args[0],)+context,fuel)))
    if t.tag == 'app':
        F = normal(infer_type(t.args[0],context,fuel),fuel)
        if F.tag!='pi': raise Rejected('not a function')
        if not equal(infer_type(t.args[1],context,fuel),F.args[0],fuel):
            raise Rejected('wrong argument')
        return inst(F.args[1],t.args[1])
    raise Rejected(f'unsupported {t.tag}')


def binder_bridge(A,D,B,C,kind='pi',fuel=8):
    if kind not in ('pi','sigma'): raise Rejected('wrong binder kind')
    LA = infer_type(A,(),fuel)
    if LA.tag!='U' or not equal(infer_type(D,(),fuel),LA,fuel):
        raise Rejected('domain sorts differ')
    if not equal(A,D,fuel): raise Rejected('domain mismatch')
    # A syntactic family C must be checked independently under two contexts.
    left = (A,)
    right = (D,)
    LB = infer_type(B,left,fuel)
    LC = infer_type(C,left,fuel)
    RC = infer_type(C,right,fuel)
    if not (equal(LB,LC,fuel) and equal(LB,RC,fuel)):
        raise Rejected('codomain sorts differ')
    if LB.tag!='U' or not equal(B,C,fuel):
        raise Rejected('codomain mismatch')
    return (LA.args[0], LB.args[0])


class IndependentFiniteModel(unittest.TestCase):
    def test_converted_domain_and_dependent_family(self):
        beta = app(lam(ty(0),v(0)),SHADE)
        same = ident(SHADE,v(0),v(0))
        for kind in ('pi','sigma'):
            for _ in range(300):
                self.assertEqual(binder_bridge(beta,SHADE,same,same,kind), (0,0))

    def test_constant_and_alpha_neutral(self):
        beta = app(lam(ty(0),v(0)),SHADE)
        for _ in range(300):
            self.assertEqual(binder_bridge(beta,SHADE,SHADE,SHADE), (0,0))

    def test_wrong_domain_and_codomain(self):
        for _ in range(300):
            with self.assertRaises(Rejected):
                binder_bridge(SHADE,INK,SHADE,SHADE)
            with self.assertRaises(Rejected):
                binder_bridge(SHADE,SHADE,SHADE,ty(0))
            with self.assertRaises(Rejected):
                binder_bridge(SHADE,SHADE,ident(INK,v(0),v(0)),SHADE)

    def test_rejected_under_zero_fuel(self):
        beta = app(lam(ty(0),v(0)),SHADE)
        with self.assertRaises(Rejected):
            binder_bridge(beta,SHADE,SHADE,SHADE,fuel=0)

    def test_randomized_distinct_nominal_heads(self):
        random.seed(101)
        for _ in range(250):
            A,D=random.sample([SHADE,INK],2)
            with self.assertRaises(Rejected):
                binder_bridge(A,D,A,A)


if __name__=='__main__':
    unittest.main()
