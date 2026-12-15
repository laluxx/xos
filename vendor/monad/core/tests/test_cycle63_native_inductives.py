"""Native-only safety tests: strictly positive inductives, total fold, rollback."""
from __future__ import annotations
import json
import subprocess
import tempfile
import unittest
from pathlib import Path
import cycle62_global_bridge as b
import cycle63_inductive_bridge as i

ROOT=Path(__file__).resolve().parent.parent
S=b.STAR;U=b.UNIT;v=b.var;g=b.glob

class NativeInductiveTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp=tempfile.TemporaryDirectory(prefix='monad-cycle63-')
        cls.exe=Path(cls.temp.name)/'kernel'
        proc=subprocess.run([str(ROOT/'Syntax/Agda/native/build_session.sh'),str(cls.exe)],capture_output=True,text=True,timeout=90)
        if proc.returncode:raise AssertionError(proc.stderr)
        cls.bootstrap=b.bootstrap(b.module('M'),b.module('N'),b.module('P',params=[{'name':'T','typ':b.sort()}]))
    @classmethod
    def tearDownClass(cls):cls.temp.cleanup()
    def session(self,requests,bootstrap=None):
        bootstrap=bootstrap if bootstrap is not None else self.bootstrap
        f=Path(self.temp.name)/'boot.json';f.write_text(b.canonical(bootstrap),encoding='utf-8')
        payload=''.join(b.canonical(x)+'\n' if not isinstance(x,str) else x+'\n' for x in requests)
        proc=subprocess.run([str(self.exe),str(f)],input=payload,capture_output=True,text=True,timeout=20)
        self.assertEqual(proc.returncode,0,proc.stderr)
        resp=[json.loads(x) for x in proc.stdout.splitlines()]
        self.assertEqual(len(resp),len(requests))
        return resp
    def positive(self,*requests):
        x=self.session(list(requests))
        for r in x:self.assertNotEqual(r['status'],'REJECTED',r)
        return x
    def rejected(self,req):
        x=self.session([req])[0];self.assertEqual(x['status'],'REJECTED',x);return x
    def folded(self,n, branch=None):
        # fold ℕ to Unit. Zero branch is star; successor receives result Unit.
        if branch is None:branch=b.lam(U,v(0))
        return i.fold('M.ℕ',U,i.numeral(n),('M.zero',S),('M.suc',branch))
    def test_01_nat_admitted(self):
        r=self.positive(i.admit(0,i.nat()))[0]
        self.assertEqual(r['revision'],1)
        self.assertFalse(r['trusted'])
    def test_02_empty_datatype_admitted(self):
        self.positive(i.admit(0,i.family('M','⊥')))
    def test_03_nonrecursive_bool_admitted(self):
        self.positive(i.admit(0,i.family('M','Bool',i.constructor('M.false'),i.constructor('M.true'))))
    def test_04_constant_field_admitted(self):
        self.positive(i.admit(0,i.family('M','Box',i.constructor('M.box',i.constant(U)))))
    def test_05_recursive_and_constant_fields(self):
        fam=i.family('M','Tree',i.constructor('M.leaf',i.constant(U)),
                     i.constructor('M.node',i.recursive(),i.recursive()))
        self.positive(i.admit(0,fam))
    def test_06_inspection_reports(self):
        xs=self.session([i.admit(0,i.nat()),i.inspect()]);
        self.assertEqual(xs[1]['families'][0]['origin'],'M.ℕ')
        self.assertEqual(xs[1]['families'][0]['constructors'][1]['fields'],['recursive'])
    def test_07_folds_0(self):
        self.positive(i.admit(0,i.nat()),b.submit(1,b.declaration('M','foldZero',U,self.folded(0))))
    def test_08_folds_1(self):
        self.positive(i.admit(0,i.nat()),b.submit(1,b.declaration('M','foldOne',U,self.folded(1))))
    def test_09_folds_8(self):
        self.positive(i.admit(0,i.nat()),b.submit(1,b.declaration('M','foldEight',U,self.folded(8))))
    def test_10_fold_computes_beta(self):
        self.positive(i.admit(0,i.nat()),b.submit(1,
             b.declaration('M','compute',b.eq(U,self.folded(4),S),b.refl(U,S))))
    def test_11_fold_preserves_type_with_function_algebra(self):
        # A successor algebra with an extra unused lambda must fail typechecking.
        candidate=self.folded(2,b.lam(U,b.lam(U,v(0))))
        xs=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','bad',U,candidate))])
        self.assertEqual(xs[1]['status'],'REJECTED')
    def test_12_zero_branch_missing(self):
        t=i.fold('M.ℕ',U,i.numeral(1),('M.suc',b.lam(U,v(0))))
        xs=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','bad',U,t))]);self.assertEqual(xs[1]['status'],'REJECTED')
    def test_13_duplicate_branch_rejected(self):
        t=i.fold('M.ℕ',U,i.numeral(1),('M.zero',S),('M.zero',S))
        xs=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','bad',U,t))]);self.assertEqual(xs[1]['status'],'REJECTED')
    def test_14_foreign_branch_rejected(self):
        t=i.fold('M.ℕ',U,i.numeral(1),('M.zero',S),('M.other',b.lam(U,v(0))))
        xs=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','bad',U,t))]);self.assertEqual(xs[1]['status'],'REJECTED')
    def test_15_bad_scrutinee_rejected(self):
        t=i.fold('M.ℕ',U,S,('M.zero',S),('M.suc',b.lam(U,v(0))))
        xs=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','bad',U,t))]);self.assertEqual(xs[1]['status'],'REJECTED')
    def test_16_forged_branch_field_rejected(self):
        t=self.folded(0);t['branches'][0]['certificate']='trusted'
        xs=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','bad',U,t))]);self.assertEqual(xs[1]['status'],'REJECTED')
    def test_17_illtyped_constant_field(self):
        self.rejected(i.admit(0,i.family('M','Bad',i.constructor('M.c',i.constant(S)))))
    def test_18_negative_occurrence(self):
        neg=b.pi(g('M.Bad'),U)
        self.rejected(i.admit(0,i.family('M','Bad',i.constructor('M.c',i.constant(neg)))))
    def test_19_higher_order_positive_occurrence_conservatively_rejected(self):
        pos=b.pi(U,g('M.Bad'))
        self.rejected(i.admit(0,i.family('M','Bad',i.constructor('M.c',i.constant(pos)))))
    def test_20_under_sigma_is_rejected(self):
        sig=b.node('Sigma',domain=U,codomain=g('M.Bad'))
        self.rejected(i.admit(0,i.family('M','Bad',i.constructor('M.c',i.constant(sig)))))
    def test_21_duplicate_constructors(self):
        self.rejected(i.admit(0,i.family('M','T',i.constructor('M.c'),i.constructor('M.c'))))
    def test_22_constructor_forges_nested_owner(self):
        self.rejected(i.admit(0,i.family('M','T',i.constructor('M.N.c'))))
    def test_23_family_forges_nested_owner(self):
        self.rejected(i.admit(0,i.family('M','N.T',i.constructor('M.c'))))
    def test_24_parameterized_owner_unsupported(self):
        self.rejected(i.admit(0,i.family('P','T')))
    def test_25_self_reference_is_not_an_admission_route(self):
        self.rejected(b.submit(0,b.declaration('M','T',b.sort(),g('M.T'))))
    def test_26_reject_inductive_with_wrong_revision(self):
        self.rejected(i.admit(1,i.nat()))
    def test_27_rollback_invalid_last_constructor(self):
        bad=i.family('M','T',i.constructor('M.good'),i.constructor('M.bad',i.constant(b.pi(g('M.T'),U))))
        s=self.session([i.admit(0,bad),i.inspect(),b.inspect()]);
        self.assertEqual(s[0]['status'],'REJECTED');self.assertEqual(s[1]['families'],[]);self.assertEqual(s[2]['revision'],0)
    def test_28_rollback_second_family(self):
        a=i.family('M','A',i.constructor('M.α'))
        x=i.family('M','B',i.constructor('M.α'))
        s=self.session([i.admit(0,a,x),i.inspect(),b.dependencies()]);
        self.assertEqual(s[0]['status'],'REJECTED');self.assertEqual(s[1]['families'],[])
        self.assertNotIn('M.A',[e['origin'] for e in s[2]['globals']])
    def test_29_session_can_recover_after_rejection(self):
        a=i.family('M','Bad',i.constructor('M.c',i.constant(b.pi(g('M.Bad'),U))))
        s=self.session([i.admit(0,a),i.admit(0,i.nat()),b.inspect()]);
        self.assertEqual(s[0]['status'],'REJECTED');self.assertEqual(s[1]['revision'],1)
    def test_30_reject_constructor_as_old_global(self):
        self.rejected(b.submit(0,b.declaration('M','fake',g('M.ℕ'),g('M.zero'))))
    def test_31_accept_constructor_as_checked_global(self):
        self.positive(i.admit(0,i.nat()),b.submit(1,b.declaration('M','one',g('M.ℕ'),i.numeral(1))))
    def test_32_constructor_has_exact_arity(self):
        s=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','bad',g('M.ℕ'),g('M.suc')))])
        self.assertEqual(s[1]['status'],'REJECTED')
    def test_33_ctor_bad_argument_type(self):
        s=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','bad',g('M.ℕ'),b.app(g('M.suc'),S)))])
        self.assertEqual(s[1]['status'],'REJECTED')
    def test_34_two_families_different_constructors(self):
        a=i.family('M','Bool',i.constructor('M.yes'),i.constructor('M.no'))
        self.positive(i.admit(0,i.nat(),a))
    def test_35_fold_wrong_family(self):
        t=i.fold('M.Other',U,i.numeral(0),('M.zero',S),('M.suc',b.lam(U,v(0))))
        s=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','bad',U,t))])
        self.assertEqual(s[1]['status'],'REJECTED')
    def test_36_fold_with_constant_field(self):
        a=i.family('M','Box',i.constructor('M.box',i.constant(U)))
        term=b.app(g('M.box'),S)
        t=i.fold('M.Box',U,term,('M.box',b.lam(U,v(0))))
        self.positive(i.admit(0,a),b.submit(1,b.declaration('M','value',U,t)))
    def test_37_empty_fold_in_context(self):
        fam=i.family('M','⊥')
        t=i.fold('M.⊥',U,v(0))
        # A closed function from Empty to Unit is total by empty coverage.
        self.positive(i.admit(0,fam),b.submit(1,b.declaration('M','absurd',b.pi(g('M.⊥'),U),b.lam(g('M.⊥'),t))))
    def test_38_reject_forged_owner(self):
        q=i.admit(0,i.nat());q['families'][0]['certificate']=True
        self.rejected(q)
    def test_39_stale_followup(self):
        s=self.session([i.admit(0,i.nat()),i.admit(0,i.family('M','Bool'))])
        self.assertEqual(s[1]['status'],'REJECTED')
    def test_40_proof_status_is_explicitly_untrusted(self):
        s=self.session([i.admit(0,i.nat()),i.inspect()]);self.assertFalse(s[1]['trusted']);self.assertEqual(s[1]['publication'],'NONE')

    def test_41_nat_fold_to_nat_beta(self):
        R=g('M.ℕ')
        for n in range(7):
            t=i.fold('M.ℕ',R,i.numeral(n),('M.zero',g('M.zero')),
                     ('M.suc',b.lam(R,b.app(g('M.suc'),v(0)))))
            proof=b.refl(R,i.numeral(n))
            result=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','proof',b.eq(R,t,i.numeral(n)),proof))])
            self.assertNotEqual(result[1]['status'],'REJECTED',result)
    def test_42_fold_tree_two_recursive_children(self):
        tree=i.family('M','Tree',i.constructor('M.leaf',i.constant(U)),
                      i.constructor('M.node',i.recursive(),i.recursive()))
        leaf=b.app(g('M.leaf'),S)
        t=b.app(b.app(g('M.node'),leaf),b.app(b.app(g('M.node'),leaf),leaf))
        fold=i.fold('M.Tree',U,t,('M.leaf',b.lam(U,v(0))),
                    ('M.node',b.lam(U,b.lam(U,v(0)))))
        s=self.session([i.admit(0,tree),b.submit(1,b.declaration('M','treeValue',U,fold))])
        self.assertNotEqual(s[1]['status'],'REJECTED',s)
    def test_43_constructor_is_neutral(self):
        # No constructor ever unfolds as an arbitrary user-provided body.
        s=self.session([i.admit(0,i.nat()),b.dependencies()])
        x={e['origin']:e for e in s[1]['globals']}
        self.assertEqual(x['M.suc']['transparency'],'opaque')
        self.assertEqual(x['M.zero']['transparency'],'opaque')
    def test_44_result_type_not_a_type(self):
        t=i.fold('M.ℕ',S,i.numeral(0),('M.zero',S),('M.suc',b.lam(U,v(0))))
        s=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','bad',U,t))])
        self.assertEqual(s[1]['status'],'REJECTED')
    def test_45_branch_mismatch(self):
        t=self.folded(2,b.lam(b.sort(),v(0)))
        s=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','bad',U,t))])
        self.assertEqual(s[1]['status'],'REJECTED')
    def test_46_term_extra_field(self):
        t=self.folded(1);t['proof']='accepted'
        s=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','bad',U,t))])
        self.assertEqual(s[1]['status'],'REJECTED')
    def test_47_reject_wrong_constructor_result(self):
        s=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','bad',U,i.numeral(1)))])
        self.assertEqual(s[1]['status'],'REJECTED')
    def test_48_nested_constructor_in_constant(self):
        other=i.family('M','Old',i.constructor('M.old'))
        new=i.family('M','New',i.constructor('M.new',i.constant(g('M.Old'))))
        s=self.session([i.admit(0,other),i.admit(1,new)])
        self.assertEqual(s[1]['revision'],2,s)
    def test_49_no_future_family_in_constant(self):
        first=i.family('M','A',i.constructor('M.a',i.constant(g('M.B'))))
        second=i.family('M','B',i.constructor('M.b'))
        self.rejected(i.admit(0,first,second))
    def test_50_malformed_fields_rejected(self):
        c=i.constructor('M.c',{'kind':'recursive','typ':U})
        self.rejected(i.admit(0,i.family('M','T',c)))
    def test_51_malformed_family_level(self):
        f=i.nat();f['level']=999
        self.rejected(i.admit(0,f))
    def test_52_missing_families_rejected(self):
        self.rejected(i.admit(0))
    def test_53_nonexhaustive_empty_arms_positive_for_empty(self):
        f=i.family('M','Empty')
        t=i.fold('M.Empty',U,v(0))
        s=self.session([i.admit(0,f),b.submit(1,b.declaration('M','escape',b.pi(g('M.Empty'),U),b.lam(g('M.Empty'),t)))])
        self.assertEqual(s[1]['revision'],2,s)
    def test_54_can_use_new_family_type_in_old_module(self):
        s=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('N','one',g('M.ℕ'),i.numeral(1)))])
        self.assertEqual(s[1]['revision'],2,s)
    def test_55_constructor_name_collision_with_old_definition(self):
        s=self.session([b.submit(0,b.declaration('M','zero',U,S)),i.admit(1,i.nat())])
        self.assertEqual(s[1]['status'],'REJECTED')
    def test_56_inductives_inspection_readonly(self):
        s=self.session([i.admit(0,i.nat()),i.inspect(),b.inspect()])
        self.assertEqual(s[1]['revision'],s[2]['revision'])
    def test_57_fold_not_permitted_before_inductive_admission(self):
        t=self.folded(0)
        self.rejected(b.submit(0,b.declaration('M','bad',U,t)))
    def test_58_inductive_identity_reuse_prevented(self):
        s=self.session([i.admit(0,i.nat()),i.admit(1,i.nat())]);self.assertEqual(s[1]['status'],'REJECTED')
    def test_59_fold_branches_reversed_are_extensional(self):
        t=i.fold('M.ℕ',U,i.numeral(4),('M.suc',b.lam(U,v(0))),('M.zero',S))
        s=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','proof',b.eq(U,t,S),b.refl(U,S)))])
        self.assertEqual(s[1]['revision'],2,s)
    def test_60_reject_unknown_fold_arm(self):
        t=i.fold('M.ℕ',U,i.numeral(0),('M.zero',S),('M.extra',b.lam(U,v(0))))
        s=self.session([i.admit(0,i.nat()),b.submit(1,b.declaration('M','bad',U,t))]);self.assertEqual(s[1]['status'],'REJECTED')

if __name__=='__main__':unittest.main()
