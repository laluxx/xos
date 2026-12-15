"""Cycle 109 source contracts and an independent finite branch-congruence model.

No Monad parser/compiler is run by these Python tests. Native execution has
its own fail-closed driver, which is not available in this environment.
"""
from __future__ import annotations
import importlib.util,random,subprocess,sys,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'Syntax/Agda/Core'
RULE=(SRC/'Rules/KernelBranchCongruence.mon').read_text()
CHECK=(SRC/'Checkers/KernelBranchCongruenceChecking.mon').read_text()
CANARIES=(SRC/'Checkers/KernelBranchCongruenceCanaries.mon').read_text()
KERNEL=(SRC/'Rules/KernelCaseTyping.mon').read_text()
DOC=(ROOT/'docs/Cycle109-Pointwise-Dependent-Branch-Congruence.org').read_text()
TOOL=ROOT/'tools/cycle109_branch_congruence.py'
MANIFEST=ROOT/'bootstrap/cycle109-branch-congruence.json'
spec=importlib.util.spec_from_file_location('cycle109_stage',TOOL)
stage=importlib.util.module_from_spec(spec);sys.modules[spec.name]=stage;spec.loader.exec_module(stage)

# Only a finite *reference model* of branch-method conversion. The independent
# model does not purport to establish Monad subject reduction or type safety.
class Rejected(Exception):pass

def norm(term,fuel=32):
    if fuel<=0:raise Rejected('fuel')
    if isinstance(term,tuple) and term and term[0]=='beta':return norm(term[1],fuel-1)
    return term

def compare_branches(canonical,src,dst,branch_types,fuel=32):
    if fuel<=0:raise Rejected('fuel')
    if len(src)!=len(canonical) or len(dst)!=len(canonical):raise Rejected('coverage')
    for (cid,source),(did,target),expected,ctype in zip(src,dst,canonical,branch_types):
        if cid!=expected or did!=expected:raise Rejected('nominal')
        if ctype[0]!=expected:raise Rejected('type')
        if norm(source,fuel)!=norm(target,fuel):raise Rejected('conversion')
    return True

def compare_cases(original,source,target,fuel=32):
    if source['family']!=target['family'] or source['family']!=original['family']:
        raise Rejected('family')
    if source['motive']!=target['motive']:raise Rejected('motive')
    if source['scrutinee']!=target['scrutinee']:raise Rejected('scrutinee')
    return compare_branches(original['ids'],source['arms'],target['arms'],
                            list(zip(original['ids'], original['types'])),fuel)

