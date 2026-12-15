"""Cycle 55: generated Agda data/record modules and scope provenance."""
from __future__ import annotations
from dataclasses import replace
import unittest
import cycle53_agda_modules_reference as m
import cycle54_agda_scope_graph_reference as g
import cycle55_agda_generated_namespaces_reference as c
import scoped_kernel_reference as k


def obj(name,origin,ty=k.Unit(),public=True):
    return m.Export(name,'name',origin,ty,public=public)

nat_members=(obj('zero','Natural.zero'),obj('suc','Natural.suc',k.Pi(k.Unit(),k.Unit())))
record_members=(obj('fst','Pair.fst',k.Pi(k.Unit(),k.Unit())),
                obj('snd','Pair.snd',k.Pi(k.Unit(),k.Unit())))
Nat=m.ModuleInterface('Types.Nat',(),nat_members)
Pair=m.ModuleInterface('Types.Pair',(),record_members)
Hidden=m.ModuleInterface('Types.Hidden',(),(obj('value','Hidden.value'),))
Types=m.ModuleInterface('Types',(),(
    obj('Nat','Types.Nat.type',k.Sort(0)),
    m.Export('Nat','module','Types.Nat.module',child=Nat),
    *nat_members,
    obj('Pair','Types.Pair.type',k.Sort(0)),
    m.Export('Pair','module','Types.Pair.module',child=Pair),
    obj('__pair_ctor','Types.Pair.internal',k.Pi(k.Unit(),k.Unit()),public=False),
    obj('Hidden','Types.Hidden.type',k.Sort(0)),
    m.Export('Hidden','module','Types.Hidden.module',child=Hidden),
    obj('__hidden_ctor','Types.Hidden.internal',k.Unit(),public=False)))
Other=m.ModuleInterface('Other',(),(
    obj('Pair','Other.Pair.type',k.Sort(0)),
    m.Export('Pair','module','Other.Pair.module',child=m.ModuleInterface('Other.Pair',(),())),
    obj('__pair_ctor','Other.Pair.internal',k.Unit(),public=False)))

N=c.Generated('Types','Nat','data','Types.Nat.type','Types.Nat.module')
R=c.Generated('Types','Pair','record','Types.Pair.type','Types.Pair.module','Types.Pair.internal')
H=c.Generated('Types','Hidden','record','Types.Hidden.type','Types.Hidden.module','Types.Hidden.internal',abstract=True)
O=c.Generated('Other','Pair','record','Other.Pair.type','Other.Pair.module','Other.Pair.internal')
REG=c.GeneratedRegistry(g.ModuleRegistry((Types,Other)),(N,R,H,O))


def surface():
    return c.Surface.empty(REG)


def imported():
    return surface().import_checked('Types',alias='T')


