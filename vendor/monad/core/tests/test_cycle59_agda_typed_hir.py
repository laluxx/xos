"""Cycle 59 typed-HIR adversarial acceptance/rejection tests; reference only."""
import json
import unittest
from dataclasses import replace

import scoped_kernel_reference as k
import cycle53_agda_modules_reference as m
import cycle54_agda_scope_graph_reference as g
import cycle56_agda_dependent_modules_reference as d
import cycle58_agda_source_elaboration_reference as s
import cycle59_agda_typed_hir_reference as h
import test_cycle57_agda_module_fusion as f
import test_cycle58_agda_source_elaboration as fixture
from test_cycle57_binder_fusion import EXAMPLES, GAMMA, S, T

REG=f.REG
BASE=g.ScopeGraph(REG)
ROOT=fixture.ROOT
APPLICATION='open module Applied = Algebra.Identity A x'

def applied_graph():
    return BASE.bind('A',k.Sort(0)).bind('x',k.Var(0))

def root():return h.propose(ROOT,BASE)

def applied():return h.propose(APPLICATION,applied_graph())

def resign(unit):return replace(unit,digest=h._fingerprint(unit))

def replace_node(unit,index=0,**changes):
    nodes=list(unit.nodes);nodes[index]=replace(nodes[index],**changes)
    return resign(replace(unit,nodes=tuple(nodes)))

class PositiveRequests(unittest.TestCase):
    def test_01_root_replayed(self):self.assertEqual(h.replay(root(),ROOT,BASE).checked_declarations,4)
    def test_02_nested_origin(self):self.assertEqual(root().nodes[-1].origin,'Algebra.Identity.Nested.witness')
    def test_03_nested_binders(self):self.assertEqual(len(root().nodes[-1].binders),4)
    def test_04_universe(self):self.assertEqual(root().nodes[0].binders[0].typ,k.Sort(0))
    def test_05_frozen_body(self):self.assertEqual(root().nodes[1].typ,k.Var(0))
    def test_06_scope_revisions(self):self.assertTrue(all(len(x.scope_revision)==64 for x in root().nodes))
    def test_07_schema(self):self.assertEqual(root().schema,h.VERSION)
    def test_08_deterministic(self):self.assertEqual(root(),root())
    def test_09_no_certificate(self):self.assertFalse(h.replay(root(),ROOT,BASE).trusted)
    def test_10_review_status(self):self.assertIn('NOT_KERNEL_AUTHORITY',h.replay(root(),ROOT,BASE).status)
    def test_11_nfc(self):self.assertEqual(h.replay(h.propose('import Λ.Records',fixture.EMPTY),'import Λ.Records',fixture.EMPTY).checked_nodes,1)
    def test_12_application_checked(self):self.assertEqual(h.replay(applied(),APPLICATION,applied_graph()).checked_applications,1)
    def test_13_application_context(self):self.assertEqual(applied().nodes[0].target_context,GAMMA)
    def test_14_application_terms(self):self.assertEqual(applied().nodes[0].arguments,(k.Var(1),k.Var(0)))
    def test_15_application_origin(self):self.assertEqual(applied().nodes[0].origin,'Algebra.Identity')
    def test_16_nonopening_application(self):
        src='module Applied = Algebra.Identity A x';gr=applied_graph()
        self.assertEqual(h.replay(h.propose(src,gr),src,gr).checked_nodes,1)
    def test_17_selective_open(self):
        src='open import Λ.Records using (κεφάλαιο)';gr=fixture.EMPTY
        self.assertEqual(h.replay(h.propose(src,gr),src,gr).checked_nodes,1)
    def test_18_nested_application(self):
        gr=applied_graph().bind('y',k.Var(1)).bind('equal',k.Id(k.Var(2),k.Var(1),k.Var(0)))
        src='open module N = Algebra.Identity.Nested A x y equal'
        self.assertEqual(h.replay(h.propose(src,gr),src,gr).checked_applications,1)
    def test_19_fresh_review(self):self.assertEqual(h.replay(root(),ROOT,BASE),h.replay(root(),ROOT,BASE))
    def test_20_immutable_graph(self):
        revision=BASE.revision;h.replay(root(),ROOT,BASE);self.assertEqual(BASE.revision,revision)