class TestCycle109(unittest.TestCase):
    def test_new_manifests_pinned(self):
        self.assertEqual(stage.encode(stage.generate(ROOT)),MANIFEST.read_bytes())
        self.assertEqual(stage.generate(ROOT)['cases'],11)
    def test_closure_topological(self):
        modules=stage.generate(ROOT)['modules']
        positions={m['module']:i for i,m in enumerate(modules)}
        for m in modules:
            for imported in m['imports']:self.assertLess(positions[imported],positions[m['module']])
    def test_stale_hash_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            bad=Path(tmp)/'bad.json'
            bad.write_bytes(MANIFEST.read_bytes().replace(b'"sha256"',b'"untrusted"',1))
            ret=subprocess.run([sys.executable,str(TOOL),'--check','--core',str(ROOT),
                 '--manifest',str(bad)],capture_output=True,text=True)
            self.assertNotEqual(ret.returncode,0)
    def test_native_gate_fails_closed(self):
        with tempfile.TemporaryDirectory() as directory:
            (Path(directory)/'core').symlink_to(ROOT,target_is_directory=True)
            ret=subprocess.run(['bash','core/tests/run_cycle109_monadc.sh'],cwd=directory,
                    env={'PATH':'/usr/bin:/bin'},capture_output=True,text=True)
            self.assertEqual(ret.returncode,2,ret.stderr)
            self.assertIn('BLOCKED',ret.stderr)
    def test_only_one_kernel_congruence_extension(self):
        self.assertIn('KCCaseBranches :',KERNEL)
        self.assertIn('KernelBranchPointwise kernel Γ',KERNEL)
        self.assertIn('kernel-native-constructors left',KERNEL)
        self.assertIn('kernel-native-family left ≡ kernel-native-family right',KERNEL)
        self.assertNotIn('data SCExpr ::',KERNEL+RULE+CHECK)
        self.assertNotIn('unsafeCoerce',RULE+CHECK)
        self.assertNotIn('postulate ',RULE+CHECK)
    def test_branch_induction_retains_original_goal(self):
        for phrase in ('KBPDone','KBPStep','branch-goal n constructor motive',
                       'KernelHasType kernel Γ left','KernelConverts kernel Γ left right'):
            self.assertIn(phrase,KERNEL)
        self.assertIn('kernel-native-constructors (KernelLinkedCaseRule',KERNEL)
        self.assertIn('kernel-native-constructors (KernelCaseRule',KERNEL)
    def test_independent_replay_typed_every_branch(self):
        for phrase in ('check-native fuel kernel Γ valid b (branch-goal n ctor P)',
                        'check-native fuel kernel Γ valid c (branch-goal n ctor P)',
                       'check-kernel-definitional depth reductionFuel fuel',
                       'checked-definition-conversion eq',
                       'kernel-native-constructors srcCase'):
            self.assertIn(phrase,CHECK)
    def test_both_case_certificates_required(self):
        self.assertGreaterEqual(CHECK.count('public-synth-native fuel kernel Γ (Case'),2)
        for phrase in ('same-scoped (kernel-native-motive srcCase)',
                      'same-identifier (kernel-native-family srcCase)',
                      'same-scoped (kernel-native-scrutinee srcCase)',
                      'KNativeCase srcCase','KNativeCase dstCase',
                      'KCCaseBranches srcCase dstCase'):
            self.assertIn(phrase,CHECK)
    def test_exact_compiler_endpoints(self):
        for phrase in ('CheckedBranchCase kernel Γ left right A',
                       'branch-case-source','branch-case-target','branch-case-converts',
                       'replay-raw-pointwise','BEWrongResultType','BEWrongMotive'):
            self.assertIn(phrase,RULE+CHECK)
    def test_simultaneous_scrutinee_and_branch(self):
        self.assertIn('check-neutral-case-conversion depth reductionFuel fuel',CHECK)
        self.assertIn('combine-branch-conversions branchStep',CHECK)
        self.assertIn('KCTransitive first second',RULE)
    def test_canary_reconstructs_real_signature(self):
        for phrase in ('certify 4096 SigNil','admit-kernel-batch 4096',
                       'linked-declarations','branch-conformance-count',
                       'branch-congruence-suite-passed?','branch-beta-identity'):
            self.assertIn(phrase,CANARIES)
        self.assertEqual(CANARIES.count('BranchPointwiseOf 109')+CANARIES.count('BranchAndNeutralOf 109'),11)
    def test_docs_explicit_limitations(self):
        for term in ('canonical','constructor','motive','dependent','branch-goal',
                     'native','without-K','not','fuel'):
            self.assertIn(term.lower(),DOC.lower())
    def test_one_constructor_beta(self):
        orig={'family':1,'ids':[3],'types':['A→A']}
        s={'family':1,'motive':'A','scrutinee':'neutral','arms':[(3,'id')]}
        t={'family':1,'motive':'A','scrutinee':'neutral','arms':[(3,('beta','id'))]}
        self.assertTrue(compare_cases(orig,s,t))
    def test_two_constructor_beta(self):
        orig={'family':1,'ids':[2,3],'types':['A','A']}
        a={'family':1,'motive':'A','scrutinee':'x','arms':[(2,'dark'),(3,'light')]}
        b={'family':1,'motive':'A','scrutinee':'x','arms':[(2,('beta','dark')),(3,('beta','light'))]}
        self.assertTrue(compare_cases(orig,a,b))
    def test_reject_bad_nominal(self):
        with self.assertRaisesRegex(Rejected,'nominal'):
            compare_branches([1],[(1,'a')],[(2,'a')],[(1,'A')])
    def test_reject_missing_arm(self):
        with self.assertRaisesRegex(Rejected,'coverage'):
            compare_branches([1,2],[(1,'a')],[(1,'a'),(2,'b')],[(1,'A'),(2,'A')])
    def test_reject_wrong_type(self):
        with self.assertRaisesRegex(Rejected,'type'):
            compare_branches([1],[(1,'a')],[(1,'a')],[(2,'A')])
    def test_reject_nonconvertible_methods(self):
        with self.assertRaisesRegex(Rejected,'conversion'):
            compare_branches([1],[(1,'a')],[(1,'b')],[(1,'A')])
    def test_reject_changed_motive(self):
        original={'family':1,'ids':[1],'types':['A']}
        a={'family':1,'motive':'A','scrutinee':'s','arms':[(1,'a')]}
        b=dict(a,motive='B')
        with self.assertRaisesRegex(Rejected,'motive'):compare_cases(original,a,b)
    def test_reject_changed_scrutinee_without_separate_proof(self):
        original={'family':1,'ids':[1],'types':['A']}
        a={'family':1,'motive':'A','scrutinee':'s','arms':[(1,'a')]}
        b=dict(a,scrutinee='t')
        with self.assertRaisesRegex(Rejected,'scrutinee'):compare_cases(original,a,b)
    def test_reject_exhausted_fuel(self):
        with self.assertRaisesRegex(Rejected,'fuel'):
            compare_branches([1],[(1,'a')],[(1,'a')],[(1,'A')],fuel=0)
    def test_randomized_pointwise_mutations(self):
        rng=random.Random(1092026)
        for _ in range(5500):
            n=rng.randrange(1,8)
            ids=list(range(100,n+100))
            original=[(i,f'T{i}') for i in ids]
            words=[f'v{rng.randrange(100000)}' for _ in ids]
            left=list(zip(ids,words))
            right=[(i,('beta',w)) for i,w in left]
            self.assertTrue(compare_branches(ids,left,right,original))
            ix=rng.randrange(n)
            invalid=right.copy()
            invalid[ix]=(invalid[ix][0],f'wrong{rng.randrange(99999)}')
            with self.assertRaisesRegex(Rejected,'conversion'):
                compare_branches(ids,left,invalid,original)

if __name__=='__main__':unittest.main()
