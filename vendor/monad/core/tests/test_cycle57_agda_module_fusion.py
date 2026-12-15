"""Cycle 57 tests: compositional dependent modules, binders, and negative replay."""
from dataclasses import replace
import json
import unittest
import scoped_kernel_reference as k
import cycle53_agda_modules_reference as m
import cycle54_agda_scope_graph_reference as g
import cycle56_agda_dependent_modules_reference as d
import cycle57_agda_module_fusion_reference as n

OUTER=m.ModuleInterface('Algebra.Identity',(
    ('A',k.Sort(0)),('x',k.Var(0))),(
    m.Export('same','name','Algebra.Identity.same',k.Var(1),k.Var(0)),
    m.Export('private','name','Algebra.Identity.private',k.Var(1),k.Var(0),public=False)))
INNER=m.ModuleInterface('Algebra.Identity.Nested',(
    ('A',k.Sort(0)),('x',k.Var(0)),('y',k.Var(1)),
    ('equal',k.Id(k.Var(2),k.Var(1),k.Var(0)))),(
    m.Export('original','name','Algebra.Identity.Nested.original',k.Var(3),k.Var(2)),
    m.Export('chosen','name','Algebra.Identity.Nested.chosen',k.Var(3),k.Var(1)),
    m.Export('witness','name','Algebra.Identity.Nested.witness',
             k.Id(k.Var(3),k.Var(2),k.Var(1)),k.Var(0)),
    m.Export('secret','name','Algebra.Identity.Nested.secret',k.Var(3),k.Var(1),public=False)))
REG=g.ModuleRegistry((OUTER,INNER))
OUT=d.family_from_registered(OUTER)
IN=d.family_from_registered(INNER)
FAM=n.NestedFamily(OUT,IN)
GAMMA=(k.Sort(0),k.Var(0))
DELTA=GAMMA+(k.Unit(),)
THETA=DELTA+(k.Unit(),)
S=d.ContextMorphism(GAMMA,DELTA,(k.Var(2),k.Var(1)))
T=d.ContextMorphism(DELTA,THETA,(k.Var(3),k.Var(2),k.Var(1)))


def contextual():
    return n.apply_nested(FAM,REG,GAMMA,(k.Var(1),k.Var(0)),
                          (k.Var(0),k.Refl(k.Var(1),k.Var(0))))

def closed():
    return n.apply_nested(FAM,REG,(),(k.Unit(),k.Star()),
                          (k.Star(),k.Refl(k.Unit(),k.Star())))

class NestedApplicationTests(unittest.TestCase):
    def test_01_closed(self):self.assertEqual(len(closed().inner.members),3)
    def test_02_open(self):self.assertEqual(contextual().ambient,GAMMA)
    def test_03_outer_types(self):self.assertEqual(contextual().outer.members[0].typ,k.Var(1))
    def test_04_inner_type(self):self.assertEqual(contextual().inner.members[0].typ,k.Var(1))
    def test_05_identity_origin(self):self.assertEqual(closed().inner.members[0].origin,contextual().inner.members[0].origin)
    def test_06_proof_type(self):self.assertEqual(contextual().inner.members[2].typ,k.Id(k.Var(1),k.Var(0),k.Var(0)))
    def test_07_proof_term(self):self.assertEqual(contextual().inner.members[2].body,k.Refl(k.Var(1),k.Var(0)))
    def test_08_checked(self):self.assertEqual(n.check_nested(closed(),REG),closed())
    def test_09_closed_beta(self):self.assertEqual(k.normal(closed().inner.members[1].body),k.Star())
    def test_10_hidden(self):self.assertEqual(tuple(x.name for x in closed().inner.members),('original','chosen','witness'))
    def test_11_hir_metadata(self):self.assertEqual(closed().hir_inputs()[0]['captured_arity'],2)
    def test_12_hir_not_certified(self):self.assertEqual(closed().hir_inputs()[0]['admission'],'independent-kernel-required')
    def test_13_reject_wrong_extra(self):
        with self.assertRaises(m.ModuleError):n.apply_nested(FAM,REG,(),(k.Unit(),k.Star()),(k.Star(),k.Star()))
    def test_14_reject_wrong_prefix(self):
        with self.assertRaises(m.ModuleError):n.apply_nested(FAM,REG,(),(k.Unit(),k.Unit()),(k.Star(),k.Star()))
    def test_15_reject_forged_inner(self):
        a=closed();bad=replace(a.inner,members=(replace(a.inner.members[0],origin='wrong'),)+a.inner.members[1:])
        with self.assertRaises(m.ModuleError):n.check_nested(replace(a,inner=bad),REG)
    def test_16_reject_forged_capture(self):
        a=closed()
        with self.assertRaises(m.ModuleError):replace(a,extra=(k.Unit(),k.Refl(k.Unit(),k.Star())))
    def test_17_reject_stale_registry(self):
        with self.assertRaises(m.ModuleError):n.check_nested(closed(),g.ModuleRegistry((OUTER,)))
    def test_18_reject_missing_inner(self):
        with self.assertRaises(m.ModuleError):n.NestedFamily(OUT,OUT).confirm(REG)
    def test_19_reject_wrong_prefix_types(self):
        bad=m.ModuleInterface('Algebra.Identity.Other',(('A',k.Sort(0)),('x',k.Unit())),())
        with self.assertRaises(m.ModuleError):n.NestedFamily(OUT,d.family_from_registered(bad)).confirm(g.ModuleRegistry((OUTER,bad)))
    def test_20_reject_profile_mismatch(self):
        bad=replace(IN,telescope=d.Telescope((),(replace(IN.telescope.parameters[0],hiding='implicit'),)+IN.telescope.parameters[1:]))
        with self.assertRaises(m.ModuleError):n.NestedFamily(OUT,bad).confirm(REG)

