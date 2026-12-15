"""Cycle 111: source contracts and independent THREE-AXIS case-conversion model.

The model is deliberately independent of the Monad source and models only
finite closed families, beta-identified motive expressions and open neutral
scrutinees. Passing it does not demonstrate native monadc execution or a
mechanically checked theorem over the full Core.
"""
from __future__ import annotations
import copy
import importlib.util
import random
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'Syntax/Agda/Core'
RULE=(SRC/'Rules/KernelCaseCongruenceCube.mon').read_text()
CHECK=(SRC/'Checkers/KernelCaseCongruenceCubeChecking.mon').read_text()
CANARY=(SRC/'Checkers/KernelCaseCongruenceCubeCanaries.mon').read_text()
KERNEL=(SRC/'Rules/KernelCaseTyping.mon').read_text()
DOC=(ROOT/'docs/Cycle111-Coherent-Three-Axis-Dependent-Case-Congruence.org').read_text()
STAGE=ROOT/'tools/cycle111_case_cube.py'
MANIFEST=ROOT/'bootstrap/cycle111-case-cube.json'
spec=importlib.util.spec_from_file_location('cycle111_stage',STAGE)
stage=importlib.util.module_from_spec(spec)
sys.modules[spec.name]=stage
spec.loader.exec_module(stage)

class Refused(Exception):
    pass

def nf(t, fuel=40):
    if fuel <= 0:
        raise Refused('fuel')
    if isinstance(t,tuple):
        if not t:return t
        if t[0]=='beta':
            return nf(t[1],fuel-1)
        return tuple([t[0]]+[nf(x,fuel-1) for x in t[1:]])
    return t

def instantiate(template, value):
    if template == ('self',):
        return value
    if isinstance(template,tuple):
        return tuple(instantiate(part,value) for part in template)
    return template

def equiv(x,y,fuel):
    return nf(x,fuel)==nf(y,fuel)

def methods_goal(ctor,motive):
    nominal=('con',ctor['id'],tuple(('field',i) for i in range(ctor['arity'])))
    return ('tel',ctor['arity'],instantiate(motive,nominal))

def case_type(case):
    return instantiate(case['motive'],case['scrutinee'])

def type_case(original,case,fuel):
    if case['family']!=original['family']:
        raise Refused('family')
    if len(case['arms'])!=len(original['ctors']):
        raise Refused('coverage')
    if case.get('scrutinee_type')!=original['family']:
        raise Refused('scrutinee-type')
    if not case.get('motive_well_formed',False):
        raise Refused('motive-formation')
    for ctor,(id,body,annotated_type) in zip(original['ctors'],case['arms']):
        if id!=ctor['id']:raise Refused('nominal')
        if not equiv(annotated_type,methods_goal(ctor,case['motive']),fuel):
            raise Refused('method-type')
    return case_type(case)

def horizontal(original,src,dst,fuel):
    # Exact scrutinee: the motive and/or methods may change.
    if src['scrutinee']!=dst['scrutinee']:raise Refused('horizontal-scrutinee')
    if not equiv(src['motive'],dst['motive'],fuel):
        raise Refused('motive-conversion')
    for ctor,(_,a,ta),(_,b,tb) in zip(original['ctors'],src['arms'],dst['arms']):
        if not equiv(ta,tb,fuel):raise Refused('method-fibre')
        if not equiv(a,b,fuel):raise Refused('method-conversion')
    return True

def vertical(original,src,dst,fuel):
    # Positive neutral evidence, never a failed evaluation.
    if src['motive']!=dst['motive'] or src['arms']!=dst['arms']:
        raise Refused('vertical-inventory')
    a,b=src['scrutinee'],dst['scrutinee']
    if not (isinstance(a,tuple) and isinstance(b,tuple) and
            len(a)==3 and len(b)==3 and
            a[0]=='neutral' and b[0]=='neutral'):
        raise Refused('not-neutral')
    if not equiv(a,b,fuel):raise Refused('scrutinee-conversion')
    if not equiv(case_type(src),case_type(dst),fuel):
        raise Refused('vertical-fibre')
    return True