class WireRoundTrip(unittest.TestCase):
    def test_21_encode_decode(self):self.assertEqual(h.from_json(h.to_json(root())),root())
    def test_22_review_wire(self):self.assertEqual(h.review_wire(h.to_json(root()),ROOT,BASE),h.replay(root(),ROOT,BASE))
    def test_23_utf8(self):
        src='import Λ.Records';gr=fixture.EMPTY
        self.assertEqual(h.from_json(h.to_json(h.propose(src,gr))).nodes[0].origin,'Λ.Records')
    def test_24_context_wire(self):self.assertEqual(h.from_json(h.to_json(applied())),applied())
    def test_25_stable_wire(self):self.assertEqual(h.to_json(root()),h.to_json(root()))
    def test_26_canonical_json(self):self.assertEqual(h.to_json(root()),h.to_json(h.from_json(h.to_json(root()))))
    def test_27_no_authority_field(self):self.assertNotIn('certificate',json.loads(h.to_json(root())))
    def test_28_proof_term_tags(self):
        for name,e in EXAMPLES:
            with self.subTest(name=name):self.assertEqual(h._expr_from_wire(h._expr_to_wire(e)),e)

class AdversarialReplay(unittest.TestCase):
    def rejected(self,unit,src=ROOT,graph=BASE):
        with self.assertRaises((h.HIRError,k.KernelError,m.ModuleError,d.DependentError)):
            h.replay(unit,src,graph)
    def test_29_forged_origin(self):self.rejected(replace_node(root(),origin='Arbitrary.fake'))
    def test_30_wrong_declared_type(self):self.rejected(replace_node(root(),typ=k.Unit()))
    def test_31_wrong_source_type(self):self.rejected(replace_node(root(),term=k.Unit()))
    def test_32_wrong_body(self):self.rejected(replace_node(root(),1,term=k.Star()))
    def test_33_wrong_frozen_body(self):self.rejected(replace_node(root(),1,typ=k.Unit()))
    def test_34_wrong_binder_origin(self):
        x=root();bs=list(x.nodes[0].binders);bs[0]=replace(bs[0],identity='forged')
        self.rejected(replace_node(x,binders=tuple(bs)))
    def test_35_wrong_binder_type(self):
        x=root();bs=list(x.nodes[0].binders);bs[0]=replace(bs[0],typ=k.Unit())
        self.rejected(replace_node(x,binders=tuple(bs)))
    def test_36_missing_binder(self):self.rejected(replace_node(root(),binders=()))
    def test_37_wrong_source_hash(self):self.rejected(resign(replace(root(),source_sha256='0'*64)))
    def test_38_wrong_registry_hash(self):self.rejected(resign(replace(root(),registry_sha256='1'*64)))
    def test_39_wrong_base_revision(self):self.rejected(resign(replace(root(),base_revision='a'*64)))
    def test_40_wrong_result_revision(self):self.rejected(resign(replace(root(),result_revision='f'*64)))
    def test_41_wrong_schema(self):self.rejected(resign(replace(root(),schema='other')))
    def test_42_wrong_node_count(self):self.rejected(resign(replace(root(),nodes=root().nodes[:-1])))
    def test_43_reordered_nodes(self):self.rejected(resign(replace(root(),nodes=root().nodes[::-1])))
    def test_44_duplicate_node(self):self.rejected(resign(replace(root(),nodes=root().nodes+(root().nodes[0],))))
    def test_45_wrong_source(self):self.rejected(root(),ROOT.replace('same = x','same = tt'))
    def test_46_unknown_node_kind(self):self.rejected(replace_node(root(),kind='kernel-certificate'))
    def test_47_wrong_span(self):self.rejected(replace_node(root(),line=99))
    def test_48_wrong_span_width(self):self.rejected(replace_node(root(),end_column=1))
    def test_49_wrong_owner(self):self.rejected(replace_node(root(),owner='Algebra.Identity.Nested'))
    def test_50_wrong_scope_revision(self):self.rejected(replace_node(root(),scope_revision='0'*64))
    def test_51_nonempty_authority_term_on_scope(self):
        gr=fixture.EMPTY;src='open import Λ.Records';x=h.propose(src,gr)
        self.rejected(replace_node(x,term=k.Star()),src,gr)
    def test_52_forged_application_argument(self):self.rejected(replace_node(applied(),arguments=(k.Var(0),k.Var(1))),APPLICATION,applied_graph())
    def test_53_forged_application_source(self):self.rejected(replace_node(applied(),source_context=(k.Unit(),)),APPLICATION,applied_graph())
    def test_54_forged_application_target(self):self.rejected(replace_node(applied(),target_context=()),APPLICATION,applied_graph())
    def test_55_application_fake_type(self):self.rejected(replace_node(applied(),typ=k.Sort(0)),APPLICATION,applied_graph())
    def test_56_stale_graph(self):
        graph=BASE.bind('y',k.Unit())
        self.rejected(root(),ROOT,graph)
    def test_57_registry_removed(self):
        graph=g.ScopeGraph(g.ModuleRegistry((f.OUTER,)))
        self.rejected(root(),ROOT,graph)
    def test_58_corrupt_digest(self):self.rejected(replace(root(),digest='f'*64))
    def test_59_unknown_source_syntax(self):
        with self.assertRaises(s.SourceError):h.propose('{-# TERMINATING #-}',BASE)
    def test_60_unregistered_module(self):
        with self.assertRaises(m.ModuleError):h.propose('import Unknown.Path',BASE)

