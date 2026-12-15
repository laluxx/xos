"""Cycle 106 structural checks and INDEPENDENT finite reference semantics.

Important: none of these checks compiles or evaluates Monad code. Their
purpose is to expose source-contract defects and model-level counterexamples
while leaving native compiler acceptance explicitly BLOCKED.
"""
from __future__ import annotations
import importlib.util
import os
import random
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
CORE=Path(__file__).resolve().parents[1]
ROOT=CORE/'Syntax/Agda/Core'
RULE=(ROOT/'Rules/BootstrapCertifiedCases.mon').read_text()
KERNEL=(ROOT/'Rules/KernelCaseTyping.mon').read_text()
REPLAY=(ROOT/'Checkers/KernelBootstrapCaseReplay.mon').read_text()
CHECK=(ROOT/'Checkers/KernelCaseScrutineeChecking.mon').read_text()
RETYPE=(ROOT/'Checkers/KernelMixedRetyping.mon').read_text()
CANARY=(ROOT/'Checkers/KernelScrutineeExposureCanaries.mon').read_text()
NORMAL=(ROOT/'Checkers/KernelBootstrapCaseNormalization.mon').read_text()
NATIVE=CORE/'tests/run_cycle106_monadc.sh'
TOOL=CORE/'tools/cycle106_scrutinee_stage.py'
MANIFEST=CORE/'bootstrap/cycle106-scrutinee.json'
spec=importlib.util.spec_from_file_location('c106',TOOL)
mod=importlib.util.module_from_spec(spec);sys.modules[spec.name]=mod;spec.loader.exec_module(mod)

# Finite independent reduction model: all constructors and terms here are
# tuples, NOT Monad SCExpr or serialized Monad certificates.
SHADE=8701;PIGMENT=8711
DARK=('Con',8703,());LIGHT=('Con',8702,());INK=('Con',8712,(DARK,))
SOURCES={8703:(SHADE,0),8702:(SHADE,0),8712:(PIGMENT,1)}
ID=('Lam',('Var',0))
PROJECTION={8712:ID}
RETENTION={8712:('Lam',('Con',8712,(('Var',0),)))}

def lift(t,cut=0):
    if t[0]=='Var':return ('Var',t[1]+1 if t[1]>=cut else t[1])
    if t[0]=='Lam':return ('Lam',lift(t[1],cut+1))
    if t[0]=='App':return ('App',lift(t[1],cut),lift(t[2],cut))
    if t[0]=='Con':return ('Con',t[1],tuple(lift(x,cut) for x in t[2]))
    return t

def subst(body,arg):
    def go(t,depth=0):
        if t[0]=='Var':
            if t[1]==depth:
                result=arg
                for _ in range(depth):result=lift(result)
                return result
            return ('Var',t[1]-1 if t[1]>depth else t[1])
        if t[0]=='Lam':return ('Lam',go(t[1],depth+1))
        if t[0]=='App':return ('App',go(t[1],depth),go(t[2],depth))
        if t[0]=='Con':return ('Con',t[1],tuple(go(x,depth) for x in t[2]))
        return t
    return go(body)

class Rejection(Exception): pass

def case_arms(family,arms):
    expected={head for head,(owner,_) in SOURCES.items() if owner==family}
    if len(arms)!=len(expected) or set(arms)!=expected:raise Rejection('coverage')

def shape_type(t):
    if t[0]=='Con':
        record=SOURCES.get(t[1])
        if record is None:raise Rejection('unknown-head')
        family,arity=record
        if len(t[2])!=arity:raise Rejection('arity')
        if t[1]==8712 and shape_type(t[2][0])!=SHADE:raise Rejection('field-type')
        return family
    if t[0]=='App' and t[1][0]=='Lam':return shape_type(subst(t[1][1],t[2]))
    if t[0]=='Case':
        _,family,s,motive,branches=t
        if shape_type(s)!=family:raise Rejection('scrutinee-family')
        case_arms(family,branches)
        return motive(s)
    raise Rejection('no-synthesis')