def compare_cube(original,src,dst,A,fuel=40,require_two_routes=True):
    if fuel<=0:raise Refused('fuel')
    natural_source=type_case(original,src,fuel)
    natural_target=type_case(original,dst,fuel)
    if not equiv(natural_source,A,fuel):raise Refused('requested-type')
    if not equiv(natural_source,natural_target,fuel):
        raise Refused('final-fibre')
    if src['scrutinee']==dst['scrutinee']:
        horizontal(original,src,dst,fuel)
        return ('fixed',)
    # Top/bottom intermediate cases are reconstructed with canonical
    # inventory and the respective original constructor-specific type.
    upper={**src,'motive':dst['motive'],'arms':dst['arms']}
    lower={**dst,'motive':src['motive'],'arms':src['arms']}
    type_case(original,upper,fuel)
    type_case(original,lower,fuel)
    # Upper path: motive/method replacement, then neutral scrutinee.
    horizontal(original,src,upper,fuel)
    vertical(original,upper,dst,fuel)
    if require_two_routes:
        # Lower path: neutral scrutinee, then motive/method replacement.
        vertical(original,src,lower,fuel)
        horizontal(original,lower,dst,fuel)
    return ('cube','upper','lower')

def mkcase(original,s,motive,body,wrapping=False):
    arms=[]
    for ctor in original['ctors']:
        t=methods_goal(ctor,motive)
        term=('method',ctor['id'],body)
        if wrapping:term=('beta',term)
        arms.append((ctor['id'],term,t))
    return {'family':original['family'],'scrutinee':s,
            'scrutinee_type':original['family'],'motive':motive,
            'motive_well_formed':True,'arms':arms}

