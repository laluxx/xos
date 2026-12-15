"""Cycle 107 contracts and independent finite-model neutral-case semantics.

These tests never compile Monad. Native acceptance remains separately gated.
"""
from __future__ import annotations
import importlib.util, os, random, subprocess, sys, tempfile, unittest
from pathlib import Path
CORE=Path(__file__).resolve().parents[1]
ROOT=CORE/'Syntax/Agda/Core'
NEUTRAL=(ROOT/'Rules/KernelNeutralCaseHead.mon').read_text()
CHECK=(ROOT/'Checkers/KernelNeutralCaseChecking.mon').read_text()
NORMAL=(ROOT/'Checkers/KernelBootstrapCaseNormalization.mon').read_text()
RULE=(ROOT/'Rules/BootstrapCertifiedCases.mon').read_text()
CANARIES=(ROOT/'Checkers/KernelNeutralCaseCanaries.mon').read_text()
TOOL=CORE/'tools/cycle107_neutral_case_stage.py'
MANIFEST=CORE/'bootstrap/cycle107-neutral-cases.json'
RUNNER=CORE/'tests/run_cycle107_monadc.sh'
spec=importlib.util.spec_from_file_location('cycle107stage',TOOL)
stage=importlib.util.module_from_spec(spec)
sys.modules[spec.name]=stage
spec.loader.exec_module(stage)

# Independent finite first-order family model, NOT a Monad interpreter.
FAMILIES={8711:{8712},8701:{8702,8703}}
ORIGIN={8702:8701,8703:8701,8712:8711}
V=lambda i:('Var',i)
CON=lambda head:('Con',head)
CASE=lambda scrutinee,family,arms:('Case',scrutinee,family,tuple(arms))
APP=lambda fun,arg:('App',fun,arg)
LAM=lambda body:('Lam',body)
DARK=CON(8703)

class Reject(Exception):pass

def neutral(t):
    tag=t[0]
    if tag=='Var':return True
    if tag=='App':return neutral(t[1])
    if tag in ('First','Second'):return neutral(t[1])
    if tag=='Case':return neutral(t[1])
    return False

def valid_case(t):
    if t[0]!='Case':raise Reject('not-case')
    _,scrutinee,family,arms=t
    if family not in FAMILIES:raise Reject('unknown-family')
    ids=[i for i in arms]
    if len(ids)!=len(set(ids)) or set(ids)!=FAMILIES[family]:raise Reject('coverage')
    if scrutinee[0]=='Con' and ORIGIN.get(scrutinee[1])!=family:raise Reject('foreign')
    if scrutinee[0]=='Case':valid_case(scrutinee)
    return True

def whnf_step(t):
    tag=t[0]
    if tag=='App' and t[1][0]=='Lam':return t[1][1]
    if tag=='App':
        s=whnf_step(t[1]);return APP(s,t[2]) if s is not None else None
    if tag=='Case':
        valid_case(t)
        s=t[1]
        if s[0]=='Con':return ('Selected',s[1])
        ss=whnf_step(s)
        if ss is not None:return CASE(ss,t[2],t[3])
        if neutral(s):return None
        raise Reject('unsupported')
    return None

def normal(t,fuel):
    count=0
    while True:
        nxt=whnf_step(t)
        if nxt is None:
            if t[0]=='Case' and not neutral(t[1]):raise Reject('unsupported')
            return ('normal',t,count)
        if count>=fuel:raise Reject('fuel')
        count+=1;t=nxt

