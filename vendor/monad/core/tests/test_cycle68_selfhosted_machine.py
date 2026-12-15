"""Cycle 68: Monad source contracts plus inherited independent semantics.

These tests do not execute Monad. Their executable reference checks the
well-scoped reification equations that the new Monad Environment/Stack/Machine
implements. `monadc` acceptance remains a separate fail-closed gate.
"""
from __future__ import annotations

import random
import re
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
P = ROOT / 'Syntax' / 'Agda' / 'Core'
sys.path.insert(0, str(ROOT / 'tests'))
import scoped_kernel_reference as sk
import context_morphisms_reference as cm


def source(path):
    return (P / path).read_text(encoding='utf-8')


def gen(rng, n, d=3):
    if d <= 0:
        xs = [sk.Unit(), sk.Star(), sk.Sort(0)]
        if n: xs += [sk.Var(rng.randrange(n))]
        return rng.choice(xs)
    sub = lambda m: gen(rng, m, d-1)
    kinds = [lambda: sk.Pi(sub(n),sub(n+1)),
             lambda: sk.Sigma(sub(n),sub(n+1)),
             lambda: sk.Lam(sub(n),sub(n+1)),
             lambda: sk.App(sub(n),sub(n)),
             lambda: sk.Let(sub(n),sub(n),sub(n+1)),
             lambda: sk.J(sub(n),sub(n),sub(n+2),sub(n),sub(n),sub(n)),
             lambda: sk.Fst(sub(n)),
             lambda: sk.Snd(sub(n)),
             lambda: sk.Pair(sub(n),sub(n),sub(n)),
             lambda: sk.Id(sub(n),sub(n),sub(n)),
             lambda: sk.Refl(sub(n),sub(n)),
             lambda: sk.Ann(sub(n),sub(n)),
             lambda: sk.Unit(), lambda: sk.Star()]
    if n: kinds.append(lambda: sk.Var(rng.randrange(n)))
    return rng.choice(kinds)()


def environment_substitution(n, values):
    """Independent reference for EnvExtend spine from oldest to newest."""
    sigma = cm.identity_substitution(n)
    for v in values:
        sigma = cm.Substitution(sigma.source+1, n,
                                (cm.substitute(v,sigma),)+sigma.images)
    return sigma


def sequential_reification(values, term):
    """Interpret nested binders with newest slot eliminated first."""
    for v in reversed(values):
        term = sk.instantiate(term,(v,))
    return term


class MonadMachineSource(unittest.TestCase):
    def test_real_scoped_environment(self):
        s = source('Reduce/Environment.mon')
        for fragment in ('data Environment :: Nat → Nat → Set',
                         'EnvExtend : Environment n m → Term m → Environment n (S m)',
                         'lookup-bound', 'environment-substitution',
                         'CMConsSubstitution (reindex σ value) σ',
                         'close-environment'):
            self.assertIn(fragment,s)
        self.assertNotRegex(s,r'(?m)^data (SCExpr|Term)\b')

    def test_frames_contain_real_eliminations(self):
        s = source('Reduce/Stack.mon')
        for fragment in ('ApplyArgument', 'ProjectFirst', 'ProjectSecond',
                         'EliminateJ', 'plug-frame', 'plug-stack',
                         'weaken-frame', 'weaken-stack', 'reindex-frame',
                         'reindex-stack'):
            self.assertIn(fragment,s)
        self.assertIn('rename (under-two-binders ρ) P',s)

    def test_machine_is_independently_scoped(self):
        s = source('Reduce/Machine.mon')
        for fragment in ('data Machine :: Nat → Set',
                         'Running : (m : Nat) → Environment n m → Term m → Stack m → Machine n',
                         'close-environment n env (plug-stack frames focus)',
                         'lookup-bound m env i',
                         'EnvExtend env argument', 'EnvExtend env value',
                         'weaken-stack m frames',
                         'TransparentMember A body member',
                         'MachineFuelExhausted'):
            self.assertIn(fragment,s)
        self.assertNotIn('unsafeCoerce',s)
        self.assertNotIn('fromBool',s)
        self.assertNotIn('admit :',s)

    def test_weak_head_is_distinct_from_strong_normalization(self):
        wh = source('Reduce/Machine.mon')
        strong = source('Reduce/Strong.mon')
        self.assertIn('advance _ _ = Nothing',wh)
        for fragment in ('strong-normalize', 'normalize-form',
                         'strong-normalize fuel valid (S (S n)) P',
                         'resume-after-rebuild', 'same-scoped original result'):
            self.assertIn(fragment,strong)
        for kind in ('V i', 'Global id', 'U level','Pi A B','Sigma A B',
                     'Lam A body','App f x','Pair a b T','First p','Second p',
                     'Unit','Trivial','Equal A a b','Refl A a',
                     'ElimJ A a P d y p','Let A value body','Ascribe term A'):
            self.assertIn(kind,strong)

    def test_opaque_never_unfolds_through_client_registry(self):
        s = source('Reduce/Machine.mon')
        self.assertIn('transparent-checked valid id',s)
        self.assertNotIn('lookup-definition',s)
        self.assertNotIn('unfold Γ',s)
        self.assertIn('CheckedSignature Σ',s)

    def test_conversion_authority_is_not_observation(self):
        s = source('Checkers/MachineAgreement.mon')
        for fragment in ('head-normalize machine-fuel valid n t',
                         'head-evidence proof-fuel valid Γ t',
                         'same-scoped observed justified',
                         'Just refl → Right (Agreed justified path)',
                         'VerifiedConversion result (path-conversion path)',
                         'convert-evidence proof-fuel valid Γ a b'):
            self.assertIn(fragment,s)
        self.assertNotIn('ConvFromBool',s)
        self.assertNotIn('Trust',s)

    def test_legacy_and_certified_entrypoints_distinct(self):
        s = source('Reduce/Signature.mon')
        self.assertIn('whnf-certified = head-normalize',s)
        self.assertIn('normalize-certified = strong-normalize',s)
        self.assertIn('whnf-in',s)

    def test_resolved_monad_imports(self):
        for p in P.rglob('*.mon'):
            for name in re.findall(r'(?m)^import (Syntax\.Agda\.Core\.[\w.]+)$',p.read_text()):
                self.assertTrue((ROOT/(name.replace('.','/')+'.mon')).exists(), (p,name))

    def test_proof_candidate_no_postulates(self):
        s = (ROOT/'proofs/Cycle68/StackPlug.agda').read_text()
        self.assertIn('--safe --without-K',s)
        self.assertNotRegex(s,r'(?m)^\s*(?:postulate|{-#\s*TERMINATING|{-#\s*NON_TERMINATING)\b')
        self.assertIn('plug-append',s)

    def test_compiler_gate_rejects_no_compiler(self):
        s = (ROOT/'tests/run_cycle68_monadc.sh').read_text()
        self.assertIn('command -v monadc',s)
        self.assertIn('exit 2',s)


