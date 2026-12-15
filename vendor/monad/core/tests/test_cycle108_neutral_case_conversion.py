"""Cycle 108 source contracts and an independent finite typed-neutral model.

Does NOT compile or execute Monad; native acceptance is a separate receipt.
"""
from __future__ import annotations
import dataclasses, importlib.util, json, os, random, subprocess, sys, tempfile, unittest
from pathlib import Path
CORE=Path(__file__).resolve().parents[1]
SRC=CORE/'Syntax/Agda/Core'
RULE=(SRC/'Rules/KernelNeutralCaseConversion.mon').read_text()
CHECK=(SRC/'Checkers/KernelNeutralCaseConversion.mon').read_text()
CANARIES=(SRC/'Checkers/KernelNeutralCaseConversionCanaries.mon').read_text()
DOC=(CORE/'docs/Cycle108-Type-Directed-Neutral-Case-Congruence.org').read_text()
TOOL=CORE/'tools/cycle108_neutral_conversion.py'
MANIFEST=CORE/'bootstrap/cycle108-neutral-conversion.json'
RUNNER=CORE/'tests/run_cycle108_monadc.sh'
spec=importlib.util.spec_from_file_location('cycle108_stage', TOOL)
stage=importlib.util.module_from_spec(spec);sys.modules[spec.name]=stage;spec.loader.exec_module(stage)

# A deliberately independent, first-order symbolic model of *one* fragment.
# It does not model Monad typing, conversion elaboration or dependent binders.
# Its use is limited to testing algebraic counterexamples and data dependence.
class Reject(Exception): pass
FAMILIES={'Shade':{'dark','light'},'Pigment':{'ink'}}
VAR=lambda name:('v',name)
CON=lambda name:('con',name)
APP=lambda f,a:('app',f,a)
BETA=lambda a:('beta',a)
CASE=lambda s,m,arms:('case',s,m,tuple(arms))
FST=lambda a:('fst',a)
SND=lambda a:('snd',a)

def neutral(t):
    if t[0]=='v':return True
    if t[0] in ('app','fst','snd'):return neutral(t[1])
    if t[0]=='case':return neutral(t[1])
    return False

def normalize_beta(t):
    if t[0]=='beta': return normalize_beta(t[1])
    if t[0]=='app': return APP(normalize_beta(t[1]),normalize_beta(t[2]))
    if t[0]=='case': return CASE(normalize_beta(t[1]),t[2],t[3])
    return t

def has_correct_inventory(t):
    if t[0]!='case': raise Reject('not-case')
    arms=t[3]; ids=[a for a,_ in arms]
    if len(ids)!=len(set(ids)) or set(ids)!=FAMILIES['Pigment']:
        raise Reject('coverage')
    return True

def typed_neutral_case_compare(left,right,type_claim):
    if left[0] in ('app','fst','snd') and left[0]==right[0]:
        if left[0]=='app':
            if normalize_beta(left[2])!=normalize_beta(right[2]):raise Reject('different-argument')
        return typed_neutral_case_compare(left[1],right[1],type_claim)
    if left[0]!='case' or right[0]!='case':raise Reject('unsupported-frame')
    if left[2]!=right[2]:raise Reject('motive')
    if left[3]!=right[3]:raise Reject('branches')
    if type_claim not in (left[2],('fibre',left[2],left[1])):raise Reject('type')
    has_correct_inventory(left);has_correct_inventory(right)
    if not neutral(left[1]) or not neutral(right[1]):raise Reject('not-neutral')
    if normalize_beta(left[1])!=normalize_beta(right[1]):raise Reject('not-convertible')
    return ('proof',('fibre',left[2],left[1]),('fibre',right[2],right[1]))

