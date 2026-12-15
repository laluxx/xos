"""Cycle 85: independent finite dependent-type model + executable-source contracts.

These tests deliberately do NOT assert native compilation, metatheory or Agda parity.
The finite model independently tests the rules sought by the Monad implementation.
"""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
from random import Random
import sys
import unittest

ROOT=Path(__file__).resolve().parents[1]
MON=ROOT/'Syntax/Agda/Core'
SRC={
 'lookup':'Rules/KernelNativeLookup.mon',
 'bidir':'Checkers/KernelBidirectional.mon',
 'spine':'Checkers/KernelNativeSpines.mon',
 'examples':'Checkers/KernelNativeExamples.mon',
 'typing':'Rules/KernelCaseTyping.mon',
 'goals':'Rules/KernelProgramGoals.mon',
 'goal_check':'Checkers/KernelProgramChecking.mon',
 'judgments':'Rules/KernelProgramEvidence.mon',
 'recipes':'Rules/TypedConversionRequests.mon',
 'term_evidence':'Checkers/KernelTermEvidence.mon',
}

def src(key):return (MON/SRC[key]).read_text(encoding='utf8')

class SourceArchitecture(unittest.TestCase):
 def test_all_required_real_monad_modules(self):
  for key in ('lookup','bidir','spine','examples'):
   with self.subTest(key=key):
    body=src(key)
    self.assertGreaterEqual(len(body.splitlines()),75)
    self.assertIn(';;; Commentary:',body)
    self.assertIn(';;; Code:',body)
    self.assertIn(';;; I.',body)
    self.assertIn('module Syntax.Agda.Core.',body)
    for prohibited in ('unsafeCoerce','believe_me','postulate ', 'axiom ', 'TODO IMPLEMENT','{!!}'):
     self.assertNotIn(prohibited,body)

 def test_unique_scoped_term_and_type_theory(self):
  for key in ('lookup','bidir','spine','examples'):
   body=src(key)
   self.assertNotIn('data SCExpr',body)
   self.assertNotIn('data KernelHasType ::',body)
  self.assertIn('data NativeSynthesized ::',src('bidir'))
  self.assertIn('KernelHasType kernel Γ term A',src('bidir'))
  self.assertIn('KernelSignature Σ keys',src('bidir'))

 def test_certified_nominal_family_lookup(self):
  lookup=src('lookup')
  for name in ('KernelRoot','KernelData','KernelIndexed','KernelRecord','locate-constructor','lookup-closed-head','NativeHead'):
   self.assertIn(name,lookup)
  self.assertIn('resolve-native-head kernel c',src('bidir'))
  self.assertIn('check-canonical-value fuel kernel Γ (resolved-family head) c args',src('bidir'))

 def test_real_bidirectional_recursion_and_pi_substitution(self):
  body=src('bidir')
  for needle in ('mutual\n  | Extend', 'synth-native (S fuel) kernel Γ valid (App f x)',
                 'check-native fuel kernel Γ valid x A',
                 'KApplication fn argument','instantiate n B x',
                 'check-native (S fuel) kernel Γ valid (Lam domain body) (Pi A B)',
                 '(KernelContextExtend valid formed) body B','KLambda formed typed'):
   self.assertIn(needle,body)

 def test_identity_types_are_native_over_new_families(self):
  for needle in ('KIdentity :','KReflexivity :'):
   self.assertIn(needle,src('typing'))
  for needle in ('native-sort (S fuel) kernel Γ valid (Equal A x y)',
                 'KIdentity formed first second',
                 'synth-native (S fuel) kernel Γ valid (Refl A x)',
                 'KReflexivity formed inhabitant'):
   self.assertIn(needle,src('bidir'))

 def test_does_not_trust_raw_context_or_type(self):
  body=src('bidir')
  for needle in ('check-native-context fuel kernel Γ','check-kernel-sort fuel kernel Γ A',
                 'same-scoped inferred A','Just refl',
                 'check-old-kernel-conversion fuel kernel Γ inferred A',
                 'KKernelConversion proof formed conversion'):
   self.assertIn(needle,body)
  self.assertNotIn('Bool → KernelHasType',body)

 def test_native_spines_are_dependent_and_reconstruct_source(self):
  body=src('spine')
  for needle in ('apply-native-telescope','KernelSpineResult kernel Γ f args',
                 'expose-native-function fuel kernel Γ valid f T typed',
                 'check-native fuel kernel Γ valid arg A',
                 '(instantiate n B arg)','KApplication function argument',
                 'check-native-term fuel kernel Γ (apply-arguments f args) A'):
   self.assertIn(needle,body)

 def test_goal_replay_handoff(self):
  self.assertIn('GoalTerm : (term A : Term n)',src('goals'))
  self.assertIn('GoalHasTerm : KernelHasType',src('goals'))
  self.assertIn('check-native-term fuel kernel Γ term A',src('goal_check'))
  self.assertIn('GoalHasTerm proof',src('goal_check'))
  self.assertIn('HasExpression term A proof',src('judgments'))
  self.assertIn('OriginalNative : KernelHasType',src('recipes'))
  self.assertIn('recipe-typing (OriginalNative proof) = proof',src('recipes'))
  self.assertIn('NativeTermRejected',src('term_evidence'))
  self.assertIn('CertifiedRecipe term A (OriginalNative proof)',src('term_evidence'))

 def test_monad_examples_are_executable_requests(self):
  body=src('examples')
  for needle in ('GoalTerm choice-identity-applied', 'GoalTerm choice-reflexive-applied',
                 'choice-first-applied','NativeTerm choice-identity-applied',
                 'replay-program-report 384 SigNil Empty native-program',
                 'native-negative-reports'):
   self.assertIn(needle,body)
  for mistake in ('unknown-head','wrong-argument','wrong-domain','wrong-result',
                  'wrong-arity','wrong-second','forged-trace','late-rejection'):
   self.assertIn('native-'+mistake,body)

 def test_import_closure(self):
  sys.path.insert(0,str(ROOT/'tools'))
  from cycle81_core_audit import inspect
  report=inspect(ROOT)
  self.assertEqual(report['missing_edge_count'],0,report)

 def test_native_gate_is_explicitly_blocked_without_compiler(self):
  body=(ROOT/'tests/run_cycle85_monadc.sh').read_text()
  self.assertIn('BLOCKED',body)
  self.assertIn('exit 2',body)
  self.assertIn('MONAD_CYCLE85_NATIVE_DRIVER',body)