class TestCycle107(unittest.TestCase):
    def test_pinned_source_closure(self):
        self.assertEqual(stage.encode(stage.generate(CORE)),MANIFEST.read_bytes())
        self.assertGreater(stage.generate(CORE)['module_count'],100)
        self.assertEqual(stage.generate(CORE)['cases'],13)
    def test_topological_dependency_order(self):
        graph=stage.generate(CORE);order={r['module']:i for i,r in enumerate(graph['modules'])}
        for entry in graph['modules']:
            for dep in entry['imports']:self.assertLess(order[dep],order[entry['module']])
    def test_stale_manifest_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            bad=Path(d)/'broken.json';bad.write_bytes(MANIFEST.read_bytes().replace(b'"sha256"',b'"not_sha"',1))
            p=subprocess.run([sys.executable,str(TOOL),'--check','--core',str(CORE),'--manifest',str(bad)],capture_output=True,text=True)
            self.assertNotEqual(p.returncode,0)
    def test_native_driver_required(self):
        p=subprocess.run(['bash',str(RUNNER)],cwd=CORE.parent,env={'PATH':'/usr/bin:/bin'},capture_output=True,text=True)
        self.assertEqual(p.returncode,2,p.stdout+p.stderr)
        self.assertIn('BLOCKED',p.stderr)
    def test_no_duplicate_ast_or_unsafe_rules(self):
        for bad in ['unsafeCoerce','postulate ','data SCExpr ::','data KernelSignature ::','equalityReflection','UIP']:
            self.assertNotIn(bad,NEUTRAL+CHECK+RULE+NORMAL)
    def test_structural_neutral_witnesses(self):
        for name in ['NeutralVariable','NeutralApplication','NeutralFirst','NeutralSecond','NeutralCase','neutral-head (V i)','neutral-head (Case s P arms)']:
            self.assertIn(name,NEUTRAL)
        self.assertNotIn('neutral-head (Global',NEUTRAL)
        self.assertNotIn('neutral-head (Con',NEUTRAL)
    def test_typed_native_case_premises(self):
        for required in ['KernelNativeCase kernel Γ','KernelNeutralHead s','public-synth-native fuel kernel Γ (Case s P arms)',
                         'NativeInferred _ (KNativeCase checked)','kernel-native-term checked','CertifiedNeutralRoot']:
            self.assertIn(required,CHECK)
    def test_normality_requires_positive_certificates(self):
        self.assertIn('MixedNeutralCertifiedCase :',RULE)
        self.assertIn('KernelCertifiedNeutralCase kernel Γ term',RULE)
        self.assertIn('certify-neutral-case-head checkFuel kernel Γ current',NORMAL)
        self.assertIn('MixedNormalNeutralRejected',NORMAL)
        self.assertIn('MixedNeutralVerified refl refl',NORMAL)
    def test_step_errors_not_downgraded(self):
        self.assertIn('neutral-candidate-error? _ = False',NORMAL)
        self.assertIn('neutral-candidate-error? (MixedFunctionFailure err)',NORMAL)
        self.assertIn('head-candidate current',NORMAL)
        self.assertIn('MixedNormalStepLimit',NORMAL)
    def test_actual_monad_open_context_and_atomicity(self):
        for s in ['pigment-context = Extend Empty (Global 8711)', 'open-project = Case open-ink',
                  'open-nested = Case open-retain','open-applied = App open-function',
                  'GoalMixedHeadNormalization 0 open-project','GoalMixedHeadNormalization 1 open-beta',
                  'neutral-program-invalid = Program linked-declarations']:
            self.assertIn(s,CANARIES)
        self.assertIn('neutral-count = neutral-canary-count neutral-canaries',CANARIES)
    def test_plain_open_neutral(self):
        term=CASE(V(0),8711,[8712]);self.assertEqual(normal(term,0),('normal',term,0))
    def test_nested_open_neutral(self):
        inner=CASE(V(0),8711,[8712]);outer=CASE(inner,8711,[8712]);self.assertEqual(normal(outer,0)[2],0)
    def test_exposed_neutral_under_beta(self):
        desired=CASE(V(0),8711,[8712]);source=CASE(APP(LAM(V(0)),V(0)),8711,[8712]);self.assertEqual(normal(source,1),('normal',desired,1))
    def test_neutral_in_function_head(self):
        func=CASE(V(0),8711,[8712]);source=APP(func,DARK);self.assertEqual(normal(source,0),('normal',source,0))
    def test_visible_constructor_remains_reducible(self):
        with self.assertRaisesRegex(Reject,'fuel'):normal(CASE(CON(8712),8711,[8712]),0)
        self.assertNotEqual(whnf_step(CASE(CON(8712),8711,[8712])),None)
    def test_reject_bad_inventories(self):
        for arms in ([],[8702],[8712,8712],[8712,8702]):
            with self.subTest(arms=arms):
                with self.assertRaises(Reject):normal(CASE(V(0),8711,arms),1)
    def test_global_and_constructor_not_neutral(self):
        self.assertFalse(neutral(('Global',8711)));self.assertFalse(neutral(CON(8712)))
        with self.assertRaisesRegex(Reject,'unsupported'):normal(CASE(('Global',8711),8711,[8712]),1)
    def test_randomized_head_independence(self):
        rng=random.Random(107021)
        for _ in range(5000):
            depth=rng.randrange(1,15);term=V(rng.randrange(4))
            for i in range(depth):
                k=rng.randrange(4)
                if k==0:term=APP(term,CON(8703))
                elif k==1:term=('First',term)
                elif k==2:term=('Second',term)
                else:term=CASE(term,8711,[8712])
            self.assertTrue(neutral(term))
            if term[0]=='Case':self.assertEqual(normal(term,0)[2],0)
    def test_native_integrity_check(self):
        self.assertEqual(stage.generate(CORE)['entry'],'Syntax.Agda.Core.Checkers.KernelNeutralCaseCanaries')

if __name__=='__main__':unittest.main()
