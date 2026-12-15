"""Cycle 60 independent native checker, adversarial HIR and substitution tests.

A successful native standalone review has *no* production monadc proof authority.
The frozen signature is intentionally part of the UNAUTHENTICATED input.
"""
from __future__ import annotations
from copy import deepcopy
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

import cycle60_native_hir_bridge as bridge
import cycle59_agda_typed_hir_reference as h
import cycle54_agda_scope_graph_reference as g
import test_cycle57_agda_module_fusion as f
from test_cycle59_agda_typed_hir import applied_graph

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / 'Syntax/Agda/native/build.sh'
GOOD = (ROOT / 'tests/fixtures/Cycle59-Good.agda').read_text(encoding='utf-8')
APPLICATION = 'module Applied = Algebra.Identity A x'


def test_unit(kind, **args):
    return {'tag': kind, **args}

def v(i):return test_unit('Var', index=i)
def universe(i):return test_unit('Sort', level=i)
def unit():return test_unit('Unit')
def star():return test_unit('Star')
def identity(ty, a, b):return test_unit('Id', ty=ty, left=a, right=b)
def refl(ty, a):return test_unit('Refl', ty=ty, value=a)
def pi(a,b):return test_unit('Pi',domain=a,codomain=b)
def lam(a,b):return test_unit('Lam',domain=a,body=b)
def app(a,b):return test_unit('App',function=a,argument=b)
def sigma(a,b):return test_unit('Sigma',domain=a,codomain=b)
def pair(a,b,ty):return test_unit('Pair',first=a,second=b,sigma=ty)
def fst(a):return test_unit('Fst',pair=a)
def snd(a):return test_unit('Snd',pair=a)


def synthetic(typ, body, context=()):
    source='0'*64
    binders=[{'name':'p'+str(i), 'identity':f'Synthetic#parameter{i}', 'typ':ty}
             for i,ty in enumerate(context)]
    decl=[{'kind':kind,'owner':'Synthetic','origin':'Synthetic.witness',
           'span':[1,1,4], 'binders':binders,'term':term,'typ':expected,
           'frozen':None,'source_context':[],'target_context':[],
           'arguments':[],'scope_revision':source}
          for kind,term,expected in [('signature',typ,typ),('body',body,body)]]
    return {'schema':bridge.SCHEMA,
            'hir':{'schema':h.VERSION,'source_sha256':source,'registry_sha256':source,
                   'base_revision':source,'result_revision':source,'digest':source,
                   'nodes':decl},
            'registry':[{'path':'Synthetic',
                         'parameters':[{'name':'p'+str(i),'typ':ty} for i,ty in enumerate(context)],
                         'exports':[{'kind':'name','origin':'Synthetic.witness','typ':typ,'body':body}]}]}