# Fully independent finite interpreter: simple CBN dependent substitution,
# local bound de Bruijn indices, checked nominal constructor signatures.
@dataclass(frozen=True)
class Sort: level:int=0
@dataclass(frozen=True)
class Fam: key:int
@dataclass(frozen=True)
class Var: index:int
@dataclass(frozen=True)
class Pi: dom:object; cod:object
@dataclass(frozen=True)
class Eq: ty:object; left:object; right:object
@dataclass(frozen=True)
class Lam: dom:object; body:object
@dataclass(frozen=True)
class App: fn:object; arg:object
@dataclass(frozen=True)
class As: term:object; ty:object
@dataclass(frozen=True)
class Con: key:int; args:tuple=()
@dataclass(frozen=True)
class Refl: ty:object; val:object
@dataclass(frozen=True)
class Star: pass
@dataclass(frozen=True)
class Unit: pass


def walk(t, cut, delta):
 if isinstance(t,Var):return Var(t.index+delta) if t.index>=cut else t
 if isinstance(t,(Sort,Fam,Con,Star,Unit)):return t
 if isinstance(t,Pi):return Pi(walk(t.dom,cut,delta),walk(t.cod,cut+1,delta))
 if isinstance(t,Lam):return Lam(walk(t.dom,cut,delta),walk(t.body,cut+1,delta))
 if isinstance(t,Eq):return Eq(walk(t.ty,cut,delta),walk(t.left,cut,delta),walk(t.right,cut,delta))
 if isinstance(t,App):return App(walk(t.fn,cut,delta),walk(t.arg,cut,delta))
 if isinstance(t,As):return As(walk(t.term,cut,delta),walk(t.ty,cut,delta))
 if isinstance(t,Refl):return Refl(walk(t.ty,cut,delta),walk(t.val,cut,delta))
 raise TypeError(t)