class GeneratedValidation(unittest.TestCase):
    def test_01_paired_namespaces(self):
        self.assertNotEqual(R.object_identity,R.module_identity)
    def test_02_data_two_qualifications(self):
        s=imported()
        self.assertEqual(s.require('T.zero').identity,s.require('T.Nat.zero').identity)
    def test_03_record_projection_names_only_in_module(self):
        s=imported()
        self.assertEqual(s.require('T.Pair.fst').identity,'Pair.fst')
        self.assertIsInstance(s.resolve('T.fst'),g.Missing)
    def test_04_type_versus_module(self):
        s=imported()
        self.assertEqual(s.require('T.Pair','name').identity,R.object_identity)
        self.assertEqual(s.require('T.Pair','module').identity,R.module_identity)
    def test_05_constructor_not_ordinary_member(self):
        self.assertFalse(any(e.name=='constructor' for e in Pair.exports))
    def test_06_pseudo_is_special_observation(self):
        self.assertIsInstance(imported().require('T.Pair.constructor'),c.SpecialRef)
    def test_07_pseudo_origin_is_private_checked(self):
        self.assertEqual(imported().require('T.Pair.constructor').identity,'Types.Pair.internal')
    def test_08_pseudo_is_not_in_source_module_members(self):
        s=imported()
        self.assertIsInstance(s.ordinary('T.Pair.constructor'),g.Missing)
    def test_09_no_pseudo_for_data(self):
        self.assertIsInstance(imported().resolve('T.Nat.constructor'),g.Missing)
    def test_10_no_unqualified_constructor(self):
        self.assertIsInstance(imported().resolve('constructor'),g.Missing)
    def test_11_abstract_pseudoconstructor_is_hidden(self):
        self.assertIsInstance(imported().resolve('T.Hidden.constructor'),g.Missing)
    def test_12_unknown_pseudo_prefix_missing(self):
        self.assertIsInstance(imported().resolve('Unknown.constructor'),g.Missing)
    def test_13_wrong_namespace_missing(self):
        self.assertIsInstance(imported().resolve('T.Pair.constructor','module'),g.Missing)
    def test_14_import_qualifies_without_opening(self):
        self.assertIsInstance(imported().resolve('Pair','module'),g.Missing)
    def test_15_module_alias_cannot_copy_pseudo(self):
        s=imported().alias('T.Pair','X')
        self.assertEqual(s.require('X.fst').identity,'Pair.fst')
        self.assertIsInstance(s.resolve('X.constructor'),g.Missing)
    def test_16_pseudo_replay(self):
        s=imported()
        self.assertTrue(s.replay(s.require('T.Pair.constructor')))
    def test_17_stale_pseudo_is_rejected(self):
        s=imported()
        ref=s.require('T.Pair.constructor')
        with self.assertRaises(m.ModuleError):
            s.open('T').replay(ref)
    def test_18_pseudo_hir_not_certificate(self):
        item=c.describe_hir_input(imported().require('T.Pair.constructor'))
        self.assertEqual(item['admission'],'independent-kernel-required')
        self.assertNotIn('certificate',item)
    def test_19_repeated_import_rejected(self):
        with self.assertRaises(m.ModuleError):
            imported().import_checked('Types',alias='T')
    def test_20_unloaded_import_rejected(self):
        with self.assertRaises(m.ModuleError):
            imported().import_checked('Absent')


