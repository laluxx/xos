"""Cycle 58: Unicode-source/checked-signature bridge and transactional negatives."""
import unittest
from dataclasses import replace

import scoped_kernel_reference as k
import cycle53_agda_modules_reference as m
import cycle54_agda_scope_graph_reference as g
import cycle57_agda_module_fusion_reference as n
import cycle58_agda_source_elaboration_reference as s
import test_cycle57_agda_module_fusion as f

REG=f.REG
BASE=g.ScopeGraph(REG)
ROOT='''module Algebra.Identity (A : Set) (x : A) where
  same : A
  same = x
  module Nested (y : A) (equal : Id A x y) where
    witness : Id A x y
    witness = equal
'''
STABLE='''module Algebra.Identity (A : Set) (x : A) where
  same : A
  same = x
'''

# A genuine registered closed module for scope presentation and public views.
CLOSED=m.ModuleInterface('Λ.Records',(),(
    m.Export('é','name','Λ.Records.combining',k.Unit(),k.Star()),
    m.Export('κεφάλαιο','name','Λ.Records.cap',k.Unit(),k.Star()),
    m.Export('secret','name','Λ.Records.secret',k.Unit(),k.Star(),public=False)))
REG2=g.ModuleRegistry((f.OUTER,f.INNER,CLOSED))
EMPTY=g.ScopeGraph(REG2)

def root(source=ROOT,graph=BASE):return s.elaborate(source,graph)

class LexingAndSource(unittest.TestCase):
    def test_01_lines(self):self.assertEqual(s._source_lines(ROOT)[0].span.line,1)
    def test_02_unicode_columns(self):
        row=s._source_lines('  open Λ.Records')[0]
        self.assertEqual((row.span.column,row.span.end_column),(3,3+len('open Λ.Records')))
    def test_03_comments(self):self.assertEqual(s._source_lines('open Λ.Records -- ; nonsense')[0].text,'open Λ.Records')
    def test_04_multiline_nested_comment(self):
        self.assertEqual(s._source_lines('{-  outer\n  {- inner -} middle -}\nimport Λ.Records')[0].span.line,3)
    def test_05_reject_unclosed_comment(self):
        with self.assertRaises(s.SourceError):s._source_lines('{- incomplete')
    def test_06_reject_orphan_comment(self):
        with self.assertRaises(s.SourceError):s._source_lines('-}')
    def test_07_reject_tabs(self):
        with self.assertRaises(s.SourceError):s._source_lines('module A where\n\topen X')
    def test_08_reject_CR(self):
        with self.assertRaises(s.SourceError):s._source_lines('a\r\nb')
    def test_09_reject_nul(self):
        with self.assertRaises(s.SourceError):s._source_lines('a\x00b')
    def test_10_reject_unbounded(self):
        with self.assertRaises(s.SourceError):s._source_lines('X'*s.MAX_SOURCE_BYTES)
    def test_11_reject_line_limit(self):
        with self.assertRaises(s.SourceError):s._source_lines('x\n'*(s.MAX_LINES+2))
    def test_12_no_trusted_certificates(self):
        out=root();self.assertTrue(all(x.admission=='independent-kernel-required' for x in out.requests))
    def test_13_comments_do_not_emit(self):
        self.assertEqual(tuple(x.kind for x in root('-- header\n'+STABLE).events), tuple(x.kind for x in root(STABLE).events))
    def test_14_empty(self):
        with self.assertRaises(s.SourceError):root('  -- empty')
    def test_15_reject_leading_indent(self):
        with self.assertRaises(s.SourceError):root(' module Algebra.Identity where')
    def test_16_reject_pragma(self):
        with self.assertRaises(s.SourceError):root('{-# BUILTIN NATURAL Nat #-}')
    def test_17_source_hash_sensitive(self):
        self.assertNotEqual(root(STABLE).source_digest,root(STABLE+'\n').source_digest)

