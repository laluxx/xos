"""Cycle 110: source integrity, native fail-closed gate, finite dependent model.

Every test here is intentionally distinct from executing the Monad compiler.
The reference model is a finite algorithm with explicit type and binder
labels; it cannot prove the trusted Monad rule or validate Monad syntax.
"""
from __future__ import annotations
import importlib.util
import random
import subprocess
import sys
import tempfile
import unittest
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT/'Syntax/Agda/Core'
KERNEL = (SRC/'Rules/KernelCaseTyping.mon').read_text()
RULE = (SRC/'Rules/KernelMotiveCongruence.mon').read_text()
CHECK = (SRC/'Checkers/KernelMotiveCongruenceChecking.mon').read_text()
CANARY = (SRC/'Checkers/KernelMotiveCongruenceCanaries.mon').read_text()
DOCUMENT = (ROOT/'docs/Cycle110-Dependent-Motive-and-Canonical-Branch-Transport.org')
TOOL = ROOT/'tools/cycle110_motive_congruence.py'
MANIFEST = ROOT/'bootstrap/cycle110-motive-congruence.json'
SPEC = importlib.util.spec_from_file_location('cycle110_stage', TOOL)
STAGE = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = STAGE
SPEC.loader.exec_module(STAGE)

class Invalid(Exception):
    pass

@dataclass(frozen=True)
class Motive:
    # A limited representation of a motive in the finite *reference model*.
    body: tuple


def nf(value, fuel):
    if fuel < 1: raise Invalid('fuel')
    if isinstance(value, tuple) and value and value[0] == 'beta':
        return nf(value[1], fuel-1)
    if isinstance(value, tuple) and value and value[0] == 'pi':
        return ('pi', nf(value[1],fuel-1), nf(value[2],fuel-1))
    if isinstance(value, tuple) and value and value[0] == 'id':
        return ('id', nf(value[1],fuel-1), value[2])
    return value


def instantiate_motive(motive, scrutinee):
    # Keep source fibre dependent on the SAME concrete scrutinee.
    return (motive.body, scrutinee)


def branch_goal(motive, constructor, scrutinee, fuel=40):
    base = nf(motive.body, fuel)
    # The original telescope is the sole source of field order.
    for domain in reversed(constructor['fields']):
        base = ('pi', domain, base)
    return base


def compare_cases(signature, left, right, fuel=40, allow_branch_conversion=False):
    if fuel < 1: raise Invalid('fuel')
    if left['family'] != right['family'] or left['family'] != signature['family']:
        raise Invalid('family')
    if left['scrutinee'] != right['scrutinee']:
        raise Invalid('scrutinee')
    if left['scrutinee_type'] != signature['family']:
        raise Invalid('scrutinee-type')
    if not left['motive_formed'] or not right['motive_formed']:
        raise Invalid('motive-formation')
    if nf(left['motive'].body, fuel) != nf(right['motive'].body, fuel):
        raise Invalid('motive-conversion')
    if len(left['arms']) != len(signature['constructors']): raise Invalid('coverage')
    if len(right['arms']) != len(signature['constructors']): raise Invalid('coverage')
    for ctor, (old_id, old_term, old_type), (new_id, new_term, new_type) in zip(
        signature['constructors'], left['arms'], right['arms']
    ):
        if old_id != ctor['id'] or new_id != ctor['id']:
            raise Invalid('nominal')
        l_goal = branch_goal(left['motive'], ctor, left['scrutinee'], fuel)
        r_goal = branch_goal(right['motive'], ctor, left['scrutinee'], fuel)
        if nf(l_goal, fuel) != nf(r_goal, fuel): raise Invalid('branch-goal')
        if nf(old_type, fuel) != nf(l_goal, fuel): raise Invalid('old-method-type')
        if nf(new_type, fuel) != nf(r_goal, fuel): raise Invalid('new-method-type')
        if old_term != new_term:
            if not allow_branch_conversion or nf(old_term, fuel) != nf(new_term, fuel):
                raise Invalid('different-methods')
    return instantiate_motive(left['motive'],left['scrutinee']), instantiate_motive(right['motive'],right['scrutinee'])