class PublicPresentations(unittest.TestCase):
    def test_21_open_only_selected_names(self):
        s=imported().open('T',m.Modifiers(using=(m.Selector('Nat','module'),)))
        self.assertEqual(s.require('Nat.zero').identity,'Natural.zero')
        self.assertIsInstance(s.resolve('Nat','name'),g.Missing)
    def test_22_open_record_exposes_pseudo_qualified(self):
        s=imported().open('T',m.Modifiers(using=(m.Selector('Pair','module'),)))
        self.assertEqual(s.require('Pair.constructor').identity,'Types.Pair.internal')
    def test_23_open_record_not_unqualified_pseudo(self):
        s=imported().open('T')
        self.assertIsInstance(s.resolve('constructor'),g.Missing)
    def test_24_open_hiding_module_discards_pseudo(self):
        s=imported().open('T',m.Modifiers(hiding=(m.Selector('Pair','module'),)))
        self.assertIsInstance(s.resolve('Pair.constructor'),g.Missing)
        self.assertEqual(s.require('Pair','name').identity,'Types.Pair.type')
    def test_25_open_only_object_discards_pseudo(self):
        s=imported().open('T',m.Modifiers(using=(m.Selector('Pair','name'),)))
        self.assertIsInstance(s.resolve('Pair.constructor'),g.Missing)
        self.assertIsInstance(s.resolve('Pair','module'),g.Missing)
    def test_26_rename_module_no_pseudo_forgery(self):
        s=imported().open('T',m.Modifiers(renaming=((m.Selector('Pair','module'),m.Selector('P','module')),)))
        self.assertEqual(s.require('P.fst').identity,'Pair.fst')
        self.assertIsInstance(s.resolve('P.constructor'),g.Missing)
    def test_27_rename_object_preserves_module_pseudo(self):
        s=imported().open('T',m.Modifiers(renaming=((m.Selector('Pair','name'),m.Selector('P','name')),)))
        self.assertEqual(s.require('Pair.constructor').identity,'Types.Pair.internal')
        self.assertEqual(s.require('P','name').identity,'Types.Pair.type')
    def test_28_public_reexport_origin(self):
        s=imported().open('T',m.Modifiers(public=True, using=(m.Selector('Pair','module'),)))
        view=s.published('Prelude')
        self.assertEqual(view.module.members[0].identity,R.module_identity)
        self.assertEqual(view.specials[0][0],'Pair')
    def test_29_public_view_import_retains_pseudo_without_copy(self):
        view=imported().open('T',m.Modifiers(public=True,using=(m.Selector('Pair','module'),))).published('Prelude')
        s=surface().import_view(view,'P')
        self.assertEqual(s.require('P.Pair.constructor').identity,'Types.Pair.internal')
    def test_30_public_view_qualified_no_unqualified(self):
        view=imported().open('T',m.Modifiers(public=True)).published('Prelude')
        s=surface().import_view(view,'P')
        self.assertIsInstance(s.resolve('Pair.constructor'),g.Missing)
    def test_31_private_open_cannot_reexport(self):
        view=imported().open('T').published('Prelude')
        self.assertFalse(view.module.members)
        self.assertFalse(view.specials)
    def test_32_public_hiding_excludes_pseudo(self):
        view=imported().open('T',m.Modifiers(public=True,hiding=(m.Selector('Pair','module'),))).published('Prelude')
        self.assertFalse(view.specials)
    def test_33_published_wrong_registry_refused(self):
        view=imported().open('T',m.Modifiers(public=True)).published('Prelude')
        with self.assertRaises(m.ModuleError):
            surface().import_view(replace(view,signature='f'*64),'Bad')
    def test_34_no_public_from_where(self):
        with self.assertRaises(m.ModuleError):
            imported().enter('where','local').open('T',m.Modifiers(public=True))
    def test_35_private_local_pseudo_not_leak_on_leave(self):
        s=imported().enter('where','body').open('T')
        self.assertIsInstance(s.require('Pair.constructor'),c.SpecialRef)
        self.assertIsInstance(s.leave().resolve('Pair.constructor'),g.Missing)
    def test_36_local_shadowing_does_not_forge_pseudo(self):
        s=imported().open('T')
        other=s.graph.define(m.Binding('Pair','module','Other.Pair.module',
                             child=m.instantiate(Other.exports[1].child)))
        self.assertIsInstance(replace(s,graph=other).resolve('Pair.constructor'),g.Missing)
    def test_37_independent_generated_namespaces(self):
        s=surface().import_checked('Types',alias='T').import_checked('Other',alias='O')
        self.assertEqual(s.require('O.Pair.constructor').identity,'Other.Pair.internal')
        self.assertEqual(s.require('T.Pair.constructor').identity,'Types.Pair.internal')
    def test_38_order_independent_qualified_paths(self):
        s=surface().import_checked('Other',alias='O').import_checked('Types',alias='T')
        self.assertEqual(s.require('T.Pair.constructor').identity,'Types.Pair.internal')
    def test_39_pseudo_not_valid_after_source_frame_shadow(self):
        s=imported().open('T').enter('let','l')
        s=replace(s,graph=s.graph.define(m.Binding('Pair','module','Other.Pair.module',
                             child=m.instantiate(Other.exports[1].child)),public=False))
        self.assertIsInstance(s.resolve('Pair.constructor'),g.Missing)
    def test_40_hir_explicit_signature_fingerprint(self):
        ref=imported().require('T.Pair.constructor')
        self.assertEqual(c.describe_hir_input(ref)['signature'],REG.fingerprint)