class IndependentScopeProperties(unittest.TestCase):
    def test_environment_sequential_equals_existing_morphism(self):
        rng=random.Random(68001)
        for n in range(4):
            for count in range(4):
                for _ in range(24):
                    values=tuple(gen(rng,n+i,2) for i in range(count))
                    term=gen(rng,n+count,3)
                    self.assertTrue(sk.scoped(term,n+count))
                    sigma=environment_substitution(n,values)
                    eager=cm.substitute(term,sigma)
                    delayed=sequential_reification(values,term)
                    self.assertEqual(eager,delayed)
                    self.assertTrue(sk.scoped(eager,n))

    def test_single_binding_including_under_j_motive(self):
        rng=random.Random(68002)
        for n in range(4):
            for _ in range(65):
                value=gen(rng,n,2)
                term=sk.J(gen(rng,n+1,2), gen(rng,n+1,2),
                          gen(rng,n+3,2), gen(rng,n+1,2),
                          gen(rng,n+1,2), gen(rng,n+1,2))
                sigma=environment_substitution(n,(value,))
                self.assertEqual(cm.substitute(term,sigma),sk.instantiate(term,(value,)))

    def test_frame_reindex_naturality_under_j(self):
        rng=random.Random(68003)
        for n in range(3):
            m=n+2
            sigma=cm.Substitution(n,m,tuple(gen(rng,m,2) for _ in range(n)))
            for _ in range(35):
                A,a,P,base,y=(gen(rng,n,2),gen(rng,n,2),gen(rng,n+2,3),
                              gen(rng,n,2),gen(rng,n,2))
                path=gen(rng,n,2)
                j=sk.J(A,a,P,base,y,path)
                lifted=cm.lift_substitution(cm.lift_substitution(sigma))
                via_frame=sk.J(cm.substitute(A,sigma),cm.substitute(a,sigma),
                               cm.substitute(P,lifted),cm.substitute(base,sigma),
                               cm.substitute(y,sigma),cm.substitute(path,sigma))
                self.assertEqual(cm.substitute(j,sigma),via_frame)

    def test_stack_push_order(self):
        t=sk.Var(0)
        arg=sk.Star()
        frame_inner=lambda f: sk.App(f,arg)
        frame_outer=lambda f: sk.Fst(f)
        self.assertEqual(frame_outer(frame_inner(t)),sk.Fst(sk.App(t,arg)))
        self.assertNotEqual(frame_inner(frame_outer(t)),sk.Fst(sk.App(t,arg)))


if __name__=='__main__': unittest.main()