class TypedSourceModules(unittest.TestCase):
    def test_18_nested(self):self.assertEqual(len(root().events),6)
    def test_19_signatures(self):self.assertEqual(sum(x.tag=='CheckedSignatureRequest' for x in root().requests),2)
    def test_20_bodies(self):self.assertEqual(sum(x.tag=='CheckedBodyRequest' for x in root().requests),2)
    def test_21_exact_origin(self):self.assertEqual(root().requests[0].origin,'Algebra.Identity.same')
    def test_22_dependent_origin(self):self.assertEqual(root().requests[-1].origin,'Algebra.Identity.Nested.witness')
    def test_23_register_fingerprint(self):self.assertEqual(root().registry_digest,REG.fingerprint)
    def test_24_native_only(self):self.assertEqual(root().stage,'reference-only')
    def test_25_reject_wrong_arity(self):
        with self.assertRaises(s.SourceError):root(ROOT.replace('(x : A)',''))
    def test_26_reject_wrong_dependency(self):
        with self.assertRaises(s.SourceError):root(ROOT.replace('(x : A)','(x : Set)'))
    def test_27_reject_wrong_inner_prefix(self):
        with self.assertRaises(s.SourceError):root(ROOT.replace('(y : A)','(y : x)'))
    def test_28_reject_wrong_inner_motive(self):
        with self.assertRaises(s.SourceError):root(ROOT.replace('(equal : Id A x y)','(equal : Id A y y)'))
    def test_29_reject_wrong_signature(self):
        with self.assertRaises(s.SourceError):root(STABLE.replace('same : A','same : Set'))
    def test_30_reject_wrong_body(self):
        with self.assertRaises((s.SourceError,k.KernelError)):root(STABLE.replace('same = x','same = A'))
    def test_31_reject_duplicate_signature(self):
        with self.assertRaises(s.SourceError):root(STABLE.replace('  same = x','  same : A\n  same = x'))
    def test_32_reject_duplicate_body(self):
        with self.assertRaises(s.SourceError):root(STABLE+'  same = x\n')
    def test_33_reject_unregistered(self):
        with self.assertRaises(s.SourceError):root('module Bogus where\n  x : Set')
    def test_34_reject_escaped_local(self):
        with self.assertRaises(s.SourceError):root('same : Set')
    def test_35_reject_unknown_export(self):
        with self.assertRaises(s.SourceError):root(STABLE.replace('same : A','nope : A'))
    def test_36_reject_implicit_param(self):
        with self.assertRaises(s.SourceError):root(STABLE.replace('(x : A)','{x : A}'))
    def test_37_reject_pattern_clauses(self):
        with self.assertRaises(s.SourceError):root(STABLE.replace('same = x','same z = z'))
    def test_38_reject_universe_escape(self):
        with self.assertRaises(s.SourceError):root(STABLE.replace('A : Set','A : Set₁'))
    def test_39_reject_repeated_name(self):
        with self.assertRaises(s.SourceError):root(STABLE.replace('(x : A)','(A : A)'))
    def test_40_reject_nested_wrong_owner(self):
        with self.assertRaises(s.SourceError):root(ROOT.replace('module Nested','module Wrong'))
    def test_41_reject_fake_qualified_nested(self):
        with self.assertRaises(s.SourceError):root(ROOT.replace('module Nested','module Identity.Nested'))
    def test_42_replay(self):self.assertEqual(s.recheck(root(),ROOT,BASE),root())
    def test_43_reject_replay_mutation(self):
        old=root()
        with self.assertRaises(s.SourceError):s.recheck(replace(old,requests=()),ROOT,BASE)
    def test_44_reject_wrong_replay_source(self):
        with self.assertRaises(s.SourceError):s.recheck(root(),STABLE,BASE)
    def test_45_reject_wrong_replay_registry(self):
        with self.assertRaises(s.SourceError):s.recheck(root(),ROOT,EMPTY)
    def test_46_reject_wrong_replay_scope(self):
        other=BASE.enter('where','Temporary')
        with self.assertRaises(s.SourceError):s.recheck(root(),ROOT,other)
    def test_47_no_mutation_after_error(self):
        before=BASE.revision
        with self.assertRaises(s.SourceError):root(STABLE+'  unknown : Set\n')
        self.assertEqual(BASE.revision,before)
    def test_48_deterministic(self):self.assertEqual(root(),root())