def subst(t, arg, depth=0):
 if isinstance(t,Var):
  if t.index==depth:return walk(arg,0,depth)
  if t.index>depth:return Var(t.index-1)
  return t
 if isinstance(t,(Sort,Fam,Con,Star,Unit)):return t
 if isinstance(t,Pi):return Pi(subst(t.dom,arg,depth),subst(t.cod,arg,depth+1))
 if isinstance(t,Lam):return Lam(subst(t.dom,arg,depth),subst(t.body,arg,depth+1))
 if isinstance(t,Eq):return Eq(subst(t.ty,arg,depth),subst(t.left,arg,depth),subst(t.right,arg,depth))
 if isinstance(t,App):return App(subst(t.fn,arg,depth),subst(t.arg,arg,depth))
 if isinstance(t,As):return As(subst(t.term,arg,depth),subst(t.ty,arg,depth))
 if isinstance(t,Refl):return Refl(subst(t.ty,arg,depth),subst(t.val,arg,depth))
 raise TypeError(t)

def nf(t):
 if isinstance(t,As):return nf(t.term)
 if isinstance(t,App):
  f=nf(t.fn)
  if isinstance(f,Lam):return nf(subst(f.body,t.arg))
  return App(f,nf(t.arg))
 if isinstance(t,Pi):return Pi(nf(t.dom),nf(t.cod))
 if isinstance(t,Eq):return Eq(nf(t.ty),nf(t.left),nf(t.right))
 return t

class Rejected(Exception):pass
class FiniteKernel:
 def __init__(self,constructors=None):
  self.ctors=constructors if constructors is not None else {833:(831,0),834:(831,0)}
  self.families={f for f,_ in self.ctors.values()}
 def sort(self,t,ctx=()):
  ty=self.synth(t,ctx)
  if not isinstance(ty,Sort):raise Rejected(('not a type',t,ty))
  return ty.level
 def check(self,t,ty,ctx=()):
  if isinstance(t,Lam):
   if not isinstance(ty,Pi) or t.dom!=ty.dom:raise Rejected(('lambda mismatch',t,ty))
   self.sort(ty.dom,ctx)
   self.check(t.body,ty.cod,(ty.dom,)+ctx)
   return
  inferred=self.synth(t,ctx)
  if nf(inferred)!=nf(ty):raise Rejected(('type mismatch',t,inferred,ty))
 def synth(self,t,ctx=()):
  if isinstance(t,Var):
   if t.index>=len(ctx):raise Rejected(('out of scope',t))
   return walk(ctx[t.index],0,t.index+1)
  if isinstance(t,Fam):
   if t.key not in self.families:raise Rejected(('unknown family',t.key))
   return Sort(0)
  if isinstance(t,Sort):return Sort(t.level+1)
  if isinstance(t,Unit):return Sort(0)
  if isinstance(t,Star):return Unit()
  if isinstance(t,Pi):
   a=self.sort(t.dom,ctx)
   b=self.sort(t.cod,(t.dom,)+ctx)
   return Sort(max(a,b))
  if isinstance(t,Eq):
   a=self.sort(t.ty,ctx)
   self.check(t.left,t.ty,ctx)
   self.check(t.right,t.ty,ctx)
   return Sort(a)
  if isinstance(t,Refl):
   self.sort(t.ty,ctx)
   self.check(t.val,t.ty,ctx)
   return Eq(t.ty,t.val,t.val)
  if isinstance(t,As):
   self.sort(t.ty,ctx)
   self.check(t.term,t.ty,ctx)
   return t.ty
  if isinstance(t,Con):
   if t.key not in self.ctors:raise Rejected(('unknown head',t.key))
   f,arity=self.ctors[t.key]
   if len(t.args)!=arity:raise Rejected(('not saturated',t))
   return Fam(f)
  if isinstance(t,App):
   f=nf(self.synth(t.fn,ctx))
   if not isinstance(f,Pi):raise Rejected(('not function',t.fn))
   self.check(t.arg,f.dom,ctx)
   return subst(f.cod,t.arg)
  if isinstance(t,Lam):raise Rejected(('lambda needs expected Pi',t))
  if isinstance(t,Var):raise Rejected(('out of scope',t))
  raise TypeError(t)