class SubstitutionFusionTests(unittest.TestCase):
    def test_21_identity(self):self.assertEqual(n.reindex_nested(contextual(),d.ContextMorphism.identity(GAMMA),REG),contextual())
    def test_22_weakening(self):self.assertEqual(n.reindex_nested(contextual(),S,REG).ambient,DELTA)
    def test_23_composition(self):
        a,b=n.fusion_square(contextual(),S,T,REG);self.assertEqual(a,b)
    def test_24_arity(self):self.assertEqual(len(n.reindex_nested(contextual(),S,REG).inner.arguments),4)
    def test_25_type_transport(self):
        a=n.reindex_nested(contextual(),S,REG)
        self.assertEqual(a.inner.members[2].typ,k.Id(k.Var(2),k.Var(1),k.Var(1)))
    def test_26_preserve_original(self):self.assertEqual(n.reindex_nested(contextual(),S,REG).inner.members[0].origin,closed().inner.members[0].origin)
    def test_27_reject_reversed(self):
        with self.assertRaises(m.ModuleError):n.reindex_nested(contextual(),T,REG)
    def test_28_noncomposable(self):
        with self.assertRaises(m.ModuleError):n.fusion_square(contextual(),S,S,REG)
    def test_29_three_step_associativity(self):
        omega=THETA+(k.Unit(),)
        u=d.ContextMorphism(THETA,omega,(k.Var(4),k.Var(3),k.Var(2),k.Var(1)))
        self.assertEqual(S.compose(T).compose(u),S.compose(T.compose(u)))
        a=n.reindex_nested(contextual(),S.compose(T).compose(u),REG)
        b=n.reindex_nested(n.reindex_nested(n.reindex_nested(contextual(),S,REG),T,REG),u,REG)
        self.assertEqual(a,b)
    def test_30_wrong_source_judgment(self):
        with self.assertRaises(m.ModuleError):S.transport(k.Var(0),k.Unit())

class PartialTelescopes(unittest.TestCase):
    def test_31_prefix(self):self.assertEqual(len(n.partial_nested(FAM,REG,(),(k.Unit(),k.Star())).residual),2)
    def test_32_one_arg(self):
        p=n.partial_nested(FAM,REG,(),(k.Unit(),k.Star()),(k.Star(),))
        self.assertEqual(p.residual,(('equal',k.Id(k.Unit(),k.Star(),k.Star())),))
    def test_33_finish(self):
        p=n.partial_nested(FAM,REG,(),(k.Unit(),k.Star()),(k.Star(),))
        self.assertEqual(n.finish_partial(p,REG,(k.Refl(k.Unit(),k.Star()),)),closed())
    def test_34_no_prefix(self):
        p=n.partial_nested(FAM,REG,(),(k.Unit(),k.Star()))
        self.assertEqual(n.finish_partial(p,REG,(k.Star(),k.Refl(k.Unit(),k.Star()))),closed())
    def test_35_open_prefix(self):
        p=n.partial_nested(FAM,REG,GAMMA,(k.Var(1),k.Var(0)),(k.Var(0),))
        self.assertEqual(p.residual,(('equal',k.Id(k.Var(1),k.Var(0),k.Var(0))),))
    def test_36_reindex_prefix(self):
        p=n.partial_nested(FAM,REG,GAMMA,(k.Var(1),k.Var(0)),(k.Var(0),))
        moved=n.reindex_partial(p,S,REG)
        self.assertEqual(len(moved.residual),1)
        self.assertEqual(moved.residual[0][1],k.Id(k.Var(2),k.Var(1),k.Var(1)))
    def test_37_reject_bad_prefix(self):
        with self.assertRaises(m.ModuleError):n.partial_nested(FAM,REG,(),(k.Unit(),k.Star()),(k.Unit(),))
    def test_38_reject_overapplied(self):
        with self.assertRaises(m.ModuleError):n.partial_nested(FAM,REG,(),(k.Unit(),k.Star()),(k.Star(),)*3)
    def test_39_reject_incomplete(self):
        with self.assertRaises(m.ModuleError):n.finish_partial(n.partial_nested(FAM,REG,(),(k.Unit(),k.Star())),REG,(k.Star(),))
    def test_40_reject_forged_residual(self):
        p=n.partial_nested(FAM,REG,(),(k.Unit(),k.Star()))
        with self.assertRaises(m.ModuleError):n.finish_partial(replace(p,residual=()),REG,(k.Star(),k.Star()))
    def test_41_open_commutation(self):
        p=n.partial_nested(FAM,REG,GAMMA,(k.Var(1),k.Var(0)),(k.Var(0),))
        moved=n.reindex_partial(p,S,REG)
        a=n.finish_partial(moved,REG,(k.Refl(k.Var(2),k.Var(1)),))
        b=n.reindex_nested(contextual(),S,REG)
        self.assertEqual(a,b)