class TestCycle108(unittest.TestCase):
    def test_closure_exact(self):
        self.assertEqual(stage.encode(stage.generate(CORE)),MANIFEST.read_bytes())
        data=stage.generate(CORE)
        self.assertEqual(data['cases'],12)
        self.assertEqual(data['entry'],stage.ENTRY)
        self.assertGreaterEqual(data['module_count'],3)
    def test_dependency_order(self):
        order={entry['module']:i for i,entry in enumerate(stage.generate(CORE)['modules'])}
        for entry in stage.generate(CORE)['modules']:
            for dep in entry['imports']: self.assertLess(order[dep],order[entry['module']])
    def test_stale_hashes_fail(self):
        with tempfile.TemporaryDirectory() as directory:
            bad=Path(directory)/'bad.json'
            bad.write_bytes(MANIFEST.read_bytes().replace(b'"sha256"',b'"invalid"',1))
            p=subprocess.run([sys.executable,str(TOOL),'--check','--core',str(CORE),
                '--manifest',str(bad)],capture_output=True,text=True)
            self.assertNotEqual(p.returncode,0)
    def test_native_requires_compiler(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d)/'core').symlink_to(CORE,target_is_directory=True)
            p=subprocess.run(['bash',str(Path(d)/'core/tests/run_cycle108_monadc.sh')],
                  cwd=d,env={'PATH':'/usr/bin:/bin'},capture_output=True,text=True)
            self.assertEqual(p.returncode,2,p.stdout+p.stderr)
            self.assertIn('BLOCKED',p.stderr)
    def test_existing_kernel_is_authority(self):
        for name in ('KCCaseScrutinee','KCFibreInstantiation','KKernelConversion',
                     'KCSymmetric','KNativeCase','check-kernel-definitional',
                     'certify-neutral-case-head','check-native-context'):
            self.assertIn(name,CHECK+RULE)
    def test_no_new_ast_or_trust_shortcuts(self):
        for name in ('unsafeCoerce','postulate ','equalityReflection','UIP',
                     'data SCExpr ::','data KernelConverts ::','data KernelSignature ::'):
            self.assertNotIn(name,RULE+CHECK)
    def test_judgment_indexes_exact_endpoints(self):
        for name in ('KernelNeutralCaseEquality kernel Γ','NCElimination',
                     'NCApplication','NCFirst','NCSecond','neutral-case-converts',
                     'neutral-case-left','neutral-case-right','CheckedNeutralCaseEquality'):
            self.assertIn(name,RULE)
    def test_one_source_and_target_native_case(self):
        self.assertGreaterEqual(CHECK.count('public-synth-native checkFuel kernel Γ (Case'),2)
        self.assertIn('same-identifier (kernel-native-family original)',CHECK)
        self.assertIn('same-scoped sourceType (instantiate n P s)',CHECK)
        self.assertIn('same-scoped targetType (instantiate n P t)',CHECK)
        self.assertIn('same-scoped A (instantiate n P s)',CHECK)
    def test_canonical_inventory_identical(self):
        self.assertIn('same-scoped P Q',CHECK)
        self.assertIn('same-scoped (Case s P arms) (Case s P alternatives)',CHECK)
        self.assertIn('NCNotSharedCaseBranches',CHECK)
        self.assertIn('NCNotSharedCaseMotive',CHECK)
    def test_fibre_retargeting_is_typed(self):
        self.assertIn('KCFibreInstantiation P motiveProof',CHECK)
        self.assertIn('KKernelConversion target',CHECK)
        self.assertIn('(KCSymmetric fibre)',CHECK)
        self.assertIn('native-sort checkFuel kernel Γ valid',CHECK)
        self.assertIn('NCElimination s t P arms',CHECK)
    def test_frames_have_exact_typings(self):
        self.assertIn('KCApplication (neutral-case-converts function) argument',RULE)
        self.assertIn('KCFirstCongruence (neutral-case-converts pair)',RULE)
        self.assertIn('KCSecondCongruence (neutral-case-converts pair)',RULE)
        self.assertIn('check-neutral-outer checkFuel kernel Γ valid',CHECK)
    def test_native_source_canaries(self):
        for name in ('neutral-first-scrutinee','neutral-second-scrutinee',
                     'identity-motive','identity-result-type','applied-left','applied-right',
                     'pair-left','pair-right','neutral-conversion-case-count',
                     'neutral-conversion-suite-passed?'):
            self.assertIn(name,CANARIES)
        self.assertEqual(CANARIES.count('NeutralConversionOf 108'),12)
    def test_docs_limits_are_explicit(self):
        for name in ('KCCaseScrutinee','KCFibreInstantiation','Native', 'η',
                     'original', 'not', 'fuel'):
            self.assertIn(name.lower(),DOC.lower())
    def test_simple_beta_equal_scrutinees(self):
        a=CASE(APP(VAR('f'),BETA(CON('dark'))),'Shade',[('ink','id')])
        b=CASE(APP(VAR('f'),CON('dark')),'Shade',[('ink','id')])
        proof=typed_neutral_case_compare(a,b,'Shade')
        self.assertEqual(proof[0],'proof')
    def test_dependent_fibre_is_different(self):
        a=CASE(APP(VAR('f'),BETA(CON('dark'))),'Id(Pigment,p,p)',[('ink','refl')])
        b=CASE(APP(VAR('f'),CON('dark')),'Id(Pigment,p,p)',[('ink','refl')])
        proof=typed_neutral_case_compare(a,b,('fibre',a[2],a[1]))
        self.assertNotEqual(proof[1],proof[2])
    def test_application_and_projection_frames(self):
        a=CASE(APP(VAR('f'),BETA(CON('dark'))),'Shade',[('ink','id')])
        b=CASE(APP(VAR('f'),CON('dark')),'Shade',[('ink','id')])
        self.assertEqual(typed_neutral_case_compare(APP(a,CON('dark')),APP(b,CON('dark')),'Shade')[0],'proof')
        for context in (FST,SND):
            self.assertEqual(typed_neutral_case_compare(context(a),context(b),'Shade')[0],'proof')
    def test_reject_changed_motive(self):
        a=CASE(VAR('p'),'Shade',[('ink','id')]);b=CASE(VAR('p'),'Pigment',[('ink','id')])
        with self.assertRaisesRegex(Reject,'motive'):typed_neutral_case_compare(a,b,'Shade')
    def test_reject_changed_branches(self):
        a=CASE(VAR('p'),'Shade',[('ink','id')]);b=CASE(VAR('p'),'Shade',[('ink','const')])
        with self.assertRaisesRegex(Reject,'branches'):typed_neutral_case_compare(a,b,'Shade')
    def test_reject_bad_coverage(self):
        a=CASE(VAR('p'),'Shade',[])
        with self.assertRaisesRegex(Reject,'coverage'):typed_neutral_case_compare(a,a,'Shade')
    def test_reject_non_neutral_constructor(self):
        a=CASE(CON('ink'),'Shade',[('ink','id')])
        with self.assertRaisesRegex(Reject,'not-neutral'):typed_neutral_case_compare(a,a,'Shade')
    def test_reject_different_scrutinees(self):
        a=CASE(APP(VAR('f'),CON('dark')),'Shade',[('ink','id')])
        b=CASE(APP(VAR('f'),CON('light')),'Shade',[('ink','id')])
        with self.assertRaisesRegex(Reject,'not-convertible'):typed_neutral_case_compare(a,b,'Shade')
    def test_randomized_convertible_neutrals(self):
        rng=random.Random(1082026)
        for _ in range(4600):
            term=APP(VAR('f'),CON(f'c{rng.randrange(1000)}'))
            a=CASE(APP(VAR('f'),BETA(term[2])),'Shade',[('ink','id')])
            b=CASE(term,'Shade',[('ink','id')])
            self.assertTrue(neutral(a[1]))
            self.assertEqual(typed_neutral_case_compare(a,b,'Shade')[0],'proof')
            if rng.randrange(3)==0:
                with self.assertRaises(Reject):
                    typed_neutral_case_compare(a,CASE(APP(VAR('g'),term[2]),'Shade',[('ink','id')]),'Shade')

if __name__=='__main__':unittest.main()