class ImportScopes(unittest.TestCase):
    def test_49_import(self):
        r=s.elaborate('import Λ.Records',EMPTY)
        self.assertEqual(r.graph.require('Λ.Records.κεφάλαιο').identity,'Λ.Records.cap')
    def test_50_qualified_alias(self):
        r=s.elaborate('import Λ.Records as Unicode',EMPTY)
        self.assertEqual(r.graph.require('Unicode.κεφάλαιο').identity,'Λ.Records.cap')
    def test_51_import_not_open(self):
        self.assertIsInstance(s.elaborate('import Λ.Records',EMPTY).graph.resolve('κεφάλαιο'),g.Missing)
    def test_52_open_import(self):
        r=s.elaborate('open import Λ.Records',EMPTY)
        self.assertEqual(r.graph.require('κεφάλαιο').identity,'Λ.Records.cap')
    def test_53_selective_open(self):
        r=s.elaborate('open import Λ.Records using (κεφάλαιο)',EMPTY)
        self.assertEqual(r.graph.require('κεφάλαιο').identity,'Λ.Records.cap')
        self.assertIsInstance(r.graph.resolve('é'),g.Missing)
    def test_54_renaming(self):
        r=s.elaborate('open import Λ.Records renaming (κεφάλαιο to Κεφαλή)',EMPTY)
        self.assertEqual(r.graph.require('Κεφαλή').identity,'Λ.Records.cap')
    def test_55_open_public(self):
        r=s.elaborate('open import Λ.Records public',EMPTY)
        self.assertEqual(r.graph.publish('Project').members[0].identity,'Λ.Records.combining')
    def test_56_source_spans(self):
        r=s.elaborate('import Λ.Records\nopen Λ.Records',EMPTY)
        self.assertEqual(tuple(e.span.line for e in r.events),(1,2))
    def test_57_reject_duplicate_import(self):
        with self.assertRaises(m.ModuleError):s.elaborate('import Λ.Records\nimport Λ.Records',EMPTY)
    def test_58_reject_unknown_import(self):
        with self.assertRaises(m.ModuleError):s.elaborate('open import Missing',EMPTY)
    def test_59_transaction_rollback(self):
        before=EMPTY.revision
        with self.assertRaises(m.ModuleError):s.elaborate('import Λ.Records\nimport Missing',EMPTY)
        self.assertEqual(EMPTY.revision,before)
    def test_60_replay_public(self):
        src='open import Λ.Records public'
        r=s.elaborate(src,EMPTY);self.assertEqual(s.recheck(r,src,EMPTY),r)