class PublicNaturality(unittest.TestCase):
    def spec(self):return m.Modifiers(using=(m.Selector('original'),),
                 renaming=((m.Selector('witness'),m.Selector('evidence')),),public=True)
    def test_42_selected(self):self.assertEqual(tuple(x.visible for x in n.public_nested(contextual(),REG,'Public.Nested',self.spec()).members),('original','evidence'))
    def test_43_origins(self):self.assertEqual(n.public_nested(closed(),REG,'Public.Nested',self.spec()).members[1].identity,'Algebra.Identity.Nested.witness')
    def test_44_natural(self):self.assertEqual(tuple(x.visible for x in n.reindex_public(n.public_nested(contextual(),REG,'Public.Nested',self.spec()),S,REG).members),('original','evidence'))
    def test_45_compose(self):
        pub=n.public_nested(contextual(),REG,'Public.Nested',self.spec())
        self.assertEqual(n.reindex_public(n.reindex_public(pub,S,REG),T,REG),n.reindex_public(pub,S.compose(T),REG))
    def test_46_reject_nonpublic(self):
        with self.assertRaises(m.ModuleError):n.public_nested(closed(),REG,'Public.Nested')
    def test_47_reject_unknown(self):
        with self.assertRaises(m.ModuleError):n.public_nested(closed(),REG,'P',m.Modifiers(using=(m.Selector('unknown'),),public=True))
    def test_48_forged_label(self):
        pub=n.public_nested(closed(),REG,'P',self.spec());bad=replace(pub,members=(replace(pub.members[0],visible='fraud'),)+pub.members[1:])
        with self.assertRaises(m.ModuleError):n.check_public(bad,REG)
    def test_49_forged_type(self):
        pub=n.public_nested(closed(),REG,'P',self.spec());bad=replace(pub,members=(replace(pub.members[0],typ=k.Sort(0)),)+pub.members[1:])
        with self.assertRaises(m.ModuleError):n.check_public(bad,REG)
    def test_50_forged_signature(self):
        pub=n.public_nested(closed(),REG,'P',self.spec())
        with self.assertRaises(m.ModuleError):n.check_public(replace(pub,signature='f'*64),REG)
    def test_51_import_public(self):
        graph=n.import_public(g.ScopeGraph(REG),n.public_nested(closed(),REG,'P',self.spec()),'Alias')
        self.assertEqual(graph.require('Alias.evidence').identity,'Algebra.Identity.Nested.witness')
    def test_52_import_nested(self):
        graph=n.import_nested(g.ScopeGraph(REG),closed(),'N')
        self.assertEqual(graph.require('N.original').identity,'Algebra.Identity.Nested.original')
    def test_53_reject_context_escape(self):
        with self.assertRaises(m.ModuleError):n.import_nested(g.ScopeGraph(REG),contextual(),'N')
    def test_54_reject_public_context_escape(self):
        with self.assertRaises(m.ModuleError):n.import_public(g.ScopeGraph(REG),n.public_nested(contextual(),REG,'P',self.spec()),'N')

