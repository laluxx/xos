"""Actual C++ process tests: owned snapshots, stale revisions, rollback and review.

All admissions are session-local. Tests intentionally never set trusted=true.
"""
from __future__ import annotations
import copy
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
import cycle60_native_hir_bridge as c60
import cycle61_session_bridge as bridge
import test_cycle57_agda_module_fusion as fixture
import cycle54_agda_scope_graph_reference as graphref
from test_cycle59_agda_typed_hir import applied_graph

ROOT=Path(__file__).resolve().parent.parent
BUILD=ROOT/'Syntax/Agda/native/build_session.sh'
GOOD=(ROOT/'tests/fixtures/Cycle59-Good.agda').read_text(encoding='utf-8')
APPLICATION='module Applied = Algebra.Identity A x'
Z={'tag':'Sort','level':0}
V0={'tag':'Var','index':0}
V1={'tag':'Var','index':1}
STAR={'tag':'Star'}
UNIT={'tag':'Unit'}

def decl(name='newWitness',typ=V1,body=V0,owner='Algebra.Identity'):
    return bridge.declaration(owner, owner+'.'+name,typ,body)

class SessionTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory(prefix='monad-cycle61-')
        cls.bin=Path(cls.tmp.name)/'native-session'
        r=subprocess.run([str(BUILD),str(cls.bin)],capture_output=True,text=True,timeout=60)
        if r.returncode:raise AssertionError(r.stderr)
        cls.bundle=c60.bundle(GOOD,graphref.ScopeGraph(fixture.REG))
        cls.application=c60.bundle(APPLICATION,applied_graph())
        cls.bootstrap=Path(cls.tmp.name)/'bootstrap.json'
        cls.bootstrap.write_text(bridge.canonical(bridge.bootstrap(cls.bundle)),encoding='utf-8')
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def session(self, requests, bootstrap=None):
        if bootstrap is None:bootstrap=self.bootstrap
        encoded=''.join(bridge.canonical(x)+'\n' if not isinstance(x,str) else x+'\n' for x in requests)
        run=subprocess.run([str(self.bin),str(bootstrap)],input=encoded,text=True,capture_output=True,timeout=9)
        return run, [json.loads(x) for x in run.stdout.splitlines()]
    def accepted(self,reqs):
        r,results=self.session(reqs)
        self.assertEqual(r.returncode,0,r.stderr)
        self.assertEqual(len(results),len(reqs),r.stdout)
        return results
    def test_01_inspect_snapshot(self):
        r=self.accepted([bridge.inspect()])[0]
        self.assertEqual(r['modules'],2);self.assertEqual(r['revision'],0)
        self.assertEqual(r['publication'],'NONE');self.assertFalse(r['trusted'])
    def test_02_inherited_good_hir(self):
        r=self.accepted([bridge.review(self.bundle)])[0]
        self.assertEqual(r['checked_declarations'],4)
        self.assertEqual(r['status'],'NATIVE_SESSION_RECHECKED_NOT_MONADC')
    def test_03_inherited_application(self):
        r=self.accepted([bridge.review(self.application)])[0]
        self.assertEqual(r['checked_applications'],1)
    def test_04_review_is_pure(self):
        a,b,c=self.accepted([bridge.inspect(),bridge.review(self.bundle),bridge.inspect()])
        self.assertEqual(a,c)
        self.assertEqual(b['revision'],0)
    def test_05_admit_checked_declaration(self):
        a,b=self.accepted([bridge.submit(0,declarations=[decl()]),bridge.inspect()])
        self.assertEqual(a['status'],'SESSION_LOCAL_ADMITTED_NOT_MONADC')
        self.assertEqual(a['publication'],'SESSION_LOCAL_ONLY')
        self.assertFalse(a['trusted']);self.assertEqual(b['revision'],1)
        self.assertEqual(b['declarations'],7)
    def test_06_commit_exact_batch(self):
        out=self.accepted([bridge.submit(0,declarations=[decl('one'),decl('two')]),bridge.inspect()])
        self.assertEqual(out[0]['admitted_declarations'],2)
        self.assertEqual(out[1]['declarations'],8)
    def test_07_repeat_origin_rejected(self):
        out=self.accepted([bridge.submit(0,declarations=[decl()]),bridge.submit(1,declarations=[decl()]),bridge.inspect()])
        self.assertEqual(out[1]['status'],'REJECTED');self.assertEqual(out[2]['revision'],1)
    def test_08_stale_revision_rejected(self):
        out=self.accepted([bridge.submit(0,declarations=[decl()]),bridge.submit(0,declarations=[decl('other')]),bridge.inspect()])
        self.assertEqual(out[1]['status'],'REJECTED');self.assertEqual(out[2]['declarations'],7)
    def test_09_rollback_last_bad(self):
        out=self.accepted([bridge.submit(0,declarations=[decl(),decl('wrong',V1,STAR)]),bridge.inspect()])
        self.assertEqual(out[0]['status'],'REJECTED');self.assertEqual(out[1]['revision'],0)
        self.assertEqual(out[1]['declarations'],6)
    def test_10_good_after_bad(self):
        out=self.accepted([bridge.submit(0,declarations=[decl('wrong',V1,STAR)]),bridge.submit(0,declarations=[decl()])])
        self.assertEqual(out[0]['status'],'REJECTED');self.assertEqual(out[1]['revision'],1)
    def test_11_review_then_admit_atomic(self):
        out=self.accepted([bridge.submit(0,hir=self.bundle['hir'],declarations=[decl()])])[0]
        self.assertEqual(out['checked_declarations'],4);self.assertEqual(out['admitted_declarations'],1)
    def test_12_review_failure_aborts_batch(self):
        bad=copy.deepcopy(self.bundle['hir']);bad['nodes'][0]['term']=UNIT
        out=self.accepted([bridge.submit(0,hir=bad,declarations=[decl()]),bridge.inspect()])
        self.assertEqual(out[0]['status'],'REJECTED');self.assertEqual(out[1]['declarations'],6)
    def test_13_context_dependent_body(self):
        out=self.accepted([bridge.submit(0,declarations=[decl(typ=V1,body=V0)])])[0]
        self.assertEqual(out['status'],'SESSION_LOCAL_ADMITTED_NOT_MONADC')
    def test_14_dependently_illtyped(self):
        out=self.accepted([bridge.submit(0,declarations=[decl(typ=V1,body=V1)])])[0]
        self.assertEqual(out['status'],'REJECTED')
    def test_15_reject_postulate(self):
        d=decl();d['body']=None
        self.assertEqual(self.accepted([bridge.submit(0,declarations=[d])])[0]['status'],'REJECTED')
    def test_16_reject_unknown_module(self):
        self.assertEqual(self.accepted([bridge.submit(0,declarations=[decl(owner='Unknown')])])[0]['status'],'REJECTED')
    def test_17_reject_origin_escape(self):
        d=decl();d['origin']='Other.foo'
        self.assertEqual(self.accepted([bridge.submit(0,declarations=[d])])[0]['status'],'REJECTED')
    def test_18_reject_duplicate_in_batch(self):
        self.assertEqual(self.accepted([bridge.submit(0,declarations=[decl(),decl()])])[0]['status'],'REJECTED')
    def test_19_forbid_forged_registry_in_request(self):
        req=bridge.review(self.bundle);req['registry']=self.bundle['registry']
        self.assertEqual(self.accepted([req])[0]['status'],'REJECTED')
    def test_20_forbid_forged_trust_token(self):
        req=bridge.review(self.bundle);req['trusted']=True
        self.assertEqual(self.accepted([req])[0]['status'],'REJECTED')
    def test_21_forged_metadata(self):
        req=bridge.review(self.bundle);req['hir']['nodes'][0]['origin']='Foreign.fake'
        self.assertEqual(self.accepted([req])[0]['status'],'REJECTED')
    def test_22_forged_binder(self):
        req=bridge.review(self.bundle);req['hir']['nodes'][0]['binders'][0]['typ']=UNIT
        self.assertEqual(self.accepted([req])[0]['status'],'REJECTED')
    def test_23_malformed_json(self):
        out=self.accepted(['{"schema":',bridge.inspect()])
        self.assertEqual(out[0]['status'],'REJECTED');self.assertEqual(out[1]['status'],'SESSION_SNAPSHOT_NOT_MONADC')
    def test_24_unknown_operation(self):
        self.assertEqual(self.accepted([{'schema':bridge.PROTOCOL,'op':'reset'}])[0]['status'],'REJECTED')
    def test_25_empty_batch(self):
        self.assertEqual(self.accepted([bridge.submit(0)])[0]['status'],'REJECTED')
    def test_26_neg_revision(self):
        req=bridge.submit(0,declarations=[decl()]);req['expected_revision']=-1
        self.assertEqual(self.accepted([req])[0]['status'],'REJECTED')
    def test_27_revision_bool(self):
        req=bridge.submit(0,declarations=[decl()]);req['expected_revision']=True
        self.assertEqual(self.accepted([req])[0]['status'],'REJECTED')
    def test_28_extra_decl_field(self):
        d=decl();d['certificate']='fake'
        self.assertEqual(self.accepted([bridge.submit(0,declarations=[d])])[0]['status'],'REJECTED')
    def test_29_nonmatching_revision_after_failed(self):
        out=self.accepted([bridge.submit(0,declarations=[decl(typ=V1,body=STAR)]),bridge.submit(1,declarations=[decl()])])
        self.assertEqual([o['status'] for o in out],['REJECTED','REJECTED'])
    def test_30_check_new_declaration_in_same_session(self):
        node=copy.deepcopy(self.bundle['hir']['nodes'][0]);node['origin']='Algebra.Identity.newWitness';node['term']=V1;node['typ']=V1
        copy1=copy.deepcopy(node);copy1['kind']='body';copy1['term']=V0;copy1['typ']=V0
        unit=copy.deepcopy(self.bundle['hir']);unit['nodes']=[node,copy1]
        out=self.accepted([bridge.submit(0,declarations=[decl()]),bridge.submit(1,hir=unit),bridge.inspect()])
        self.assertEqual(out[1]['checked_declarations'],2);self.assertEqual(out[2]['revision'],1)
    def test_31_no_hir_proof_claim(self):
        req=bridge.review(self.bundle);req['hir']['nodes'][0]['frozen']={'tag':'Star'}
        self.assertEqual(self.accepted([req])[0]['status'],'REJECTED')
    def test_32_bootstrap_invalid(self):
        with tempfile.TemporaryDirectory(dir=self.tmp.name) as tmp:
            file=Path(tmp)/'bootstrap.json';file.write_text('{"registry":[]}',encoding='utf8')
            r,out=self.session([bridge.inspect()],file)
            self.assertNotEqual(r.returncode,0);self.assertEqual(out,[])
    def test_33_bootstrap_dishonest_body(self):
        boot=bridge.bootstrap(self.bundle)
        boot['registry'][0]['exports'][0]['body']=STAR
        with tempfile.TemporaryDirectory(dir=self.tmp.name) as tmp:
            file=Path(tmp)/'bootstrap.json';file.write_text(bridge.canonical(boot),encoding='utf8')
            r,out=self.session([bridge.inspect()],file)
            self.assertNotEqual(r.returncode,0);self.assertEqual(out,[])
    def test_34_oversized_batch(self):
        ds=[decl(str(i)) for i in range(65)]
        self.assertEqual(self.accepted([bridge.submit(0,declarations=ds)])[0]['status'],'REJECTED')
    def test_35_publication_not_persistent(self):
        self.accepted([bridge.submit(0,declarations=[decl()])])
        self.assertEqual(self.accepted([bridge.inspect()])[0]['revision'],0)
    def test_36_identical_replay_deterministic(self):
        a=self.accepted([bridge.review(self.bundle)])[0]
        b=self.accepted([bridge.review(self.bundle)])[0]
        self.assertEqual(a,b)
    def test_37_zero_latency_empty_source(self):
        self.assertEqual(self.accepted([bridge.inspect()])[0]['modules'],2)
    def test_38_session_survives_rejection(self):
        out=self.accepted([{'schema':bridge.PROTOCOL,'op':'inject','registry':[]},bridge.review(self.bundle)])
        self.assertEqual(out[0]['status'],'REJECTED');self.assertEqual(out[1]['checked_nodes'],4)
    def test_39_no_reexport_from_client(self):
        d=decl();d['origin']='Algebra.Identity.Nested.chosen'
        self.assertEqual(self.accepted([bridge.submit(0,declarations=[d])])[0]['status'],'REJECTED')
    def test_40_transactional_across_modules(self):
        d1=decl('outer');d2=decl('nested',typ=V1,body=V0,owner='Algebra.Identity.Nested')
        # Nested's fourth binder is equality, hence outer x isn't index 0.
        out=self.accepted([bridge.submit(0,declarations=[d1,d2]),bridge.inspect()])
        self.assertEqual(out[0]['status'],'REJECTED');self.assertEqual(out[1]['declarations'],6)

if __name__=='__main__':unittest.main()
