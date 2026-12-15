"""Cycle 105 source contracts + independent finite model (NOT a Monad execution)."""
from __future__ import annotations
import importlib.util
import random
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

CORE=Path(__file__).resolve().parents[1]
MODULES=CORE/'Syntax/Agda/Core'
RULE=(MODULES/'Rules/BootstrapCertifiedCases.mon')
REPLAY=(MODULES/'Checkers/KernelBootstrapCaseReplay.mon')
NORM=(MODULES/'Checkers/KernelBootstrapCaseNormalization.mon')
CANARY=(MODULES/'Checkers/KernelBootstrapCaseCanaries.mon')
GOALS=(MODULES/'Rules/KernelProgramGoals.mon')
CHECK=(MODULES/'Checkers/KernelProgramChecking.mon')
EVIDENCE=(MODULES/'Rules/KernelProgramEvidence.mon')
TOOL=CORE/'tools/cycle105_mixed_bootstrap.py'
MANIFEST=CORE/'bootstrap/cycle105-mixed-head.json'
NATIVE=CORE/'tests/run_cycle105_monadc.sh'
sys.path.insert(0,str(CORE/'tools'))
spec=importlib.util.spec_from_file_location('c105',TOOL)
mod=importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

# This intentionally simple, independently written *finite reference model*
# operates on distinct tree data. The Monad source must still be compiled.
# Declared constructor provenance and exhaustive case coverage are explicit.
SHADE=('Type','Shade'); PIGMENT=('Type','Pigment'); PALETTE=('Type','Palette')
DARK=('Con',8703,()); LIGHT=('Con',8702,()); EMPTY=('Con',8722,())
INK=('Con',8712,(DARK,))
PALETTE1=('Con',8723,(LIGHT,INK,EMPTY))
PALETTE2=('Con',8723,(DARK,INK,PALETTE1))
SIG={8701:{8702:0,8703:0},8711:{8712:1},8721:{8722:0,8723:3}}
OWNERS={c:family for family,ctrs in SIG.items() for c in ctrs}

def shift(term, cutoff=0):
    if term[0]=='V':
        i=term[1];return ('V',i+1 if i>=cutoff else i)
    if term[0]=='Lam': return ('Lam',term[1],shift(term[2],cutoff+1))
    if term[0]=='App': return ('App',shift(term[1],cutoff),shift(term[2],cutoff))
    return term

def subst(body,arg):
    def visit(term,depth=0):
        if term[0]=='V':
            i=term[1]
            if i==depth:
                result=arg
                for _ in range(depth): result=shift(result)
                return result
            return ('V',i-1 if i>depth else i)
        if term[0]=='Lam': return ('Lam',term[1],visit(term[2],depth+1))
        if term[0]=='App':return ('App',visit(term[1],depth),visit(term[2],depth))
        return term
    return visit(body)

LAM_ID=('Lam',SHADE,('V',0))
PIGMENT_ARMS={8712:LAM_ID}
PALETTE_ARMS={8722:EMPTY,8723:('Lam',SHADE,('Lam',PIGMENT,('Lam',PALETTE,EMPTY)))}

def iota(case):
    _,family,scrutinee,arms=case
    if family not in SIG:raise ValueError('unknown-family')
    if set(arms)!=set(SIG[family]):raise ValueError('incomplete-or-duplicate-inventory')
    if scrutinee[0]!='Con':raise ValueError('neutral-case-not-certified')
    _,head,args=scrutinee
    if OWNERS.get(head)!=family:raise ValueError('nominal-family-mismatch')
    if len(args)!=SIG[family][head]:raise ValueError('constructor-arity')
    value=arms[head]
    for arg in args: value=('App',value,arg)
    return value

def mixed_one(t):
    op=t[0]
    if op=='Case':return iota(t)
    if op=='App':
        _,f,a=t
        if f[0]=='Lam':return subst(f[2],a)
        result=mixed_one(f)
        return ('App',result,a) if result is not None else None
    return None

