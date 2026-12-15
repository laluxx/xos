"""Native property and adversarial tests for global references / dependency DAG.

These invoke the independently compiled C++17 kernel. No Python checker is
called for the admitted terms. All responses remain NOT_MONADC observations.
"""
from __future__ import annotations
import copy
import json
import subprocess
import tempfile
import unittest
from pathlib import Path
import cycle62_global_bridge as b

ROOT=Path(__file__).resolve().parent.parent
CXX=ROOT/'Syntax/Agda/native/build_session.sh'
U=b.UNIT; S=b.STAR; v=b.var; g=b.glob

class NativeGlobalTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp=tempfile.TemporaryDirectory(prefix='monad-cycle62-')
        cls.exe=Path(cls.temp.name)/'kernel'
        build=subprocess.run([str(CXX),str(cls.exe)],capture_output=True,text=True,timeout=65)
        if build.returncode:raise AssertionError(build.stderr)
        cls.minimal=b.bootstrap(b.module('M'),b.module('Other'),b.module('P',[
            {'name':'A','typ':b.sort()}, {'name':'x','typ':v(0)}],
            [{'kind':'name','origin':'P.same','typ':v(1),'body':v(0)}]))
    @classmethod
    def tearDownClass(cls):cls.temp.cleanup()
    def session(self, requests, bootstrap=None):
        if bootstrap is None:bootstrap=self.minimal
        path=Path(self.temp.name)/'bootstrap-test.json'
        path.write_text(b.canonical(bootstrap),encoding='utf-8')
        data=''.join((b.canonical(r) if not isinstance(r,str) else r)+'\n' for r in requests)
        p=subprocess.run([str(self.exe),str(path)],input=data,text=True,capture_output=True,timeout=15)
        self.assertEqual(p.returncode,0,p.stderr)
        responses=[json.loads(line) for line in p.stdout.splitlines()]
        self.assertEqual(len(responses),len(requests))
        return responses
    def status(self,*reqs):return [x['status'] for x in self.session(reqs)]
    def good(self,req):
        result=self.session([req])[0]
        self.assertEqual(result['status'],'SESSION_LOCAL_ADMITTED_NOT_MONADC',result)
        self.assertFalse(result['trusted'])
        return result
    def bad(self,req,bootstrap=None):
        result=self.session([req],bootstrap=bootstrap)[0]
        self.assertEqual(result['status'],'REJECTED',result)
        self.assertEqual(result['publication'],'NONE')
        return result

    def test_01_inspect_legacy(self):
        r=self.session([b.inspect()])[0];self.assertEqual(r['revision'],0)
        self.assertEqual(r['modules'],3);self.assertFalse(r['trusted'])
    def test_02_seeded_global_dependent(self):
        a=b.app(b.app(g('P.same'),U),S)
        self.good(b.submit(0,b.declaration('M','fromP',U,a)))
    def test_03_seeded_wrong_argument(self):
        self.bad(b.submit(0,b.declaration('M','wrong',U,b.app(g('P.same'),S))))
    def test_04_seeded_unapplied_constant_is_function(self):
        self.good(b.submit(0,b.declaration('M','callable',b.pi(b.sort(),b.pi(v(0),v(1))),g('P.same'))))
    def test_05_reference_not_a_certificate(self):
        r=self.good(b.submit(0,b.declaration('M','copy',b.pi(b.sort(),b.pi(v(0),v(1))),g('P.same'))))
        self.assertEqual(r['publication'],'SESSION_LOCAL_ONLY')
    def test_06_new_global_used_in_next_revision(self):
        x,y=self.session([b.submit(0,b.declaration('M','base',U,S)),
            b.submit(1,b.declaration('M','copy',U,g('M.base')))])
        self.assertEqual([x['revision'],y['revision']],[1,2])
    def test_07_global_in_one_transaction(self):
        self.good(b.submit(0,b.declaration('M','base',U,S),b.declaration('M','copy',U,g('M.base'))))
    def test_08_forward_reference_rejected(self):
        self.bad(b.submit(0,b.declaration('M','copy',U,g('M.base')),b.declaration('M','base',U,S)))
    def test_09_self_reference_rejected(self):
        self.bad(b.submit(0,b.declaration('M','loop',U,g('M.loop'))))
    def test_10_mutual_cycle_rejected(self):
        self.bad(b.submit(0,b.declaration('M','a',U,g('M.b')),b.declaration('M','b',U,g('M.a'))))
    def test_11_forward_from_type_rejected(self):
        self.bad(b.submit(0,b.declaration('M','x',g('M.ty'),S),b.declaration('M','ty',b.sort(),U)))
    def test_12_unknown_global_rejected(self):
        self.bad(b.submit(0,b.declaration('M','x',U,g('Nonexistent.global'))))
    def test_13_reject_malformed_global_shape(self):
        bad={**g('P.same'),'hint':'trusted'}
        self.bad(b.submit(0,b.declaration('M','x',U,bad)))
    def test_14_reject_number_origin(self):
        self.bad(b.submit(0,b.declaration('M','x',U,b.node('Global',origin=9))))
    def test_15_reject_empty_origin(self):
        self.bad(b.submit(0,b.declaration('M','x',U,g(''))))
    def test_16_scope_requires_native_session(self):
        bad=b.submit(0,b.declaration('M','x',U,g('M.fake')))
        self.bad(bad)
    def test_17_cross_module_global(self):
        self.good(b.submit(0,b.declaration('M','value',U,S),b.declaration('Other','external',U,g('M.value'))))
    def test_18_duplicate_identical_global_rejected(self):
        self.bad(b.submit(0,b.declaration('M','val',U,S),b.declaration('M','val',U,S)))
    def test_19_dag_contains_direct_dependencies(self):
        r=self.session([b.submit(0,b.declaration('M','a',U,S),b.declaration('M','b',U,g('M.a'))),b.dependencies()])[1]
        self.assertEqual(r['status'],'SESSION_GLOBAL_DAG_NOT_MONADC')
        byname={x['origin']:x for x in r['globals']}
        self.assertEqual(byname['M.b']['dependencies'],['M.a'])
        self.assertEqual(byname['M.a']['dependencies'],[])
    def test_20_dag_is_non_mutating(self):
        x,y=self.session([b.inspect(),b.dependencies()]);self.assertEqual(x['revision'],y['revision'])
    def test_21_dag_preserves_only_successful(self):
        x,y,z=self.session([b.submit(0,b.declaration('M','good',U,S),b.declaration('M','bad',U,g('M.bad'))),b.dependencies(),b.inspect()])
        self.assertEqual(x['status'],'REJECTED')
        self.assertNotIn('M.good',[n['origin'] for n in y['globals']]);self.assertEqual(z['revision'],0)
    def test_22_success_after_rejection(self):
        x,y=self.session([b.submit(0,b.declaration('M','bad',U,g('M.bad'))),b.submit(0,b.declaration('M','good',U,S))])
        self.assertEqual([x['status'],y['revision']],['REJECTED',1])
    def test_23_opaque_global_still_usable(self):
        self.good(b.submit(0,b.declaration('M','hidden',U,S,'opaque'),b.declaration('M','copy',U,g('M.hidden'))))
    def test_24_transparent_unfolding_proves_equality(self):
        self.good(b.submit(0,b.declaration('M','transparent',U,S,'transparent'),
            b.declaration('M','eq',b.eq(U,g('M.transparent'),S),b.refl(U,S))))
    def test_25_opaque_unfolding_not_available(self):
        self.bad(b.submit(0,b.declaration('M','hidden',U,S,'opaque'),
            b.declaration('M','eq',b.eq(U,g('M.hidden'),S),b.refl(U,S))))
    def test_26_opaque_reflexivity(self):
        self.good(b.submit(0,b.declaration('M','hidden',U,S,'opaque'),
            b.declaration('M','eq',b.eq(U,g('M.hidden'),g('M.hidden')),b.refl(U,g('M.hidden')))))
    def test_27_opaque_alias_composes(self):
        self.good(b.submit(0,b.declaration('M','hidden',U,S,'opaque'),b.declaration('M','alias',U,g('M.hidden'))))
    def test_28_opaque_alias_not_convertible_to_body(self):
        self.bad(b.submit(0,b.declaration('M','hidden',U,S,'opaque'),b.declaration('M','alias',U,g('M.hidden')),
            b.declaration('M','proof',b.eq(U,g('M.alias'),S),b.refl(U,S))))
    def test_29_default_policy_transparent(self):
        self.good(b.submit(0,b.declaration('M','default',U,S),
            b.declaration('M','proof',b.eq(U,g('M.default'),S),b.refl(U,S))))
    def test_30_invalid_policy(self):
        self.bad(b.submit(0,b.declaration('M','bad',U,S,'erase-all')))
    def test_31_policy_wrong_type(self):
        d=b.declaration('M','bad',U,S);d['transparency']=True;self.bad(b.submit(0,d))
    def test_32_fake_certificate(self):
        d=b.declaration('M','bad',U,S);d['certificate']='PROVED';self.bad(b.submit(0,d))
    def test_33_forged_bootstrap_in_request(self):
        q=b.submit(0,b.declaration('M','v',U,S));q['registry']=self.minimal['registry'];self.bad(q)
    def test_34_forged_authority_in_global(self):
        q=b.submit(0,b.declaration('M','v',U,dict(**g('P.same'),trusted=True)));self.bad(q)
    def test_35_invalid_output_type(self):
        self.bad(b.submit(0,b.declaration('M','wrong',U,g('P.same'))))
    def test_36_missing_dependent_argument(self):
        self.bad(b.submit(0,b.declaration('M','wrong',U,b.app(g('P.same'),U))))
    def test_37_correct_dependent_argument(self):
        self.good(b.submit(0,b.declaration('M','valid',U,b.app(b.app(g('P.same'),U),S))))
    def test_38_incorrect_dependent_argument(self):
        self.bad(b.submit(0,b.declaration('M','invalid',U,b.app(b.app(g('P.same'),U),U))))
    def test_39_excess_dependent_argument(self):
        self.bad(b.submit(0,b.declaration('M','invalid',U,b.app(b.app(b.app(g('P.same'),U),S),S))))
    def test_40_globals_under_lambda(self):
        ty=b.pi(U,U);body=b.lam(U,g('M.base'))
        self.good(b.submit(0,b.declaration('M','base',U,S),b.declaration('M','f',ty,body)))
    def test_41_globals_under_let(self):
        self.good(b.submit(0,b.declaration('M','base',U,S),
            b.declaration('M','letvalue',U,b.node('Let',ty=U,value=g('M.base'),body=v(0)))))
    def test_42_globals_under_sigma(self):
        sigma=b.node('Sigma',domain=U,codomain=U)
        pair=b.node('Pair',first=S,second=g('M.base'),sigma=sigma)
        self.good(b.submit(0,b.declaration('M','base',U,S),b.declaration('M','pair',sigma,pair)))
    def test_43_local_type_reindexing(self):
        dep=b.app(b.app(g('P.same'),v(1)),v(0))
        self.good(b.submit(0,b.declaration('P','other',v(1),dep)))
    def test_44_local_type_wrong_reindex(self):
        dep=b.app(b.app(g('P.same'),v(0)),v(1))
        self.bad(b.submit(0,b.declaration('P','other',v(1),dep)))
    def test_45_local_type_lambda_closure(self):
        body=b.app(b.app(g('P.same'),v(1)),v(0))
        self.good(b.submit(0,b.declaration('P','other',v(1),body),
            b.declaration('M','useOther',U,b.app(b.app(g('P.other'),U),S))))
    def test_46_local_policy_opaque_closed_function(self):
        body=b.app(b.app(g('P.same'),v(1)),v(0))
        self.good(b.submit(0,b.declaration('P','other',v(1),body,'opaque'),
            b.declaration('M','useOther',U,b.app(b.app(g('P.other'),U),S))))
    def test_47_public_unicode_identity(self):
        self.good(b.submit(0,b.declaration('M','ι',U,S),b.declaration('Other','ψ',U,g('M.ι'))))
    def test_48_global_as_type_via_closed_alias(self):
        self.good(b.submit(0,b.declaration('M','T',b.sort(),U),b.declaration('M','value',g('M.T'),S)))
    def test_49_opaque_global_as_type_blocks_conversion(self):
        self.bad(b.submit(0,b.declaration('M','T',b.sort(),U,'opaque'),b.declaration('M','value',g('M.T'),S)))
    def test_50_dag_reports_policy(self):
        r=self.session([b.submit(0,b.declaration('M','t',U,S,'opaque')),
                        b.dependencies()])[1]
        self.assertEqual(next(x for x in r['globals'] if x['origin']=='M.t')['transparency'],'opaque')
    def test_51_no_stale_submit_after_globals(self):
        s=self.session([b.submit(0,b.declaration('M','base',U,S)),
                        b.submit(0,b.declaration('M','copy',U,g('M.base'))),b.inspect()])
        self.assertEqual(s[1]['status'],'REJECTED');self.assertEqual(s[2]['revision'],1)
    def test_52_no_global_in_bootstrap_with_no_body(self):
        boot=b.bootstrap(b.module('M',exports=[{'origin':'M.axiom','kind':'name','typ':U,'body':None}]))
        self.bad(b.submit(0,b.declaration('M','copy',U,g('M.axiom'))),bootstrap=boot)
    def test_53_dag_is_sorted(self):
        s=self.session([b.dependencies()])[0]
        self.assertEqual([x['origin'] for x in s['globals']],sorted(x['origin'] for x in s['globals']))
    def test_54_untrusted_registry_from_bootstrap_not_claimed(self):
        s=self.session([b.dependencies()])[0];self.assertFalse(s['trusted']);self.assertEqual(s['publication'],'NONE')
    def test_55_malformed_json_survives(self):
        s=self.session(['{"schema":',b.submit(0,b.declaration('M','value',U,S))])
        self.assertEqual(s[0]['status'],'REJECTED');self.assertEqual(s[1]['revision'],1)
    def test_56_dependency_inspection_unknown_fields(self):
        q=b.dependencies();q['trusted']=True;self.assertEqual(self.session([q])[0]['status'],'REJECTED')
    def test_57_review_after_declaration_can_see_new_globals(self):
        s=self.session([b.submit(0,b.declaration('M','first',U,S)),
                        b.submit(1,b.declaration('M','second',U,g('M.first'))),b.dependencies()])
        self.assertEqual(s[1]['revision'],2)
        self.assertEqual(next(x for x in s[2]['globals'] if x['origin']=='M.second')['dependencies'],['M.first'])
    def test_58_three_deep_dependency_chain(self):
        s=self.session([b.submit(0,b.declaration('M','a',U,S),b.declaration('M','b',U,g('M.a')),
                         b.declaration('M','c',U,g('M.b'))),b.dependencies()])
        self.assertEqual(s[0]['admitted_declarations'],3)
        edges={x['origin']:x['dependencies'] for x in s[1]['globals']}
        self.assertEqual(edges['M.c'],['M.b'])
    def test_59_cross_module_reject_wrong_owner(self):
        d=b.declaration('M','x',U,S);d['origin']='Other.x';self.bad(b.submit(0,d))
    def test_60_binder_level_overflow(self):
        self.bad(b.submit(0,b.declaration('M','x',b.sort(9999),U)))

if __name__=='__main__':unittest.main()
