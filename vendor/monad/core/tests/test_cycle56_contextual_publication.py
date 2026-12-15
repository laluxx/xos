"""Cycle 56 contextual exports, limited source module applications and safety."""
import unittest
from dataclasses import replace

import cycle53_agda_modules_reference as m
import cycle54_agda_scope_graph_reference as g
import cycle56_agda_dependent_modules_reference as d
import test_cycle56_agda_dependent_modules as fixtures


class AppliedDirectives(unittest.TestCase):
    def test_01_parse_unicode_alias(self):
        x=d.parse_applied_directive('module Δ = Record.Dependent A r')
        self.assertEqual((x.name,x.source,x.arguments,x.open_after),
                         ('Δ','Record.Dependent',('A','r'),False))
    def test_02_parse_open_module(self):
        self.assertTrue(d.parse_applied_directive('open module X = Record.Dependent A r').open_after)
    def test_03_elaborate_qualified(self):
        graph=d.elaborate_applied_directive(fixtures.scoped_graph(),(fixtures.RECORD,),
                                            'module D = Record.Dependent A r')
        self.assertEqual(graph.require('D.proof').identity,'Record.proof')
    def test_04_elaborate_open(self):
        graph=d.elaborate_applied_directive(fixtures.scoped_graph(),(fixtures.RECORD,),
                                            'open module D = Record.Dependent A r')
        self.assertEqual(graph.require('proof').identity,'Record.proof')
    def test_05_no_extra_open_by_default(self):
        graph=d.elaborate_applied_directive(fixtures.scoped_graph(),(fixtures.RECORD,),
                                            'module D = Record.Dependent A r')
        self.assertIsInstance(graph.resolve('proof'),g.Missing)
    def test_06_reject_unknown_family(self):
        with self.assertRaises(m.ModuleError):
            d.elaborate_applied_directive(fixtures.scoped_graph(),(),
                                          'module D = Record.Dependent A r')
    def test_07_reject_unknown_binder(self):
        with self.assertRaises(m.ModuleError):
            d.elaborate_applied_directive(fixtures.scoped_graph(),(fixtures.RECORD,),
                                          'module D = Record.Dependent A unknown')
    def test_08_reject_reordered_binders(self):
        with self.assertRaises(m.ModuleError):
            d.elaborate_applied_directive(fixtures.scoped_graph(),(fixtures.RECORD,),
                                          'module D = Record.Dependent r A')
    def test_09_reject_arity(self):
        with self.assertRaises(m.ModuleError):
            d.elaborate_applied_directive(fixtures.scoped_graph(),(fixtures.RECORD,),
                                          'module D = Record.Dependent A')
    def test_10_reject_missing_equals(self):
        with self.assertRaises(m.ModuleError):d.parse_applied_directive('module D Record.Dependent A r')
    def test_11_reject_qualified_binder_in_subset(self):
        with self.assertRaises(m.ModuleError):d.parse_applied_directive('module D = Record.Dependent X.A r')
    def test_12_reject_unparsed_expression(self):
        with self.assertRaises(m.ModuleError):d.parse_applied_directive('module D = Record.Dependent (A) r')
    def test_13_reject_modifiers(self):
        with self.assertRaises(m.ModuleError):d.parse_applied_directive('module D = Record.Dependent A r public')
    def test_14_reject_ambiguous_family(self):
        with self.assertRaises(m.ModuleError):
            d.elaborate_applied_directive(fixtures.scoped_graph(),(fixtures.RECORD,fixtures.RECORD),
                                          'module D = Record.Dependent A r')
    def test_15_nonlocal_argument_is_not_a_binder(self):
        graph=fixtures.scoped_graph().define(m.Binding('Some','name','Global.Some',typ=fixtures.k.Unit()))
        with self.assertRaises(m.ModuleError):
            d.elaborate_applied_directive(graph,(fixtures.RECORD,),
                                          'module D = Record.Dependent A Some')
    def test_16_evaluation_is_not_syntax_parsing(self):
        with self.assertRaises(m.ModuleError):d.parse_applied_directive('open D using (value)')