def step(t):
    if t[0]=='App':
        if t[1][0]=='Lam':return ('beta',subst(t[1][1],t[2]))
        head=step(t[1]);return None if head is None else ('head-'+head[0],('App',head[1],t[2]))
    if t[0]=='Case':
        _,family,s,motive,arms=t
        if shape_type(s)!=family:raise Rejection('family')
        case_arms(family,arms)
        if s[0]!='Con':
            inner=step(s)
            if inner is None:raise Rejection('unsupported-neutral-case')
            # NOTE: type of whole case is unchanged as a judgemental type,
            # while the newly instantiated motive is merely CONVERTIBLE.
            if motive(s)!=motive(inner[1]):
                if shape_type(s)!=shape_type(inner[1]):raise Rejection('bad-fibre')
            return ('scrutinee-'+inner[0],('Case',family,inner[1],motive,arms))
        head,args=s[1:]
        if head not in arms or SOURCES[head][0]!=family:raise Rejection('origin')
        reduct=arms[head]
        for arg in args:reduct=('App',reduct,arg)
        return ('iota',reduct)
    return None

def run(t,fuel):
    original=t;labels=[]
    while True:
        nxt=step(t)
        if nxt is None:return ('normal',t,labels)
        if len(labels)>=fuel:return ('fuel',t,labels)
        labels.append(nxt[0]);t=nxt[1]


def const_motive(_):return SHADE
def dependent_motive(s):return ('Eq',PIGMENT,s,s)

def before(x):return ('App',('Lam',('Var',0)),x)

def exposure(x,motive=const_motive,branches=PROJECTION):
    return ('Case',PIGMENT,before(x),motive,branches)

def nested(x):
    inner=('Case',PIGMENT,x,lambda _:PIGMENT,RETENTION)
    return ('Case',PIGMENT,inner,const_motive,PROJECTION)