def normalize(t,limit):
    steps=0
    while True:
        try: nxt=mixed_one(t)
        except ValueError as e: return ('rejected',str(e),steps)
        if nxt is None:return ('normal',t,steps)
        if steps>=limit:return ('fuel',t,steps)
        t=nxt;steps+=1

PIGMENT_CASE=('Case',8711,INK,PIGMENT_ARMS)
PALETTE_CASE=('Case',8721,PALETTE2,PALETTE_ARMS)

class TestCycle105(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rule=RULE.read_text();cls.replay=REPLAY.read_text()
        cls.norm=NORM.read_text();cls.canaries=CANARY.read_text()

    def test_actual_import_closure_and_pinned_hashes(self):
        report=mod.generate(CORE)
        self.assertEqual(mod.encode(report),MANIFEST.read_bytes())
        self.assertGreater(report['module_count'],100)
        self.assertEqual(report['cases'],14)

    def test_topological_order_of_all_real_dependencies(self):
        report=mod.generate(CORE)
        order={r['module']:i for i,r in enumerate(report['modules'])}
        for rec in report['modules']:
            for dep in rec['imports']:
                self.assertLess(order[dep],order[rec['module']])

    def test_manifest_rejects_a_corrupted_source_hash(self):
        bad=MANIFEST.read_bytes().replace(b'"sha256":',b'"sha256_invalid":',1)
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'bad.json';p.write_bytes(bad)
            run=subprocess.run([sys.executable,str(TOOL),'--check','--core',str(CORE),
                                '--manifest',str(p)],capture_output=True,text=True)
            self.assertNotEqual(run.returncode,0)

    def test_native_gate_requires_real_compiler_driver(self):
        run=subprocess.run(['bash',str(NATIVE)],cwd=CORE.parent,
            capture_output=True,text=True,env={'PATH':'/usr/bin:/bin'})
        self.assertEqual(run.returncode,2,run.stderr)
        self.assertIn('BLOCKED',run.stderr)

    def test_one_original_term_type_and_kernel_authority(self):
        allsrc=self.rule+self.replay+self.norm
        for required in ('KernelSignature','KernelHasType','KernelConverts',
                         'BootstrapPreserves','NativeIotaCertificate',
                         'KernelNativeIotaReplay'):
            self.assertIn(required,allsrc)
        for forbidden in ('unsafeCoerce','postulate ','data SCExpr ::',
                          'data KernelSignature ::','equalityReflection'):
            self.assertNotIn(forbidden,allsrc)

    def test_constructor_iota_replays_original_case_membership(self):
        self.assertIn('reconstruct-native-iota',self.replay)
        self.assertIn('NativeIotaFound source target inferred proof',self.replay)
        self.assertIn('same-scoped source (Case s P arms)',self.replay)
        self.assertIn('mixed-step-conversion (MixedIota proof)',self.rule)

    def test_ordinary_execution_has_separate_operational_proof(self):
        self.assertIn('head-candidate source',self.replay)
        self.assertIn('replay-bootstrap-one',self.replay)
        self.assertIn('same-scoped operational target',self.replay)
        self.assertIn('MixedOrdinary proof',self.replay)

    def test_mixed_application_proves_full_term_typing(self):
        self.assertIn('MixedFunction argument proof src dst',self.replay)
        self.assertIn('KCApplication',self.rule)
        self.assertIn('check-native-term fuel kernel Γ source A',self.replay)
        self.assertRegex(self.replay,r'check-native-term fuel kernel Γ\s+\(App next argument\) A')

    def test_normality_rejects_unsupported_case_heads(self):
        self.assertIn('head-has-case (Case _ _ _) = True',self.rule)
        self.assertIn('head-has-case (App f _) = head-has-case f',self.rule)
        self.assertIn('MixedNeutralVerified',self.rule)
        self.assertIn('MixedUnsupportedCase',self.norm)
        self.assertIn('MixedNormalStepLimit index',self.norm)

    def test_no_typed_trace_without_both_endpoint_proofs(self):
        self.assertIn('mixed-step-source',self.rule)
        self.assertIn('mixed-step-target',self.rule)
        self.assertIn('mixed-trace-conversion',self.rule)
        self.assertIn('KCTransitive',self.rule)
        self.assertIn('mixed-exact-source',self.norm)
        self.assertIn('mixed-exact-typing',self.norm)

    def test_atomic_program_and_worklist_wired(self):
        g=GOALS.read_text();c=CHECK.read_text();e=EVIDENCE.read_text()
        for marker in ('GoalMixedHeadNormalization','GoalHasMixedHeadNormalization'):
            self.assertIn(marker,g)
            self.assertIn(marker,c)
            self.assertIn(marker,e)
        self.assertIn('mixed-exact-conversion proof',e)
        self.assertIn('mixed-bootstrap-atomic-rejection',self.canaries)
        self.assertIn('inspect-kernel-work',self.canaries)

    def test_canary_count_and_exact_rejection_phases(self):
        ids=re.findall(r'MixedCanaryOf\s+(105\d{2})',self.canaries)
        self.assertEqual(ids,[str(10501+i) for i in range(14)])
        for e in ('ExpectMixedNormal','ExpectMixedEndpointMismatch',
                  'ExpectMixedStepExhaustion','ExpectMixedTypingFailure',
                  'ExpectMixedCaseFailure'):
            self.assertIn(e,self.canaries)

    def test_independent_linked_iota_beta_normalization(self):
        self.assertEqual(normalize(PIGMENT_CASE,2),('normal',DARK,2))
        self.assertEqual(normalize(PALETTE_CASE,4),('normal',EMPTY,4))
        self.assertEqual(normalize(('App',LAM_ID,DARK),1),('normal',DARK,1))

    def test_independent_exact_fuel(self):
        self.assertEqual(normalize(PIGMENT_CASE,1)[0],'fuel')
        self.assertEqual(normalize(PALETTE_CASE,3)[0],'fuel')
        self.assertEqual(normalize(PALETTE_CASE,0)[0],'fuel')
        self.assertEqual(normalize(DARK,0),('normal',DARK,0))

    def test_no_untyped_constructor_tag_dispatch(self):
        for bad in (
                ('Case',8701,INK,{8702:LIGHT,8703:DARK}),
                ('Case',8711,DARK,PIGMENT_ARMS),
                ('Case',8711,INK,{}),
                ('Case',8711,('Con',8712,()),PIGMENT_ARMS),
                ('Case',8711,('Var',0),PIGMENT_ARMS)):
            self.assertEqual(normalize(bad,5)[0],'rejected')

    def test_neutral_argument_is_not_eagerly_reduced(self):
        arg=('App',LAM_ID,DARK)
        self.assertEqual(normalize(('App',DARK,arg),3),('normal',('App',DARK,arg),0))

    def test_mixed_case_under_function_head(self):
        # The independent finite model handles a reducible case in a head spine.
        inner=('Case',8711,INK,{8712:('Lam',SHADE,LAM_ID)})
        outcome=normalize(('App',inner,LIGHT),4)
        self.assertEqual(outcome[0],'normal')
        self.assertEqual(outcome[1],LIGHT)
        self.assertEqual(outcome[2],3)

    def test_random_nested_constructor_cases(self):
        rng=random.Random(105_20261103)
        for _ in range(5200):
            fields=rng.randrange(1,8)
            args=tuple(('Con',8703 if rng.randrange(2) else 8702,()) for _ in range(fields))
            family=10000+fields
            sig0=SIG.get(family)
            owner0=OWNERS.get(9999)
            try:
                SIG[family]={9999:fields}
                OWNERS[9999]=family
                arms={9999:('Lam',SHADE,('V',0))}
                # Arbitrary field count: beta only consumes first.
                source=('Case',family,('Con',9999,args),arms)
                outcome=normalize(source,fields+1)
                self.assertEqual(outcome[0],'normal')
                self.assertEqual(outcome[2],2) # one iota, one beta
            finally:
                if sig0 is None:SIG.pop(family,None)
                else:SIG[family]=sig0
                if owner0 is None:OWNERS.pop(9999,None)
                else:OWNERS[9999]=owner0

if __name__=='__main__':unittest.main()