class Applications(unittest.TestCase):
    def scoped(self):
        graph=g.ScopeGraph(REG)
        return graph.bind('A',k.Sort(0)).bind('x',k.Var(0))
    def test_61_checked_app(self):
        r=s.elaborate('module Applied = Algebra.Identity A x',self.scoped())
        self.assertEqual(r.graph.require('Applied.same').identity,'Algebra.Identity.same')
    def test_62_open_app(self):
        r=s.elaborate('open module Applied = Algebra.Identity A x',self.scoped())
        self.assertEqual(r.graph.require('same').identity,'Algebra.Identity.same')
    def test_63_app_type(self):
        r=s.elaborate('open module Applied = Algebra.Identity A x',self.scoped())
        self.assertEqual(r.graph.require('same').typ,k.Var(1))
    def test_64_no_open_alias(self):
        r=s.elaborate('module Applied = Algebra.Identity A x',self.scoped())
        self.assertIsInstance(r.graph.resolve('same'),g.Missing)
    def test_65_checked_substitution(self):
        r=s.elaborate('module Applied = Algebra.Identity A x',self.scoped())
        self.assertEqual(r.requests[0].tag,'ModuleApplication')
    def test_66_application_renaming(self):
        r=s.elaborate('open module Applied = Algebra.Identity A x renaming (same to sym)',self.scoped())
        self.assertEqual(r.graph.require('sym').identity,'Algebra.Identity.same')
    def test_67_application_select(self):
        r=s.elaborate('open module Applied = Algebra.Identity A x using (same)',self.scoped())
        self.assertEqual(r.graph.require('same').identity,'Algebra.Identity.same')
    def test_68_reject_arity(self):
        with self.assertRaises(m.ModuleError):s.elaborate('module A1 = Algebra.Identity A',self.scoped())
    def test_69_reject_forged_argument(self):
        with self.assertRaises(m.ModuleError):s.elaborate('module A1 = Algebra.Identity A Missing',self.scoped())
    def test_70_reject_wrong_arg_order(self):
        with self.assertRaises(m.ModuleError):s.elaborate('module A1 = Algebra.Identity x A',self.scoped())
    def test_71_reject_open_escape(self):
        with self.assertRaises(m.ModuleError):s.elaborate('module A1 = Algebra.Identity A x',g.ScopeGraph(REG))
    def test_72_reject_untrusted_path(self):
        with self.assertRaises(m.ModuleError):s.elaborate('module A1 = Fabricated A x',self.scoped())
    def test_73_reject_implicit_inference(self):
        with self.assertRaises(m.ModuleError):s.elaborate('module A1 = Algebra.Identity {A} x',self.scoped())
    def test_74_nested_application(self):
        graph=self.scoped().bind('y',k.Var(1)).bind('equal',k.Id(k.Var(2),k.Var(1),k.Var(0)))
        r=s.elaborate('module Nested = Algebra.Identity.Nested A x y equal',graph)
        self.assertEqual(r.graph.require('Nested.witness').identity,'Algebra.Identity.Nested.witness')
    def test_75_nested_witness_type(self):
        graph=self.scoped().bind('y',k.Var(1)).bind('equal',k.Id(k.Var(2),k.Var(1),k.Var(0)))
        r=s.elaborate('open module N = Algebra.Identity.Nested A x y equal',graph)
        self.assertEqual(r.graph.require('witness').typ,k.Id(k.Var(3),k.Var(2),k.Var(1)))
    def test_76_nested_incomplete(self):
        with self.assertRaises(m.ModuleError):s.elaborate('module N = Algebra.Identity.Nested A x',self.scoped())
    def test_77_nested_invalid_capture(self):
        graph=self.scoped().bind('y',k.Var(1)).bind('equal',k.Id(k.Var(2),k.Var(1),k.Var(0)))
        with self.assertRaises(m.ModuleError):s.elaborate('module N = Algebra.Identity.Nested A y x equal',graph)
    def test_78_no_signature_mint(self):
        self.assertEqual(s.elaborate('module Applied = Algebra.Identity A x',self.scoped()).registry_digest,REG.fingerprint)
    def test_79_reject_nonfrozen(self):
        with self.assertRaises(m.ModuleError):s.elaborate('module Broken = Algebra.Identity.Unregistered A x',self.scoped())
    def test_80_replay_checked_app(self):
        graph=self.scoped();src='module Applied = Algebra.Identity A x'
        self.assertEqual(s.recheck(s.elaborate(src,graph),src,graph),s.elaborate(src,graph))