class HardenedWire(unittest.TestCase):
    def fail(self,data):
        with self.assertRaises((h.HIRError,ValueError,TypeError,RecursionError)):
            h.from_json(data)
    def test_61_truncated(self):self.fail('{')
    def test_62_empty(self):self.fail('')
    def test_63_too_large(self):self.fail(' '* (h.MAX_WIRE+1))
    def test_64_reject_array(self):self.fail('[]')
    def test_65_reject_duplicate_keys(self):self.fail('{"a":1,"a":2}')
    def test_66_extra_field(self):
        x=json.loads(h.to_json(root()));x['native-proof']=True;self.fail(json.dumps(x))
    def test_67_missing_digest(self):
        x=json.loads(h.to_json(root()));del x['digest'];self.fail(json.dumps(x))
    def test_68_modified_digest(self):
        x=json.loads(h.to_json(root()));x['digest']='0'*64;self.fail(json.dumps(x))
    def test_69_modified_schema(self):
        x=json.loads(h.to_json(root()));x['schema']='v0';self.fail(json.dumps(x))
    def test_70_forged_term_constructor(self):
        x=json.loads(h.to_json(root()));x['nodes'][0]['term']={'tag':'Arbitrary','foo':0};self.fail(json.dumps(x))
    def test_71_forged_expr_fields(self):
        x=json.loads(h.to_json(root()));x['nodes'][0]['term']['new']='proof';self.fail(json.dumps(x))
    def test_72_negative_index(self):
        x=json.loads(h.to_json(root()));x['nodes'][1]['term']['index']=-1;self.fail(json.dumps(x))
    def test_73_boolean_index(self):
        x=json.loads(h.to_json(root()));x['nodes'][1]['term']['index']=True;self.fail(json.dumps(x))
    def test_74_float_index(self):
        x=json.loads(h.to_json(root()));x['nodes'][1]['term']['index']=2.5;self.fail(json.dumps(x))
    def test_75_nonfinite_number(self):self.fail(h.to_json(root()).replace('"span":[2,', '"span":[NaN,',1))
    def test_76_missing_binders(self):
        x=json.loads(h.to_json(root()));del x['nodes'][0]['binders'];self.fail(json.dumps(x))
    def test_77_span_invalid(self):
        x=json.loads(h.to_json(root()));x['nodes'][0]['span']=[-1,1,1];self.fail(json.dumps(x))
    def test_78_null_subterm(self):
        x=json.loads(h.to_json(root()));x['nodes'][0]['binders'][1]['typ']=None;self.fail(json.dumps(x))
    def test_79_forged_floating_schema(self):
        x=json.loads(h.to_json(root()));x['schema']=1.0;self.fail(json.dumps(x))
    def test_80_invalid_metadata(self):
        x=json.loads(h.to_json(root()));x['nodes'][0]['owner']=3;self.fail(json.dumps(x))

class DependentJudgments(unittest.TestCase):
    def test_81_fusion_variable(self):self.assertEqual(h.check_substitution_square(k.Var(0),k.Var(1),S,T)[0],k.Var(2))
    def test_82_fusion_j(self):
        e=EXAMPLES[14][1]
        self.assertEqual(h.check_substitution_square(e,k.synth(GAMMA,e),S,T)[0],S.compose(T).apply(e))
    def test_83_fusion_pi(self):
        e=EXAMPLES[2][1];self.assertEqual(h.check_substitution_square(e,k.synth(GAMMA,e),S,T)[0],S.compose(T).apply(e))
    def test_84_fusion_sigma(self):
        e=EXAMPLES[4][1];self.assertEqual(h.check_substitution_square(e,k.synth(GAMMA,e),S,T)[0],S.compose(T).apply(e))
    def test_85_fusion_identity(self):
        ident=d.ContextMorphism.identity(GAMMA)
        self.assertEqual(h.check_substitution_square(k.Var(0),k.Var(1),ident,ident),(k.Var(0),k.Var(1)))
    def test_86_reject_noncomposable(self):
        with self.assertRaises(h.HIRError):h.check_substitution_square(k.Star(),k.Unit(),S,S)
    def test_87_reject_illtyped_source(self):
        with self.assertRaises(k.KernelError):h.check_substitution_square(k.Unit(),k.Unit(),S,T)
    def test_88_reject_incorrect_expected_type(self):
        with self.assertRaises(k.KernelError):h.check_substitution_square(k.Var(0),k.Unit(),S,T)
    def test_89_reference_k_check(self):h._validate_node(root().nodes[0],REG)
    def test_90_reference_k_body(self):h._validate_node(root().nodes[1],REG)

if __name__=='__main__':unittest.main()