class Cycle111Tests(unittest.TestCase):
    def setUp(self):
        self.original={'family':'Pigment','ctors':[{'id':8712,'arity':1}]}
        self.s=('neutral','f',('beta',('con',8703,())))
        self.t=('neutral','f',('con',8703,()))
        self.P=('id','Pigment',('self',),('self',))
        self.Q=('id','Pigment',('beta',('self',)),('self',))
        self.left=mkcase(self.original,self.s,self.P,'value')
        self.right=mkcase(self.original,self.t,self.Q,'value',wrapping=True)

    def checked(self,src=None,dst=None,A=None,fuel=40):
        src=src or self.left;dst=dst or self.right
        type_case(self.original,src,fuel)
        type_case(self.original,dst,fuel)
        return compare_cube(self.original,src,dst,A or case_type(src),fuel)

    def test_source_manifest(self):
        self.assertEqual(stage.encode(stage.generate(ROOT)),MANIFEST.read_bytes())
        self.assertEqual(stage.generate(ROOT)['cases'],18)
    def test_dependency_graph_is_topologically_closed(self):
        entries=stage.generate(ROOT)['modules']
        positions={entry['module']:i for i,entry in enumerate(entries)}
        self.assertGreaterEqual(len(entries),150)
        for entry in entries:
            for imported in entry['imports']:
                self.assertIn(imported,positions)
                self.assertLess(positions[imported],positions[entry['module']])
    def test_stale_hash_fails(self):
        with tempfile.TemporaryDirectory() as d:
            bad=Path(d)/'manifest.json'
            bad.write_bytes(MANIFEST.read_bytes().replace(b'"sha256"',b'"modified"',1))
            out=subprocess.run([sys.executable,str(STAGE),'--check',
                '--core',str(ROOT),'--manifest',str(bad)],capture_output=True,text=True)
            self.assertNotEqual(out.returncode,0)
    def test_missing_native_compiler_blocked(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d)/'core').symlink_to(ROOT,target_is_directory=True)
            out=subprocess.run(['bash','core/tests/run_cycle111_monadc.sh'],cwd=d,
                  env={'PATH':'/usr/bin:/bin'},capture_output=True,text=True)
            self.assertEqual(out.returncode,2,out.stderr)
            self.assertIn('BLOCKED',out.stderr)
    def test_native_gate_pins_actual_entrypoint_and_count(self):
        script=(ROOT/'tests/run_cycle111_monadc.sh').read_text()
        self.assertIn('--entry Syntax.Agda.Core.Checkers.KernelCaseCongruenceCubeCanaries',script)
        self.assertIn('MONAD_C111_NATIVE_PASS canonical-three-axis-case-congruence 18',script)
        self.assertIn('no production monadc compile-and-execute driver',script)
    def test_no_new_trusted_conversion_rule(self):
        self.assertIn('KCCaseMotive',KERNEL)
        self.assertIn('KCCaseBranches',KERNEL)
        self.assertIn('KCCaseScrutinee',KERNEL)
        for code in [RULE,CHECK]:
            for forbidden in ['postulate ', 'unsafeCoerce','data SCExpr ::','data KernelConverts ::']:
                self.assertNotIn(forbidden,code)
    def test_two_paths_are_both_constructed(self):
        for phrase in ('cube-upper-route','cube-lower-route',
                      'KCTransitive (motive-case-converts motive)',
                      'KCTransitive (checked-neutral-converts neutral)',
                      'CheckedMotiveCase','CheckedNeutralCaseEquality',
                      'CaseCongruenceFixed','CaseCongruenceOpen'):
            self.assertIn(phrase,RULE)
    def test_original_and_target_case_reconstructed(self):
        for phrase in ('public-synth-native fuel kernel Γ (Case s P old)',
                       'public-synth-native fuel kernel Γ (Case t Q new)',
                       'same-scoped sourceType A',
                       'same-scoped targetType (instantiate n Q t)',
                       'KNativeCase source','KNativeCase target'):
            self.assertIn(phrase,CHECK)
    def test_complete_transport_of_dependent_result(self):
        for phrase in ('native-sort fuel kernel Γ valid A',
                       'check-kernel-definitional depth reductionFuel fuel',
                       'kernel Γ A (instantiate n Q t) (U ℓ)',
                       'KKernelConversion','KCSymmetric',
                       'checked-definition-conversion equality'):
            self.assertIn(phrase,CHECK)
    def test_two_routes_actually_replayed_in_checker(self):
        open_section=CHECK.split('replay-open-case-cube (S fuel)',1)[1].split(';;; IV.',1)[0]
        self.assertEqual(open_section.count('replay-motive-and-branches fuel depth reductionFuel'),2)
        self.assertEqual(CHECK.count('check-neutral-case-conversion depth reductionFuel fuel'),2)
        self.assertIn('CCLeftNeutral',CHECK)
        self.assertIn('CCRightNeutral',CHECK)
        self.assertIn('CCUpperMotiveMethods',CHECK)
        self.assertIn('CCLowerMotiveMethods',CHECK)
    def test_corpus_does_not_introduce_new_datatype(self):
        for phrase in ('linked-declarations','certify 4096 SigNil',
                       'admit-kernel-batch 4096','cube-dependent-target',
                       'cube-visible-source','run-cube-conformance-suite'):
            self.assertIn(phrase,CANARY)
        ids=sorted(set(re.findall(r'\b111(?:0[1-9]|1[0-8])\b',CANARY)))
        self.assertEqual(len(ids),18)
    def test_paper_style_docs_give_scope_and_limits(self):
        for phrase in ('Original','identity', 'two conversion paths',
                       'Native compilation','Remaining obligations',
                       'original constructor', 'without'):
            self.assertIn(phrase.lower(),DOC.lower())
    def test_changed_three_axes_and_two_routes(self):
        self.assertEqual(self.checked(),('cube','upper','lower'))
    def test_fixed_constructor_scrutinee_needs_no_neutrality(self):
        fixed=('con',8712,(('con',8703,()),))
        src=mkcase(self.original,fixed,self.P,'v')
        dst=mkcase(self.original,fixed,self.Q,'v',wrapping=True)
        self.assertEqual(self.checked(src,dst),('fixed',))
    def test_each_axis_independently_convertible(self):
        with self.subTest('only scrutinee'):
            dst=mkcase(self.original,self.t,self.P,'value')
            self.assertEqual(self.checked(self.left,dst)[0],'cube')
        with self.subTest('only motive'):
            dst=mkcase(self.original,self.s,self.Q,'value')
            self.assertEqual(self.checked(self.left,dst),('fixed',))
        with self.subTest('only branches'):
            dst=mkcase(self.original,self.s,self.P,'value',wrapping=True)
            self.assertEqual(self.checked(self.left,dst),('fixed',))
    def test_wrong_nominal_head_rejected(self):
        bad=copy.deepcopy(self.right)
        id,body,typ=bad['arms'][0]
        bad['arms'][0]=(9999,body,typ)
        with self.assertRaisesRegex(Refused,'nominal'):
            self.checked(dst=bad)
    def test_missing_branch_rejected(self):
        bad=copy.deepcopy(self.right);bad['arms'].clear()
        with self.assertRaisesRegex(Refused,'coverage'):
            self.checked(dst=bad)
    def test_invalid_branch_type_rejected(self):
        bad=copy.deepcopy(self.right);id,body,typ=bad['arms'][0]
        bad['arms'][0]=(id,body,('incorrect',))
        with self.assertRaisesRegex(Refused,'method-type'):
            self.checked(dst=bad)
    def test_nonconvertible_scrutinee_rejected(self):
        bad=copy.deepcopy(self.right)
        bad['scrutinee']=('neutral','f',('con',8702,()))
        with self.assertRaisesRegex(Refused,'(scrutinee-conversion|final-fibre)'):
            self.checked(dst=bad)
    def test_constructor_target_is_not_neutral(self):
        bad=copy.deepcopy(self.right)
        bad['scrutinee']=('con',8712,(('con',8703,()),))
        with self.assertRaisesRegex(Refused,'(not-neutral|final-fibre)'):
            self.checked(dst=bad)
    def test_wrong_motive_is_rejected(self):
        bad=copy.deepcopy(self.right)
        bad['motive']=('id','Pigment',('self',),('con',9999,()))
        bad['arms']=[(i,b,methods_goal(self.original['ctors'][0],bad['motive']))
                     for i,b,_ in bad['arms']]
        with self.assertRaisesRegex(Refused,'(final-fibre|motive-conversion)'):
            self.checked(dst=bad)
    def test_wrong_result_type_rejected(self):
        with self.assertRaisesRegex(Refused,'requested-type'):
            self.checked(A=('not-a-pigment-type',))
    def test_exhausted_fuel_rejected_not_interpreted_as_inequality(self):
        with self.assertRaisesRegex(Refused,'fuel'):
            self.checked(fuel=0)
    def test_changed_method_body_requires_conversion(self):
        bad=copy.deepcopy(self.right)
        id,body,typ=bad['arms'][0]
        bad['arms'][0]=(id,('other-method',),typ)
        with self.assertRaisesRegex(Refused,'method-conversion'):
            self.checked(dst=bad)
    def test_many_original_constructors_and_mutation_fuzz(self):
        rng=random.Random(1112026)
        for _ in range(6800):
            k=rng.randrange(1,7)
            family={'family':'D','ctors':[
                {'id':100+i,'arity':rng.randrange(0,4)} for i in range(k)]}
            s=('neutral','head',('beta',('arg',rng.randrange(4))))
            t=('neutral','head',('arg',s[2][1][1]))
            P=('id','D',('self',),('self',))
            Q=('beta',P)
            src=mkcase(family,s,P,'good')
            dst=mkcase(family,t,Q,'good',wrapping=True)
            self.assertEqual(compare_cube(family,src,dst,case_type(src)),
                             ('cube','upper','lower'))
            mutation=rng.randrange(7)
            wrong=copy.deepcopy(dst)
            if mutation==0: wrong['arms']=wrong['arms'][:-1]
            elif mutation==1:
                i=rng.randrange(k);cid,body,T=wrong['arms'][i]
                wrong['arms'][i]=(cid+50000,body,T)
            elif mutation==2:
                i=rng.randrange(k);cid,body,T=wrong['arms'][i]
                wrong['arms'][i]=(cid,('different-method',),T)
            elif mutation==3:wrong['scrutinee']=('neutral','different',t[2])
            elif mutation==4:wrong['family']='Other'
            elif mutation==5:wrong['motive_well_formed']=False
            elif mutation==6:
                i=rng.randrange(k);cid,body,T=wrong['arms'][i]
                wrong['arms'][i]=(cid,body,('wrong',))
            with self.assertRaises(Refused):
                type_case(family,wrong,40)
                compare_cube(family,src,wrong,case_type(src),40)

if __name__=='__main__':unittest.main()