class NativeKernel(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dir=tempfile.TemporaryDirectory(prefix='monad-cycle60-')
        cls.binary=Path(cls.dir.name)/'native-kernel'
        completed=subprocess.run([str(BUILD),str(cls.binary)],capture_output=True,text=True,timeout=35)
        if completed.returncode:raise AssertionError('native compiler build failed: '+completed.stderr)
        cls.good=bridge.bundle(GOOD,g.ScopeGraph(f.REG))
        cls.application=bridge.bundle(APPLICATION,applied_graph())
    @classmethod
    def tearDownClass(cls):cls.dir.cleanup()
    def run_payload(self,payload,accepted=True):
        with tempfile.TemporaryDirectory(dir=self.dir.name) as tmp:
            path=Path(tmp)/'candidate.json'
            content=payload if isinstance(payload,str) else json.dumps(payload,ensure_ascii=False,separators=(',',':'))
            path.write_text(content,encoding='utf-8')
            p=subprocess.run([str(self.binary),str(path)],capture_output=True,text=True,timeout=7)
        if accepted:
            self.assertEqual(p.returncode,0, p.stderr)
            result=json.loads(p.stdout)
            self.assertFalse(result['trusted'])
            self.assertEqual(result['publication'],'NONE')
            self.assertEqual(result['status'],'NATIVE_STANDALONE_RECHECKED_NOT_MONADC')
            return result
        self.assertNotEqual(p.returncode,0,p.stdout)
        self.assertEqual(p.stdout,'', 'failure cannot publish even a native observation')
        self.assertIn('REJECTED',p.stderr)
    def test_01_real_unicode_nested_module(self):self.assertEqual(self.run_payload(self.good)['checked_declarations'],4)
    def test_02_real_module_application(self):self.assertEqual(self.run_payload(self.application)['checked_applications'],1)
    def test_03_no_proof_authority(self):self.assertFalse(self.run_payload(self.good)['trusted'])
    def test_04_atomic_valid(self):self.assertEqual(self.run_payload(self.good)['checked_nodes'],4)
    def test_05_deterministic(self):self.assertEqual(self.run_payload(self.good),self.run_payload(self.good))
    def test_06_wrong_origin(self):
        p=deepcopy(self.good);p['hir']['nodes'][0]['origin']='Synthetic.fake';self.run_payload(p,False)
    def test_07_wrong_binder_type(self):
        p=deepcopy(self.good);p['hir']['nodes'][0]['binders'][0]['typ']=unit();self.run_payload(p,False)
    def test_08_wrong_binder_name(self):
        p=deepcopy(self.good);p['hir']['nodes'][0]['binders'][0]['name']='forged';self.run_payload(p,False)
    def test_09_wrong_binder_identity(self):
        p=deepcopy(self.good);p['hir']['nodes'][0]['binders'][0]['identity']='forged';self.run_payload(p,False)
    def test_10_wrong_declared_type(self):
        p=deepcopy(self.good);p['hir']['nodes'][0]['typ']=unit();self.run_payload(p,False)
    def test_11_wrong_body(self):
        p=deepcopy(self.good);p['hir']['nodes'][1]['term']=star();self.run_payload(p,False)
    def test_12_atomic_last_node_bad(self):
        p=deepcopy(self.good);p['hir']['nodes'][-1]['term']=star();self.run_payload(p,False)
    def test_13_rogue_expression(self):
        p=deepcopy(self.good);p['hir']['nodes'][1]['term']={'tag':'Coerce','proof':'trusted'};self.run_payload(p,False)
    def test_14_application_wrong_target(self):
        p=deepcopy(self.application);p['hir']['nodes'][0]['target_context']=[];self.run_payload(p,False)
    def test_15_application_swapped_arguments(self):
        p=deepcopy(self.application);p['hir']['nodes'][0]['arguments'].reverse();self.run_payload(p,False)
    def test_16_application_wrong_fibre(self):
        p=deepcopy(self.application);p['hir']['nodes'][0]['arguments'][1]=star();self.run_payload(p,False)
    def test_17_application_wrong_source(self):
        p=deepcopy(self.application);p['hir']['nodes'][0]['source_context']=[unit()];self.run_payload(p,False)
    def test_18_application_carries_proof(self):
        p=deepcopy(self.application);p['hir']['nodes'][0]['term']=star();self.run_payload(p,False)
    def test_19_missing_registry(self):
        p=deepcopy(self.good);p['registry']=[];self.run_payload(p,False)
    def test_20_inconsistent_registry_type(self):
        p=deepcopy(self.good);p['registry'][0]['exports'][0]['typ']=unit();self.run_payload(p,False)
    def test_21_duplicate_registry_path(self):
        p=deepcopy(self.good);p['registry'].append(p['registry'][0]);self.run_payload(p,False)
    def test_22_untrusted_schema(self):
        p=deepcopy(self.good);p['schema']='proof.certificate';self.run_payload(p,False)
    def test_23_untrusted_hir_schema(self):
        p=deepcopy(self.good);p['hir']['schema']='v0';self.run_payload(p,False)
    def test_24_extra_authority_field(self):
        p=deepcopy(self.good);p['hir']['certificate']='true';self.run_payload(p,False)
    def test_25_duplicate_wire_key(self):self.run_payload('{"schema":0,"schema":1}',False)
    def test_26_nonfinite_json(self):self.run_payload('{"schema":NaN}',False)
    def test_27_oversized_wire(self):self.run_payload(' '*1048577,False)
    def test_28_oversized_hash(self):
        p=deepcopy(self.good);p['hir']['digest']='x';self.run_payload(p,False)
    def test_29_empty_module(self):
        p=deepcopy(self.good);p['hir']['nodes'][0]['owner']='';self.run_payload(p,False)
    def test_30_decl_as_scope(self):
        p=deepcopy(self.good);p['hir']['nodes'][0]['kind']='scope';self.run_payload(p,False)
    def test_31_closed_unit(self):self.run_payload(synthetic(unit(),star()))
    def test_32_closed_identity(self):self.run_payload(synthetic(identity(unit(),star(),star()),refl(unit(),star())))
    def test_33_universe_reflexivity(self):self.run_payload(synthetic(identity(universe(0),unit(),unit()),refl(universe(0),unit())))
    def test_34_dependent_lambda(self):self.run_payload(synthetic(pi(universe(0),pi(v(0),v(1))),lam(universe(0),lam(v(0),v(0)))))
    def test_35_dependent_pair(self):self.run_payload(synthetic(sigma(unit(),unit()),pair(star(),star(),sigma(unit(),unit()))))
    def test_36_beta_conversion(self):self.run_payload(synthetic(unit(),app(lam(unit(),v(0)),star())))
    def test_37_sigma_fst(self):self.run_payload(synthetic(unit(),fst(pair(star(),star(),sigma(unit(),unit())))))
    def test_38_sigma_snd(self):self.run_payload(synthetic(unit(),snd(pair(star(),star(),sigma(unit(),unit())))))
    def test_39_let_zeta(self):self.run_payload(synthetic(unit(),test_unit('Let',ty=unit(),value=star(),body=v(0))))
    def test_40_annotation(self):self.run_payload(synthetic(unit(),test_unit('Ann',term=star(),ty=unit())))
    def test_41_open_dependent_binder(self):self.run_payload(synthetic(v(1),v(0),(universe(0),v(0))))
    def test_42_wrong_fibre_rejected(self):self.run_payload(synthetic(v(1),star(),(universe(0),v(0))),False)
    def test_43_illscoped_debruijn(self):self.run_payload(synthetic(unit(),v(0)),False)
    def test_44_invalid_universe(self):self.run_payload(synthetic(universe(1025),universe(1024)),False)
    def test_45_type_not_in_universe(self):self.run_payload(synthetic(star(),star()),False)
    def test_46_no_type_in_type(self):self.run_payload(synthetic(universe(0),universe(0)),False)
    def test_47_bad_refl_endpoint(self):self.run_payload(synthetic(identity(unit(),star(),star()),refl(universe(0),unit())),False)
    def test_48_bad_application_type(self):self.run_payload(synthetic(unit(),app(star(),star())),False)
    def test_49_invalid_pair_sigma(self):self.run_payload(synthetic(unit(),pair(star(),star(),unit())),False)
    def test_50_nonneutral_J(self):
        motive=unit()
        j=test_unit('J',ty=unit(),anchor=star(),motive=motive,base=star(),target=star(),path=refl(unit(),star()))
        self.run_payload(synthetic(unit(),j))
    def test_51_J_inconsistent_motive(self):
        j=test_unit('J',ty=unit(),anchor=star(),motive=identity(unit(),v(1),v(1)),base=star(),target=star(),path=refl(unit(),star()))
        self.run_payload(synthetic(unit(),j),False)
    def test_52_duplicate_object_nested(self):self.run_payload('{"schema":"x","hir":{"schema":1,"schema":2}}',False)
    def test_53_surrogate_reject(self):self.run_payload('"\\uD800"',False)
    def test_54_bool_index_reject(self):
        p=deepcopy(self.good);p['hir']['nodes'][1]['term']={'tag':'Var','index':True};self.run_payload(p,False)
    def test_55_negative_index_reject(self):
        p=deepcopy(self.good);p['hir']['nodes'][1]['term']={'tag':'Var','index':-1};self.run_payload(p,False)

    def test_56_open_J_motive_under_two_binders(self):
        ctx=(universe(0),v(0),v(1),identity(v(2),v(1),v(0)))
        j=test_unit('J',ty=v(3),anchor=v(2),motive=v(5),base=v(2),target=v(1),path=v(0))
        self.run_payload(synthetic(v(3),j,ctx))
    def test_57_open_J_captured_motive(self):
        ctx=(universe(0),v(0),v(1),identity(v(2),v(1),v(0)))
        j=test_unit('J',ty=v(3),anchor=v(2),motive=v(4),base=v(2),target=v(1),path=v(0))
        self.run_payload(synthetic(v(3),j,ctx),False)
    def test_58_sigma_type_dependent(self):
        st=sigma(universe(0),v(0))
        self.run_payload(synthetic(st,pair(unit(),star(),st)))
    def test_59_sigma_dependent_second_projection(self):
        st=sigma(universe(0),v(0))
        self.run_payload(synthetic(unit(),snd(pair(unit(),star(),st))))
    def test_60_lambda_dependent_application(self):
        fun=lam(universe(0),lam(v(0),v(0)))
        self.run_payload(synthetic(unit(),app(app(fun,unit()),star())))
    def test_61_lam_capture_wrong_index(self):
        self.run_payload(synthetic(pi(unit(),unit()),lam(unit(),v(1))),False)
    def test_62_arity_0_registry(self):
        p=deepcopy(self.good);p['registry'][0]['parameters']=[];self.run_payload(p,False)
    def test_63_forged_source_context(self):
        p=deepcopy(self.application);p['hir']['nodes'][0]['source_context'][0]=unit();self.run_payload(p,False)

if __name__=='__main__':unittest.main()