class MoreIntegration(unittest.TestCase):
    def test_81_closed_module_exports(self):
        src='module Λ.Records where\n  κεφάλαιο : ⊤\n  κεφάλαιο = tt'
        graph=s.elaborate(src,EMPTY).graph
        self.assertEqual(graph.require('Records.κεφάλαιο').identity,'Λ.Records.cap')
    def test_82_closed_module_preserves_privacy(self):
        src='module Λ.Records where\n  secret : ⊤\n  secret = tt'
        graph=s.elaborate(src,EMPTY).graph
        self.assertIsInstance(graph.resolve('Records.secret'),g.Missing)
    def test_83_unknown_closed_signature(self):
        with self.assertRaises(s.SourceError):s.elaborate('module Λ.Records where\n  missing : ⊤',EMPTY)
    def test_84_private_source_body_staged(self):
        src='module Λ.Records where\n  secret : ⊤\n  secret = tt'
        self.assertEqual(len(s.elaborate(src,EMPTY).requests),2)
    def test_85_source_spans_on_nested_signature(self):
        self.assertEqual(root().requests[2].span.line,5)
    def test_86_hierarchical_lexical_tree(self):
        self.assertEqual([f.label for f in root().graph.frames],['Main','Identity','Nested'])
    def test_87_reject_indent_without_block(self):
        with self.assertRaises(s.SourceError):s.elaborate('import Λ.Records\n  open Λ.Records',EMPTY)
    def test_88_reject_overdeep_indent(self):
        with self.assertRaises(s.SourceError):root(STABLE.replace('  same = x','  same = x\n    same = x'))
    def test_89_nested_block_comments(self):
        src='{- hidden {- nested -} -}\n'+STABLE
        self.assertEqual(len(root(src).requests),2)
    def test_90_reject_pragma_inside_source(self):
        with self.assertRaises(s.SourceError):root(STABLE+'{-# TERMINATING #-}\n')
    def test_91_import_noncopying_modifiers(self):
        src='open import Λ.Records as R using (κεφάλαιο)'
        graph=s.elaborate(src,EMPTY).graph
        self.assertEqual(graph.require('R.é').identity,'Λ.Records.combining')
        self.assertIsInstance(graph.resolve('é'),g.Missing)
    def test_92_import_then_open(self):
        src='import Λ.Records as U\nopen U using (κεφάλαιο)'
        graph=s.elaborate(src,EMPTY).graph
        self.assertEqual(graph.require('κεφάλαιο').identity,'Λ.Records.cap')
    def test_93_reject_duplicate_open_modifier(self):
        with self.assertRaises(m.ModuleError):s.elaborate('open import Λ.Records using (κεφάλαιο) using (é)',EMPTY)
    def test_94_reject_invalid_renaming(self):
        with self.assertRaises(m.ModuleError):s.elaborate('open import Λ.Records renaming (unknown to new)',EMPTY)
    def test_95_reject_ambiguous_import_stage(self):
        with self.assertRaises(m.ModuleError):s.elaborate('import Λ.Records\nimport Λ.Records',EMPTY)
    def test_96_span_preserves_accent(self):
        out=s.elaborate('open import Λ.Records',EMPTY)
        self.assertEqual(out.requests[0].span.end_column,len('open import Λ.Records')+1)
    def test_97_source_bodies_are_observations(self):
        self.assertTrue(all(x.admission!='kernel-certified' for x in root().requests))
    def test_98_changed_source_changes_digest(self):
        src='import Λ.Records';self.assertNotEqual(s.elaborate(src,EMPTY).source_digest,s.elaborate(src+'\n',EMPTY).source_digest)
    def test_99_failed_signature_not_visible(self):
        original=EMPTY
        with self.assertRaises(s.SourceError):s.elaborate('module Λ.Records where\n  κεφάλαιο : Set',EMPTY)
        self.assertIsInstance(original.resolve('Records','module'),g.Missing)
    def test_100_error_does_not_mutate_frame_array(self):
        base=self.scoped() if hasattr(self,'scoped') else BASE
        original=base.frames
        with self.assertRaises(m.ModuleError):s.elaborate('module X = Missing.Source A x',base)
        self.assertEqual(base.frames,original)

if __name__=='__main__':unittest.main()