class SourceBridgeAndRejection(unittest.TestCase):
    def test_41_source_unicode_header(self):
        self.assertEqual(c.read_closed_headers('data ℕ : Set where')[0].label,'ℕ')
    def test_42_data_header(self):
        self.assertEqual(c.read_closed_headers('data Nat : Set where')[0].kind,'data')
    def test_43_record_header(self):
        self.assertEqual(c.read_closed_headers('record Pair : Set where')[0].kind,'record')
    def test_44_multiline_headers(self):
        self.assertEqual(len(c.read_closed_headers('data Nat : Set where\n  zero : Nat\nrecord Pair : Set where')),2)
    def test_45_header_line_numbers(self):
        self.assertEqual(c.read_closed_headers('-- source\n\n  record Pair : Set where')[0].line,3)
    def test_46_header_indentation(self):
        self.assertEqual(c.read_closed_headers('  record Pair : Set where')[0].indentation,2)
    def test_47_reject_open_parameters(self):
        with self.assertRaises(m.ModuleError):
            c.read_closed_headers('data Vec (A : Set) : Set where')
    def test_48_reject_missing_where(self):
        with self.assertRaises(m.ModuleError):
            c.read_closed_headers('record R : Set')
    def test_49_reject_invalid_sort(self):
        with self.assertRaises(m.ModuleError):
            c.read_closed_headers('record R : Setω where')
    def test_50_reject_duplicate_headers(self):
        with self.assertRaises(m.ModuleError):
            c.read_closed_headers('record R : Set where\nrecord R : Set where')
    def test_51_reject_decomposed_unicode_name(self):
        with self.assertRaises(m.ModuleError):
            c.read_closed_headers('data e\u0301 : Set where')
    def test_52_reject_fake_generated_name(self):
        with self.assertRaises(m.ModuleError):
            c.check_source_headers('data Bogus : Set where','Types',REG)
    def test_53_reject_kind_swap(self):
        with self.assertRaises(m.ModuleError):
            c.check_source_headers('data Pair : Set where','Types',REG)
    def test_54_check_actual_header(self):
        self.assertEqual(c.check_source_headers('data Nat : Set where\nrecord Pair : Set where','Types',REG),(N,R))
    def test_55_reject_unknown_owner(self):
        with self.assertRaises(m.ModuleError):
            c.check_source_headers('data Nat : Set where','Absent',REG)
    def test_56_generated_registry_rejects_mismatch(self):
        with self.assertRaises(m.ModuleError):
            c.GeneratedRegistry(REG.signature,(replace(R,module_identity='Wrong.origin'),))
    def test_57_reject_data_as_record_pseudo(self):
        with self.assertRaises(m.ModuleError):
            replace(N,anonymous_constructor='Wrong')
    def test_58_reject_duplicate_generated(self):
        with self.assertRaises(m.ModuleError):
            c.GeneratedRegistry(REG.signature,(R,R))
    def test_59_reject_forged_pseudo_entry(self):
        with self.assertRaises(m.ModuleError):
            c.GeneratedRegistry(REG.signature,(replace(R,anonymous_constructor='Untrusted'),))
    def test_60_reject_forged_public_view_declaration(self):
        bogus=m.Binding('bad','name','Forged.origin',typ=k.Unit())
        view=c.PublishedView(m.ResolvedModule('Fake',(bogus,)),REG.fingerprint)
        with self.assertRaises(m.ModuleError):
            surface().import_view(view,'F')
    def test_61_reject_forged_public_view_type(self):
        tampered=m.Binding('fst','name','Pair.fst',typ=k.Sort(0))
        view=c.PublishedView(m.ResolvedModule('Fake',(tampered,)),REG.fingerprint)
        with self.assertRaises(m.ModuleError):
            surface().import_view(view,'F')
    def test_62_reject_forged_pseudo_metadata(self):
        valid=imported().open('T',m.Modifiers(public=True)).published('P')
        fake=replace(valid,specials=(('Pair',c.Generated('Types','Pair','record',
              'Types.Pair.type','Types.Pair.module','Forged')),))
        with self.assertRaises(m.ModuleError):
            surface().import_view(fake,'F')
    def test_63_reject_abstract_constructor_metadata(self):
        valid=imported().open('T',m.Modifiers(public=True)).published('P')
        fake=replace(valid,specials=(('Hidden',H),))
        with self.assertRaises(m.ModuleError):
            surface().import_view(fake,'F')
    def test_64_bad_pseudo_without_public_module(self):
        fake=c.PublishedView(m.ResolvedModule('Fake',()),REG.fingerprint,(('Pair',R),))
        with self.assertRaises(m.ModuleError):
            surface().import_view(fake,'F')
    def test_65_reject_identity_collision(self):
        with self.assertRaises(m.ModuleError):
            replace(N,module_identity=N.object_identity)
    def test_66_registry_fingerprint_deterministic(self):
        self.assertEqual(REG.fingerprint,c.GeneratedRegistry(REG.signature,(N,R,H,O)).fingerprint)
    def test_67_registry_fingerprint_detects_change(self):
        another=c.GeneratedRegistry(REG.signature,(N,R,H))
        self.assertNotEqual(REG.fingerprint,another.fingerprint)
    def test_68_pseudo_ref_is_not_certified_node(self):
        self.assertNotIn('kernel_certificate',c.describe_hir_input(imported().require('T.Pair.constructor')))
    def test_69_ordinary_ref_hir_compatible_with_cycle54(self):
        s=imported()
        self.assertEqual(c.describe_hir_input(s.require('T.Nat.zero')),
                         g.reference_hir(s.graph.require('T.Nat.zero')))
    def test_70_rejected_pseudo_lookup_raises(self):
        with self.assertRaises(m.ModuleError):
            imported().require('T.Hidden.constructor')