class ContextualViews(unittest.TestCase):
    def test_17_contextual_export(self):
        pub=d.publish_application(fixtures.scoped_graph(),fixtures.ambient_record(),
                                  'R','Published')
        self.assertEqual(tuple(x.visible for x in pub.members),('value','proof'))
    def test_18_import_same_context(self):
        pub=d.publish_application(fixtures.scoped_graph(),fixtures.ambient_record(),
                                  'R','Published')
        graph=d.import_published(fixtures.scoped_graph(),pub,'P')
        self.assertEqual(graph.require('P.proof').identity,'Record.proof')
    def test_19_reject_context_escape(self):
        pub=d.publish_application(fixtures.scoped_graph(),fixtures.ambient_record(),
                                  'R','Published')
        with self.assertRaises(m.ModuleError):d.import_published(g.ScopeGraph(fixtures.REG),pub,'P')
    def test_20_reject_signature_forgery(self):
        pub=d.publish_application(fixtures.scoped_graph(),fixtures.ambient_record(),
                                  'R','Published')
        with self.assertRaises(m.ModuleError):
            d.import_published(fixtures.scoped_graph(),replace(pub,signature='forged'),'P')
    def test_21_reject_context_forgery(self):
        pub=d.publish_application(fixtures.scoped_graph(),fixtures.ambient_record(),
                                  'R','Published')
        with self.assertRaises(m.ModuleError):
            d.import_published(fixtures.scoped_graph(),replace(pub,scope=()),'P')
    def test_22_reject_added_member(self):
        pub=d.publish_application(fixtures.scoped_graph(),fixtures.ambient_record(),
                                  'R','Published')
        extra=m.Binding('invented','name','Untrusted',typ=fixtures.k.Unit())
        with self.assertRaises(m.ModuleError):
            d.import_published(fixtures.scoped_graph(),replace(pub,members=pub.members+(extra,)),'P')
    def test_23_reject_retyped_member(self):
        pub=d.publish_application(fixtures.scoped_graph(),fixtures.ambient_record(),
                                  'R','Published')
        changed=(replace(pub.members[0],typ=fixtures.k.Sort(0)),)+pub.members[1:]
        with self.assertRaises(m.ModuleError):
            d.import_published(fixtures.scoped_graph(),replace(pub,members=changed),'P')
    def test_24_reject_renamed_without_modifier(self):
        pub=d.publish_application(fixtures.scoped_graph(),fixtures.ambient_record(),
                                  'R','Published')
        changed=(replace(pub.members[0],visible='fake'),)+pub.members[1:]
        with self.assertRaises(m.ModuleError):
            d.import_published(fixtures.scoped_graph(),replace(pub,members=changed),'P')
    def test_25_valid_selective_public(self):
        spec=m.Modifiers(using=(m.Selector('proof'),))
        pub=d.publish_application(fixtures.scoped_graph(),fixtures.ambient_record(),
                                  'R','Published',spec)
        self.assertEqual(tuple(x.visible for x in pub.members),('proof',))
        graph=d.import_published(fixtures.scoped_graph(),pub,'P')
        self.assertEqual(graph.require('P.proof').identity,'Record.proof')
        self.assertIsInstance(graph.resolve('P.value'),g.Missing)
    def test_26_valid_renaming_public(self):
        spec=m.Modifiers(renaming=((m.Selector('proof'),m.Selector('witness')),))
        pub=d.publish_application(fixtures.scoped_graph(),fixtures.ambient_record(),
                                  'R','Published',spec)
        graph=d.import_published(fixtures.scoped_graph(),pub,'P')
        self.assertEqual(graph.require('P.witness').identity,'Record.proof')
    def test_27_reject_modifier_tampering(self):
        pub=d.publish_application(fixtures.scoped_graph(),fixtures.ambient_record(),
                                  'R','Published')
        with self.assertRaises(m.ModuleError):
            d.import_published(fixtures.scoped_graph(),replace(pub,modifiers=m.Modifiers()),'P')
    def test_28_reject_pub_application_tampering(self):
        pub=d.publish_application(fixtures.scoped_graph(),fixtures.ambient_record(),
                                  'R','Published')
        changed=replace(pub.origin_application,fingerprint='0'*64)
        with self.assertRaises(m.ModuleError):
            d.import_published(fixtures.scoped_graph(),replace(pub,origin_application=changed),'P')
    def test_29_publication_source_context_mismatch(self):
        with self.assertRaises(m.ModuleError):
            d.publish_application(g.ScopeGraph(fixtures.REG),fixtures.ambient_record(),'R','Published')
    def test_30_root_publication_closed_is_allowed(self):
        pub=d.publish_application(g.ScopeGraph(fixtures.REG),fixtures.closed_record(),
                                  'R','Published')
        graph=d.import_published(g.ScopeGraph(fixtures.REG),pub,'P')
        self.assertEqual(graph.require('P.value').identity,'Record.value')
    def test_31_publication_preserves_original_instantiation(self):
        pub=d.publish_application(fixtures.scoped_graph(),fixtures.ambient_record(),
                                  'R','Published')
        self.assertEqual(pub.origin_application.arguments,fixtures.ambient_record().arguments)
    def test_32_published_view_is_observation_not_certificate(self):
        pub=d.publish_application(fixtures.scoped_graph(),fixtures.ambient_record(),
                                  'R','Published')
        self.assertFalse(hasattr(pub,'kernel_certificate'))


if __name__=='__main__':unittest.main()