class Cycle110Tests(unittest.TestCase):
    def test_new_manifest_is_hash_pinned(self):
        self.assertEqual(STAGE.encode(STAGE.generate(ROOT)), MANIFEST.read_bytes())
        self.assertEqual(STAGE.generate(ROOT)['cases'], 13)

    def test_topological_imports(self):
        modules = STAGE.generate(ROOT)['modules']
        positions = {m['module']: i for i,m in enumerate(modules)}
        self.assertGreaterEqual(len(modules), 145)
        for module in modules:
            for imported in module['imports']:
                self.assertLess(positions[imported], positions[module['module']])

    def test_changed_source_invalidates_manifest(self):
        with tempfile.TemporaryDirectory() as tmp:
            bad = Path(tmp)/'bad.json'
            bad.write_bytes(MANIFEST.read_bytes().replace(b'"sha256"',b'"not_hash"',1))
            result=subprocess.run([sys.executable,str(TOOL),'--check',
               '--core',str(ROOT),'--manifest',str(bad)],capture_output=True,text=True)
            self.assertNotEqual(result.returncode,0)

    def test_missing_native_compiler_is_blocked(self):
        with tempfile.TemporaryDirectory() as temp:
            (Path(temp)/'core').symlink_to(ROOT,target_is_directory=True)
            result=subprocess.run(['bash','core/tests/run_cycle110_monadc.sh'],cwd=temp,
                                  env={'PATH':'/usr/bin:/bin'},capture_output=True,text=True)
            self.assertEqual(result.returncode,2,result.stderr)
            self.assertIn('BLOCKED',result.stderr)

    def test_native_gate_does_not_accept_arbitrary_output(self):
        script=(ROOT/'tests/run_cycle110_monadc.sh').read_text()
        self.assertIn('MONAD_C110_NATIVE_PASS canonical-dependent-motive-congruence 13',script)
        self.assertIn('--entry Syntax.Agda.Core.Checkers.KernelMotiveCongruenceCanaries',script)
        self.assertIn('no production monadc compile-and-execute driver',script)

    def test_one_kernel_rule_for_motive_changes(self):
        for fragment in ('KCMotiveInstantiation :','KCCaseMotive :',
            'KernelMotiveBranchPointwise','KernelHasType kernel Γ (kernel-native-term right)',
            'kernel-native-family left ≡ kernel-native-family right'):
            self.assertIn(fragment,KERNEL)
        self.assertNotIn('unsafeCoerce',KERNEL+RULE+CHECK)
        self.assertNotIn('postulate ',RULE+CHECK)

    def test_motive_instantiation_proves_type_and_binder(self):
        for fragment in ('KernelHasType kernel (Extend Γ D) P (U ℓ)',
            'KernelHasType kernel (Extend Γ D) Q (U ℓ)',
            'KernelHasType kernel Γ s D',
            'KernelConverts kernel (Extend Γ D) P Q',
            'instantiate n P s','instantiate n Q s'):
            self.assertIn(fragment,KERNEL)
        self.assertIn('CheckedMotiveFibre kernel Γ D P Q s',RULE)

    def test_every_original_branch_uses_original_telescope(self):
        for fragment in ('KMBEnd','KMBTake','branch-goal n constructor P',
            'branch-goal n constructor Q','kernel-native-constructors original',
            'same-identifier id (constructor-id ctor)',
            'check-motive-branch-telescope fuel depth'):
            self.assertIn(fragment,KERNEL+CHECK)

    def test_no_untyped_equality_flags_are_promoted(self):
        for fragment in ('check-kernel-definitional depth whnfFuel fuel',
            'checked-definition-conversion equality','KKernelConversion',
            'KCSymmetric resultConversion','KCCaseMotive original other',
            'KNativeCase original','KNativeCase other'):
            self.assertIn(fragment,CHECK)

    def test_exact_original_family_and_branches(self):
        for fragment in ('same-scoped (kernel-native-scrutinee original)',
            'same-fields (kernel-native-branches original)',
            'same-identifier (kernel-native-family original)',
            'kernel-native-term other','same-scoped originalType A'):
            self.assertIn(fragment,CHECK)

    def test_public_api_fails_closed(self):
        for fragment in ('MotiveRejected','MEWrongRequestedType',
            'MEDifferentScrutinee','MEDifferentArms','MEBranchInventory',
            'MEBranchGoalComparison','MEOutOfFuel'):
            self.assertIn(fragment,CHECK)

    def test_thirteen_distinct_canary_ids(self):
        import re
        ids=set(re.findall(r'\b110(?:0\d|1[0-3])\b',CANARY))
        self.assertEqual(len(ids),13)
        self.assertIn('beta-shade-motive',CANARY)
        self.assertIn('MotiveAndBranchesOf',CANARY)

    def test_mathematical_documentation(self):
        doc=DOCUMENT.read_text()
        for phrase in ('Motive formation','Original constructor','KernelConverts',
                       'Native compilation','Remaining obligations'):
            self.assertIn(phrase,doc)

    def test_genuinely_dependent_motive_beta_model(self):
        # Model of P(p)=Id Pigment p p and
        # Q(p)=Id Pigment ((lambda z.z) p) p.
        p=('var','p')
        P=Motive(('id',p,p))
        Q=Motive(('id',('beta',p),p))
        ctor={'id':8712, 'fields':('Shade',)}
        signature={'family':'Pigment','constructors':[ctor]}
        old_goal=branch_goal(P,ctor,'neutral')
        new_goal=branch_goal(Q,ctor,'neutral')
        left={'family':'Pigment','scrutinee':'neutral',
              'scrutinee_type':'Pigment','motive':P,'motive_formed':True,
              'arms':[(8712,'refl-ink',old_goal)]}
        right={**left,'motive':Q,
               'arms':[(8712,'refl-ink',new_goal)]}
        self.assertEqual(nf(old_goal,40),nf(new_goal,40))
        source_fibre,target_fibre=compare_cases(signature,left,right,40)
        self.assertNotEqual(source_fibre,target_fibre)
        self.assertEqual(nf(source_fibre[0],40),nf(target_fibre[0],40))
        invalid={**right,'motive':Motive(('id',p,('const','wrong')))}
        with self.assertRaises(Invalid):
            compare_cases(signature,left,invalid,40)

    def test_independent_finite_model(self):
        rng=random.Random(110)
        for _ in range(6500):
            k=rng.randint(1,6)
            constructors=[{'id':101+i,'fields':tuple('D'+str(j) for j in range(rng.randint(0,4)))}
                          for i in range(k)]
            signature={'family':'Carrier','constructors':constructors}
            inner=('const',str(rng.randrange(6)))
            old=Motive(inner)
            new=Motive(('beta',inner))
            arms=[]; newarms=[]
            for ctor in constructors:
                goal=branch_goal(old,ctor,'v')
                newgoal=branch_goal(new,ctor,'v')
                arms.append((ctor['id'],'method'+str(ctor['id']),goal))
                newarms.append((ctor['id'],'method'+str(ctor['id']),newgoal))
            src={'family':'Carrier','scrutinee':'v','scrutinee_type':'Carrier',
                 'motive':old,'motive_formed':True,'arms':arms}
            dst={**src,'motive':new,'arms':newarms}
            assert compare_cases(signature,src,dst,40)
            attack=rng.choice(['wrong-head','missing','scrutinee','meaning',
                               'old-type','new-type','foreign','fuel'])
            target={**dst,'arms':list(dst['arms'])}
            if attack=='wrong-head':
                first=target['arms'][0]; target['arms'][0]=(9999,first[1],first[2])
            elif attack=='missing': target['arms']=target['arms'][:-1]
            elif attack=='scrutinee': target['scrutinee']='other'
            elif attack=='meaning': target['motive']=Motive(('const','wrong'))
            elif attack=='old-type':
                left={**src,'arms':list(src['arms'])}
                first=left['arms'][0];left['arms'][0]=(first[0],first[1],('wrong',))
            elif attack=='new-type':
                first=target['arms'][0];target['arms'][0]=(first[0],first[1],('wrong',))
            elif attack=='foreign': target['family']='Foreign'
            with self.assertRaises(Invalid):
                if attack=='old-type': compare_cases(signature,left,target)
                elif attack=='fuel': compare_cases(signature,src,target,0)
                else: compare_cases(signature,src,target)

    def test_method_changes_require_conversion(self):
        signature={'family':'Carrier','constructors':[{'id':1,'fields':('D',)}]}
        motive=Motive(('const','T'))
        goal=branch_goal(motive,signature['constructors'][0],'x')
        base={'family':'Carrier','scrutinee':'x','scrutinee_type':'Carrier',
              'motive':motive,'motive_formed':True,'arms':[(1,'method',goal)]}
        other={**base,'arms':[(1,('beta','method'),goal)]}
        with self.assertRaises(Invalid): compare_cases(signature,base,other)
        self.assertTrue(compare_cases(signature,base,other,allow_branch_conversion=True))

    def test_incorrect_constructor_family_rejected(self):
        signature={'family':'Shade','constructors':[{'id':5,'fields':()}]}
        motive=Motive(('const','Shade'))
        case={'family':'Shade','scrutinee':'v','scrutinee_type':'Wrong',
              'motive':motive,'motive_formed':True,
              'arms':[(5,'a',branch_goal(motive,signature['constructors'][0],'v'))]}
        with self.assertRaises(Invalid):compare_cases(signature,case,case)


if __name__=='__main__':unittest.main()