class CompositionAndHygiene(unittest.TestCase):
    def test_71_parent_alias_cannot_copy_special(self):
        s=imported().alias('T','U')
        self.assertEqual(s.require('U.Pair.fst').identity,'Pair.fst')
        self.assertIsInstance(s.resolve('U.Pair.constructor'),g.Missing)
    def test_72_public_chain_preserves_same_origin(self):
        v1=imported().open('T',m.Modifiers(public=True)).published('Pre1')
        s=surface().import_view(v1,'P').open('P',m.Modifiers(public=True))
        v2=s.published('Pre2')
        s2=surface().import_view(v2,'Q')
        self.assertEqual(s2.require('Q.Pair.constructor').identity,'Types.Pair.internal')
    def test_73_public_chain_preserves_member_type(self):
        s=imported().open('T',m.Modifiers(public=True))
        x=s.require('Pair.fst').typ
        v=s.published('Pre')
        y=surface().import_view(v,'Q').require('Q.Pair.fst').typ
        self.assertEqual(x,y)
    def test_74_nonpublic_second_open_discards_export(self):
        v1=imported().open('T',m.Modifiers(public=True)).published('Pre1')
        v2=surface().import_view(v1,'P').open('P').published('Pre2')
        self.assertFalse(v2.specials)
        self.assertFalse(v2.module.members)
    def test_75_open_twice_does_not_invent_new_origin(self):
        s=imported().open('T').open('T')
        self.assertEqual(s.require('Pair.constructor').identity,R.anonymous_constructor)
    def test_76_ambiguous_open_lookups_rejected(self):
        s=surface().import_checked('Types',alias='T').import_checked('Other',alias='O')
        s=s.open('T').open('O')
        self.assertIsInstance(s.resolve('Pair.constructor'),g.Ambiguous)
    def test_77_module_only_hiding_retains_object(self):
        s=imported().open('T',m.Modifiers(hiding=(m.Selector('Nat','module'),)))
        self.assertEqual(s.require('Nat','name').identity,N.object_identity)
        self.assertIsInstance(s.resolve('Nat','module'),g.Missing)
    def test_78_identity_of_public_view_stable(self):
        v=imported().open('T',m.Modifiers(public=True)).published('Public')
        self.assertEqual(v,imported().open('T',m.Modifiers(public=True)).published('Public'))
    def test_79_missing_public_field_does_not_leak_private(self):
        s=imported().open('T',m.Modifiers(public=True))
        self.assertIsInstance(s.resolve('T.__pair_ctor'),g.Missing)
        self.assertIsInstance(s.resolve('__pair_ctor'),g.Missing)
    def test_80_weakening_lexical_context_preserves_qualified(self):
        s=imported()
        a=s.require('T.Pair.constructor')
        t=s.enter('where','w')
        b=t.require('T.Pair.constructor')
        self.assertEqual((a.identity,a.typ),(b.identity,b.typ))
        self.assertNotEqual(a.revision,b.revision)
    def test_81_stale_replay_after_lexical_enter(self):
        s=imported()
        ref=s.require('T.Pair.constructor')
        with self.assertRaises(m.ModuleError):
            s.enter('where','w').replay(ref)
    def test_82_missing_record_module_in_public_view_rejected(self):
        empty=m.ResolvedModule('False',())
        forged=c.PublishedView(empty,REG.fingerprint,(('Pair',R),))
        with self.assertRaises(m.ModuleError):
            surface().import_view(forged,'X')