class FiniteDependentModel(unittest.TestCase):
 def setUp(self):self.k=FiniteKernel();self.C=Fam(831);self.left=Con(833);self.right=Con(834)
 def identity_fn(self):
  ty=Pi(self.C,self.C)
  return As(Lam(self.C,Var(0)),ty)
 def test_simple_kernel_owned_lambda(self):
  self.assertEqual(self.k.synth(App(self.identity_fn(),self.left)),self.C)
 def test_constructor_identity_binder(self):
  ty=Pi(self.C,Eq(self.C,Var(0),Var(0)))
  term=App(As(Lam(self.C,Refl(self.C,Var(0))),ty),self.left)
  self.assertEqual(self.k.synth(term),Eq(self.C,self.left,self.left))
 def test_two_argument_spine(self):
  first=As(Lam(self.C,Lam(self.C,Var(1))),Pi(self.C,Pi(self.C,self.C)))
  self.assertEqual(self.k.synth(App(App(first,self.left),self.right)),self.C)
 def test_definitional_beta(self):
  self.assertEqual(nf(App(self.identity_fn(),self.left)),self.left)
 def test_unknown_constructor(self):
  with self.assertRaises(Rejected):self.k.synth(Con(999))
 def test_foreign_family(self):
  with self.assertRaises(Rejected):self.k.check(self.left,Fam(999))
 def test_ill_typed_argument(self):
  with self.assertRaises(Rejected):self.k.synth(App(self.identity_fn(),Star()))
 def test_false_expected_type(self):
  with self.assertRaises(Rejected):self.k.check(App(self.identity_fn(),self.left),Unit())
 def test_lambda_wrong_domain(self):
  with self.assertRaises(Rejected):self.k.check(Lam(self.C,Var(0)),Pi(Unit(),self.C))
 def test_unsaturated_or_extra_fields(self):
  with self.assertRaises(Rejected):self.k.synth(Con(833,(Star(),)))
 def test_synth_lambda_without_annotation(self):
  with self.assertRaises(Rejected):self.k.synth(Lam(self.C,Var(0)))
 def test_no_result_type_from_reflexive_equality(self):
  with self.assertRaises(Rejected):self.k.check(Refl(self.C,self.left),Eq(self.C,self.left,self.right))
 def test_context_unformed_unknown_family(self):
  with self.assertRaises(Rejected):self.k.sort(Fam(999))
 def test_debruijn_capture_avoiding(self):
  t=Pi(self.C,Eq(self.C,Var(1),Var(0)))
  out=subst(t,self.left)
  self.assertEqual(out,Pi(self.C,Eq(self.C,self.left,Var(0))))
 def test_randomized_dependent_substitution(self):
  rng=Random(85)
  for _ in range(3500):
   left=self.left if rng.randrange(2)==0 else self.right
   right=self.left if rng.randrange(2)==0 else self.right
   t=Pi(self.C,Eq(self.C,Var(1),Var(0)))
   self.assertEqual(subst(t,left),Pi(self.C,Eq(self.C,left,Var(0))))
   ty=Pi(self.C,Eq(self.C,Var(0),Var(0)))
   f=As(Lam(self.C,Refl(self.C,Var(0))),ty)
   self.assertEqual(self.k.synth(App(f,right)),Eq(self.C,right,right))
 def test_randomized_reject_wrong_nominal_heads(self):
  rng=Random(851)
  for _ in range(1300):
   wrong=1000+rng.randrange(5000)
   with self.assertRaises(Rejected):self.k.synth(Con(wrong))

if __name__=='__main__':unittest.main()