class TestCycle106(unittest.TestCase):
    def test_pinned_real_import_closure(self):
        self.assertEqual(mod.encode(mod.generate(CORE)),MANIFEST.read_bytes())
        self.assertGreaterEqual(mod.generate(CORE)['module_count'],140)
        self.assertEqual(mod.generate(CORE)['cases'],12)

    def test_pinned_topological_order(self):
        graph=mod.generate(CORE);positions={x['module']:i for i,x in enumerate(graph['modules'])}
        for item in graph['modules']:
            for dep in item['imports']:self.assertLess(positions[dep],positions[item['module']])

    def test_corrupted_manifest_fails_closed(self):
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/'bad.json';path.write_bytes(MANIFEST.read_bytes().replace(b'"sha256"',b'"broken"',1))
            runp=subprocess.run([sys.executable,str(TOOL),'--check','--core',str(CORE),'--manifest',str(path)],capture_output=True,text=True)
            self.assertNotEqual(runp.returncode,0)

    def test_real_compiler_required(self):
        p=subprocess.run(['bash',str(NATIVE)],cwd=CORE.parent,env={'PATH':'/usr/bin:/bin'},capture_output=True,text=True)
        self.assertEqual(p.returncode,2,p.stderr)
        self.assertIn('BLOCKED',p.stderr)

    def test_no_parallel_ast_or_kernel_and_no_coercion(self):
        for bad in ('unsafeCoerce','postulate ','equalityReflection','data SCExpr ::','data KernelSignature ::'):
            self.assertNotIn(bad,RULE+KERNEL+CHECK+REPLAY)
        for needed in ('KCFibreInstantiation','KKernelConversion','KCCaseScrutinee','KernelHasType','KernelConverts'):
            self.assertIn(needed,KERNEL+RULE+CHECK)

    def test_pure_scrutinee_contextual_rule_is_proof_relevant(self):
        self.assertIn('MixedScrutinee :',RULE)
        self.assertIn('KernelMixedStep kernel Γ s t (Global family)',RULE)
        self.assertIn('KCCaseScrutinee s t P arms',RULE)
        self.assertIn('KCFibreInstantiation P motiveFormed',CHECK)
        self.assertIn('KCSymmetric fibre',CHECK)

    def test_dependent_type_continuity_is_checked_not_assumed(self):
        self.assertIn('MixedRetyped :',RULE)
        self.assertIn('KKernelConversion (mixed-step-source proof)',RULE)
        self.assertIn('KKernelConversion (mixed-step-target proof)',RULE)
        self.assertIn('check-kernel-definitional fuel fuel fuel kernel Γ',RETYPE)
        self.assertIn('checked-definition-conversion equalTypes',RETYPE)
        self.assertIn('checked-definition-target equalTypes',RETYPE)
        self.assertIn('retarget-mixed-step fuel kernel Γ inferred A',REPLAY)
        self.assertIn('retarget-mixed-step fuel kernel Γ',REPLAY)
        self.assertNotIn('unsafeCoerce',RETYPE)

    def test_full_case_premises_rechecked(self):
        self.assertIn('public-synth-native fuel kernel Γ (Case source P arms)',CHECK)
        self.assertIn('public-synth-native fuel kernel Γ (Case target P arms)',CHECK)
        self.assertIn('kernel-native-family originalCase',CHECK)
        self.assertIn('kernel-native-family targetCase',CHECK)
        self.assertIn('native-sort fuel kernel (Extend Γ (Global family))',CHECK)
        self.assertIn('ScrutineeTargetRejected',CHECK)

    def test_context_priority_is_scrutinee_then_iota(self):
        self.assertLess(REPLAY.index('replay-mixed-one (S fuel) kernel Γ (Case (Con id args)'),
                        REPLAY.index('replay-mixed-one (S fuel) kernel Γ (Case s P arms) A'))
        self.assertIn('replay-mixed-one fuel kernel Γ s (Global family)',REPLAY)
        self.assertIn('check-case-scrutinee-step',REPLAY)
        self.assertIn('MixedUnsupportedCase',REPLAY)

    def test_genuine_motive_and_atomic_program(self):
        for term in ('identity-motive = Equal (Global 8711) (V FZ) (V FZ)',
                     'exposure-program = Program linked-declarations',
                     'GoalMixedHeadNormalization 3 exposed-pigment-case',
                     'GoalMixedHeadNormalization 4 nested-exposure',
                     'exposure-program-invalid'):
            self.assertIn(term,CANARY)
        self.assertIn('identity-exposure-target-type',CANARY)

    def test_step_sequence(self):
        status,term,steps=run(exposure(INK),3)
        self.assertEqual((status,term),('normal',DARK))
        self.assertEqual(steps,['scrutinee-beta','iota','beta'])

    def test_nested_scrutinee_case_sequence(self):
        status,term,steps=run(nested(INK),4)
        self.assertEqual((status,term),('normal',DARK))
        self.assertEqual(steps,['scrutinee-iota','scrutinee-beta','iota','beta'])

    def test_exact_fuel_and_wrong_endpoint(self):
        for fuel in range(3):self.assertEqual(run(exposure(INK),fuel)[0],'fuel')
        self.assertNotEqual(run(exposure(INK),3)[1],LIGHT)
        self.assertEqual(run(exposure(INK),3)[0],'normal')

    def test_substitution_contextual_law_model(self):
        randomizer=random.Random(10601)
        for _ in range(3600):
            x=randomizer.choice([LIGHT,DARK])
            ink=('Con',8712,(x,))
            status,result,steps=run(exposure(ink),3)
            self.assertEqual((status,result,len(steps)),('normal',x,3))
            self.assertEqual(step(exposure(ink))[1],('Case',PIGMENT,ink,const_motive,PROJECTION))

    def test_dependent_motive_changing_fibres(self):
        status,result,labels=run(exposure(INK,dependent_motive,PROJECTION),3)
        self.assertEqual((status,result),('normal',DARK))
        self.assertNotEqual(dependent_motive(before(INK)),dependent_motive(INK))
        self.assertEqual(labels[0],'scrutinee-beta')
        self.assertIn('instantiate n P source',CHECK)

    def test_incomplete_coverage_and_foreign_provenance(self):
        for arms in ({},{8722:ID},{8712:ID,8702:ID}):
            with self.assertRaises(Rejection):run(exposure(INK,branches=arms),4)
        with self.assertRaises(Rejection):run(('Case',PIGMENT,LIGHT,const_motive,PROJECTION),4)

    def test_constructors_remain_neutral_not_arbitrary_recursive_reducers(self):
        self.assertIsNone(step(INK))
        self.assertIsNone(step(DARK))
        self.assertNotIn('untyped-case-dispatch',CHECK)

    def test_bad_constructor_fields_not_accepted(self):
        malformed=('Con',8712,())
        with self.assertRaises(Rejection):run(exposure(malformed),3)
        malformed=('Con',8712,(INK,))
        with self.assertRaises(Rejection):run(exposure(malformed),3)

if __name__=='__main__':unittest.main()