class CanonicalReplay(unittest.TestCase):
    def mutate(self, raw, fn, recalc=False):
        p=json.loads(raw);fn(p)
        if recalc:
            import hashlib
            b={k:v for k,v in p.items() if k!='digest'}
            p['digest']=hashlib.sha256(n._canon_bytes(b)).hexdigest()
        return n._canon_bytes(p)
    def replay(self,raw):return n.replay_nested(raw,REG,(OUT,IN))
    def test_55_roundtrip(self):self.assertEqual(self.replay(n.encode_nested(closed(),REG)),closed())
    def test_56_open_roundtrip(self):self.assertEqual(self.replay(n.encode_nested(contextual(),REG)),contextual())
    def test_57_deterministic(self):self.assertEqual(n.encode_nested(closed(),REG),n.encode_nested(closed(),REG))
    def test_58_utf8(self):self.assertIsInstance(n.encode_nested(closed(),REG),bytes)
    def test_59_bad_hash(self):
        with self.assertRaises(m.ModuleError):self.replay(self.mutate(n.encode_nested(closed(),REG),lambda p:p.update(digest='0'*64)))
    def test_60_bad_schema(self):
        with self.assertRaises(m.ModuleError):self.replay(self.mutate(n.encode_nested(closed(),REG),lambda p:p.update(schema='other'),True))
    def test_61_bad_version(self):
        with self.assertRaises(m.ModuleError):self.replay(self.mutate(n.encode_nested(closed(),REG),lambda p:p.update(version=2),True))
    def test_62_bool_version(self):
        with self.assertRaises(m.ModuleError):self.replay(self.mutate(n.encode_nested(closed(),REG),lambda p:p.update(version=True),True))
    def test_63_missing_key(self):
        with self.assertRaises(m.ModuleError):self.replay(self.mutate(n.encode_nested(closed(),REG),lambda p:p.pop('inner_arguments')))
    def test_64_extra_key(self):
        with self.assertRaises(m.ModuleError):self.replay(self.mutate(n.encode_nested(closed(),REG),lambda p:p.update(authority=True),True))
    def test_65_stale_fingerprint(self):
        with self.assertRaises(m.ModuleError):self.replay(self.mutate(n.encode_nested(closed(),REG),lambda p:p.update(registry='0'*64),True))
    def test_66_forged_term_rehashed(self):
        def change(p):p['inner_arguments'][0]=['Unit']
        with self.assertRaises(m.ModuleError):self.replay(self.mutate(n.encode_nested(closed(),REG),change,True))
    def test_67_forged_origin_rehashed(self):
        with self.assertRaises(m.ModuleError):self.replay(self.mutate(n.encode_nested(closed(),REG),lambda p:p.update(inner='Other.Foo'),True))
    def test_68_invalid_index(self):
        with self.assertRaises(m.ModuleError):self.replay(self.mutate(n.encode_nested(closed(),REG),lambda p:p['context'].append(['Var',-1]),True))
    def test_69_boolean_index(self):
        with self.assertRaises(m.ModuleError):self.replay(self.mutate(n.encode_nested(closed(),REG),lambda p:p['context'].append(['Var',True]),True))
    def test_70_out_of_scope(self):
        with self.assertRaises(m.ModuleError):self.replay(self.mutate(n.encode_nested(closed(),REG),lambda p:p['inner_arguments'][0].__setitem__(0,'Var'),True))
    def test_71_unknown_node(self):
        with self.assertRaises(m.ModuleError):self.replay(self.mutate(n.encode_nested(closed(),REG),lambda p:p['inner_arguments'][0].__setitem__(0,'EvaluateAnything'),True))
    def test_72_duplicate_keys(self):
        with self.assertRaises(m.ModuleError):self.replay(n.encode_nested(closed(),REG)[:-1]+b',"schema":"duplicate"}')
    def test_73_noncanonical_spacing(self):
        with self.assertRaises(m.ModuleError):self.replay(n.encode_nested(closed(),REG).replace(b',',b', '))
    def test_74_not_bytes(self):
        with self.assertRaises(m.ModuleError):self.replay('not bytes')
    def test_75_too_large(self):
        with self.assertRaises(m.ModuleError):self.replay(b' '* (n.MAX_BYTES+1))
    def test_76_empty(self):
        with self.assertRaises(m.ModuleError):self.replay(b'')
    def test_77_opaque_payload(self):
        p=json.loads(n.encode_nested(closed(),REG));self.assertNotIn('certificate',p)
    def test_78_replay_requires_profiles(self):
        with self.assertRaises(m.ModuleError):n.replay_nested(n.encode_nested(closed(),REG),REG,(OUT,))
    def test_79_wrong_registry(self):
        with self.assertRaises(m.ModuleError):n.replay_nested(n.encode_nested(closed(),REG),g.ModuleRegistry((OUTER,)),(OUT,IN))
    def test_80_unknown_json_constant(self):
        with self.assertRaises(m.ModuleError):self.replay(b'{"value": NaN}')

if __name__=='__main__':unittest.main()
