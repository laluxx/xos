"""Executable proofs-by-rechecking for Cycle 56 (reference only)."""
import unittest

import scoped_kernel_reference as k
import cycle53_agda_modules_reference as m
import cycle54_agda_scope_graph_reference as g
import cycle56_agda_dependent_modules_reference as d


class ContextMorphismTests(unittest.TestCase):
    def setUp(self):
        self.source = (k.Sort(0), k.Var(0))  # A : 𝒰₀, a : A
        self.target = (k.Sort(0), k.Var(0), k.Var(1))
        self.rho = d.ContextMorphism(self.source, self.target, (k.Var(2), k.Var(1)))

    def test_context_identity(self):
        identity = d.ContextMorphism.identity(self.source)
        self.assertEqual(identity.terms, (k.Var(1), k.Var(0)))
        for term in (k.Var(0), k.Var(1), k.Pi(k.Var(1), k.Var(2))):
            self.assertEqual(identity.apply(term), term)

    def test_preservation_of_dependent_fibre(self):
        term, typ = self.rho.transport(k.Var(0), k.Var(1))
        self.assertEqual((term, typ), (k.Var(1), k.Var(2)))

    def test_composition_left_right_identity(self):
        lhs = d.ContextMorphism.identity(self.source).compose(self.rho)
        rhs = self.rho.compose(d.ContextMorphism.identity(self.target))
        self.assertEqual(lhs, self.rho)
        self.assertEqual(rhs, self.rho)

    def test_associativity_with_nontrivial_maps(self):
        next_ctx = self.target + (k.Var(2),)
        tau = d.ContextMorphism(self.target, next_ctx,
                                (k.Var(3), k.Var(2), k.Var(1)))
        last_ctx = next_ctx + (k.Var(3),)
        upsilon = d.ContextMorphism(next_ctx, last_ctx,
                                    (k.Var(4), k.Var(3), k.Var(2), k.Var(1)))
        self.assertEqual(self.rho.compose(tau).compose(upsilon),
                         self.rho.compose(tau.compose(upsilon)))
        term = k.Id(k.Var(1), k.Var(0), k.Var(0))
        self.assertEqual(upsilon.apply(tau.apply(self.rho.apply(term))),
                         self.rho.compose(tau).compose(upsilon).apply(term))

    def test_under_binder_substitution_does_not_capture(self):
        term = k.Lam(k.Var(1), k.Var(1))
        self.assertEqual(self.rho.apply(term), k.Lam(k.Var(2), k.Var(2)))

    def test_j_eliminator_transport_preserves_dependent_type(self):
        # The J motive binds both endpoint and path; generic traversal must
        # lift twice, not accidentally substitute either of those binders.
        ctx = self.source
        A, a = k.Var(1), k.Var(0)
        motive = k.Id(k.Id(k.Var(3),k.Var(2),k.Var(1)),k.Var(0),k.Var(0))
        base = k.Refl(k.Id(A,a,a),k.Refl(A,a))
        term = k.J(A,a,motive,base,a,k.Refl(A,a))
        typ = k.synth(ctx,term)
        moved, moved_type = self.rho.transport(term,typ)
        self.assertEqual(k.synth(self.target,moved),moved_type)
        self.assertEqual(moved.motive,k.Id(k.Id(k.Var(4),k.Var(3),k.Var(1)),
                                               k.Var(0),k.Var(0)))

    def test_sigma_binder_reindex_preserves_projection_type(self):
        sigma = k.Sigma(k.Var(1),k.Id(k.Var(2),k.Var(0),k.Var(0)))
        moved = self.rho.apply(sigma)
        self.assertEqual(moved,k.Sigma(k.Var(2),k.Id(k.Var(3),k.Var(0),k.Var(0))))
        self.assertEqual(k.level_of(self.source,sigma),
                         k.level_of(self.target,moved))

    def test_universe_mismatch_fails_closed(self):
        with self.assertRaises(d.DependentError):
            d.ContextMorphism((k.Sort(0),),(),(k.Sort(0),))

    def test_empty_context_map(self):
        self.assertEqual(d.ContextMorphism((), (), ()).apply(k.Unit()), k.Unit())

    def test_reject_wrong_arity(self):
        with self.assertRaises(d.DependentError):
            d.ContextMorphism(self.source, self.target, (k.Var(2),))

    def test_reject_wrong_dependent_argument(self):
        with self.assertRaises(d.DependentError):
            d.ContextMorphism(self.source, self.target, (k.Var(2), k.Star()))

    def test_reject_out_of_scope_argument(self):
        with self.assertRaises(d.DependentError):
            d.ContextMorphism(self.source, self.target, (k.Var(2), k.Var(999)))

    def test_reject_bad_source_context(self):
        with self.assertRaises(d.DependentError):
            d.ContextMorphism((k.Var(0),), (), (k.Star(),))

    def test_reject_mismatched_composition(self):
        with self.assertRaises(d.DependentError):
            self.rho.compose(d.ContextMorphism.identity(self.source))

    def test_reject_ill_scoped_transport(self):
        with self.assertRaises(d.DependentError):
            self.rho.transport(k.Var(200), k.Unit())


class ModuleApplicationTests(unittest.TestCase):
    def setUp(self):
        self.telescope = d.Telescope((), (d.Parameter('A', k.Sort(0), 'implicit'),
                                           d.Parameter('x', k.Var(0))))
        self.family = d.ModuleFamily('Examples.Dependent', self.telescope,
                                     (d.TypedEntry('element', 'Examples.Dependent.element',
                                                   k.Var(1), k.Var(0)),
                                      d.TypedEntry('constant', 'Examples.Dependent.constant',
                                                   k.Unit(), k.Star())))
        self.target = (k.Sort(0), k.Var(0))

    def test_telescope_is_formed_in_prefixes(self):
        self.assertEqual(self.telescope.context, (k.Sort(0), k.Var(0)))
        self.assertEqual(self.telescope.parameters[0].hiding, 'implicit')

    def test_open_context_instantiation(self):
        app = d.apply_module(self.family, self.target, (k.Var(1), k.Var(0)))
        obj = app.lookup('element')
        self.assertEqual(obj.origin, 'Examples.Dependent.element')
        self.assertEqual(obj.typ, k.Var(1))
        self.assertEqual(obj.body, k.Var(0))
        k.check(self.target, obj.body, obj.typ)

    def test_closed_instantiation_with_unit(self):
        app = d.apply_module(self.family, (), (k.Unit(), k.Star()))
        obj = app.lookup('element')
        self.assertEqual(obj.typ, k.Unit())
        self.assertEqual(obj.body, k.Star())

    def test_reindex_application(self):
        app = d.apply_module(self.family, self.target, (k.Var(1), k.Var(0)))
        morph = d.ContextMorphism(self.target, self.target + (k.Unit(),),
                                  (k.Var(2), k.Var(1)))
        moved = app.reindex(morph)
        self.assertEqual(moved.lookup('element').typ, k.Var(2))
        self.assertEqual(moved.lookup('element').body, k.Var(1))
        self.assertEqual(moved.lookup('element').origin, app.lookup('element').origin)

    def test_reindex_identity(self):
        app = d.apply_module(self.family, self.target, (k.Var(1), k.Var(0)))
        self.assertEqual(app.reindex(d.ContextMorphism.identity(self.target)), app)

    def test_reject_bad_fibre(self):
        with self.assertRaises(d.DependentError):
            d.apply_module(self.family, (), (k.Unit(), k.Unit()))

    def test_reject_missing_implicit(self):
        with self.assertRaises(d.DependentError):
            d.apply_module(self.family, (), (k.Star(),))

    def test_reject_duplicate_telescope_name(self):
        with self.assertRaises(d.DependentError):
            d.Telescope((), (d.Parameter('A', k.Sort(0)), d.Parameter('A', k.Var(0))))

    def test_reject_future_dependent_index(self):
        with self.assertRaises(d.DependentError):
            d.Telescope((), (d.Parameter('A', k.Var(0)),))

    def test_reject_bad_export_body(self):
        with self.assertRaises(d.DependentError):
            d.ModuleFamily('M', self.telescope,
                           (d.TypedEntry('bad', 'M.bad', k.Var(1), k.Star()),))

    def test_reject_duplicate_export_origin(self):
        with self.assertRaises(d.DependentError):
            d.ModuleFamily('M', self.telescope,
                           (d.TypedEntry('a', 'M.shared', k.Unit()),
                            d.TypedEntry('b', 'M.shared', k.Unit())))

    def test_reject_unknown_member(self):
        app = d.apply_module(self.family, (), (k.Unit(), k.Star()))
        with self.assertRaises(d.DependentError):
            app.lookup('not-here')

    def test_ambient_module_telescope_requires_morphism(self):
        outer = (k.Sort(0),)
        tel = d.Telescope(outer, (d.Parameter('x', k.Var(0)),))
        fam = d.ModuleFamily('Ambient.Module', tel,
                             (d.TypedEntry('x', 'Ambient.Module.x', k.Var(1), k.Var(0)),))
        target = (k.Sort(0), k.Var(0))
        with self.assertRaises(d.DependentError):
            d.apply_module(fam, target, (k.Var(0),))
        base = d.ContextMorphism(outer, target, (k.Var(1),))
        app = d.apply_module(fam, target, (k.Var(0),), base)
        self.assertEqual(app.lookup('x').typ, k.Var(1))
        self.assertEqual(app.lookup('x').body, k.Var(0))

    def test_wrong_ambient_morphism_is_rejected(self):
        fam = d.ModuleFamily('M', d.Telescope((k.Sort(0),), ()), ())
        with self.assertRaises(d.DependentError):
            d.apply_module(fam, (), (), d.ContextMorphism.identity((k.Sort(0),)))

    def test_module_application_is_not_a_proof(self):
        app = d.apply_module(self.family, (), (k.Unit(), k.Star()))
        self.assertFalse(hasattr(app, 'kernel_certificate'))


class GraphIntegrationTests(unittest.TestCase):
    def setUp(self):
        self.interface = m.ModuleInterface('Library.Dep',
            (('A', k.Sort(0)), ('x', k.Var(0))),
            (m.Export('value', 'name', 'Library.Dep.value', k.Var(1), k.Var(0)),))
        self.root = g.ScopeGraph(g.ModuleRegistry((self.interface,)))

    def test_registered_closed_application(self):
        graph, app = d.instantiate_registered(self.root, 'Library.Dep',
                                             (k.Unit(), k.Star()), alias='Chosen')
        self.assertEqual(graph.require('Chosen.value').typ, k.Unit())
        self.assertEqual(graph.require('Chosen.value').identity, app.lookup('value').origin)

    def test_open_ambient_graph_binding(self):
        graph = self.root.bind('A', k.Sort(0)).bind('x', k.Var(0))
        result, _ = d.instantiate_registered(graph, 'Library.Dep',
                                              (k.Var(1), k.Var(0)), alias='Local')
        self.assertEqual(result.require('Local.value').typ, k.Var(1))
        self.assertEqual(result.require('Local.value').instantiation,
                         (k.Var(1), k.Var(0)))
        self.assertEqual(result.context(), graph.context())

    def test_import_does_not_open(self):
        graph, _ = d.instantiate_registered(self.root, 'Library.Dep',
                                            (k.Unit(), k.Star()), alias='Q')
        self.assertIsInstance(graph.resolve('value'), g.Missing)
        self.assertEqual(graph.require('Q.value').identity, 'Library.Dep.value')
        opened = graph.open('Q')
        self.assertEqual(opened.require('value').identity, 'Library.Dep.value')

    def test_view_modifiers_preserve_identity(self):
        graph, _ = d.instantiate_registered(self.root, 'Library.Dep',
                                            (k.Unit(), k.Star()), alias='Q')
        opened = graph.open('Q', m.Modifiers(renaming=((m.Selector('value', 'name'),
                                                      m.Selector('renamed', 'name')),)))
        self.assertEqual(opened.require('renamed').identity, 'Library.Dep.value')
        self.assertIsInstance(opened.resolve('value'), g.Missing)

    def test_registry_loading_and_rollback(self):
        with self.assertRaises(m.ModuleError):
            d.instantiate_registered(self.root, 'Library.Missing', ())
        with self.assertRaises(d.DependentError):
            d.instantiate_registered(self.root, 'Library.Dep', (k.Unit(), k.Unit()))
        self.assertEqual(self.root.revision, g.ScopeGraph(self.root.registry).revision)

    def test_resolution_is_stale_after_instantiation(self):
        graph, _ = d.instantiate_registered(self.root, 'Library.Dep',
                                            (k.Unit(), k.Star()), alias='One')
        old = graph.require('One.value')
        changed = graph.enter('where','Next')
        with self.assertRaises(m.ModuleError):
            changed.revalidate(old)

    def test_kernel_not_certified_from_graph_resolution(self):
        graph, _ = d.instantiate_registered(self.root, 'Library.Dep',
                                            (k.Unit(), k.Star()), alias='Q')
        ref = graph.require('Q.value')
        self.assertFalse(hasattr(ref, 'kernel_certificate'))


class RecordReceiverTests(unittest.TestCase):
    def setUp(self):
        self.module = d.ModuleFamily('Records.R',
                                      d.Telescope((), (d.Parameter('A', k.Sort(0)),)), ())
        self.family = d.RecordFamily('Records.R', self.module.telescope,
                                     (d.RecordField('first', 'Records.R.first', k.Var(0)),
                                      d.RecordField('equal', 'Records.R.equal',
                                                    k.Id(k.Var(1), k.Var(0), k.Var(0)))))
        self.app = d.apply_module(self.module, (), (k.Unit(),))

    def test_check_dependent_receiver(self):
        receiver = d.check_receiver(self.family, self.app,
                                    (k.Star(), k.Refl(k.Unit(), k.Star())))
        self.assertEqual(receiver.project('first').typ, k.Unit())
        self.assertEqual(receiver.project('equal').typ,
                         k.Id(k.Unit(), k.Star(), k.Star()))
        self.assertEqual(receiver.project('equal').origin, 'Records.R.equal')

    def test_open_record_projection_reindexes(self):
        receiver = d.check_receiver(self.family, self.app,
                                    (k.Star(), k.Refl(k.Unit(), k.Star())))
        morph = d.ContextMorphism((), (k.Unit(),), ())
        moved = receiver.reindex(morph)
        self.assertEqual(moved.project('equal').typ,
                         k.Id(k.Unit(), k.Star(), k.Star()))

    def test_reject_ill_formed_second_field_type(self):
        with self.assertRaises(d.DependentError):
            d.RecordFamily('R', self.module.telescope,
                           (d.RecordField('a', 'R.a', k.Var(0)),
                            d.RecordField('b', 'R.b', k.Var(999))))

    def test_reject_wrong_record_field_witness(self):
        with self.assertRaises(d.DependentError):
            d.check_receiver(self.family, self.app, (k.Star(), k.Star()))

    def test_reject_record_field_arity(self):
        with self.assertRaises(d.DependentError):
            d.check_receiver(self.family, self.app, (k.Star(),))

    def test_reject_forged_module_environment(self):
        alternative = d.ModuleFamily('Other', self.module.telescope, ())
        app = d.apply_module(alternative, (), (k.Unit(),))
        with self.assertRaises(d.DependentError):
            d.check_receiver(self.family, app, (k.Star(), k.Refl(k.Unit(),k.Star())))

    def test_reject_duplicate_record_field(self):
        with self.assertRaises(d.DependentError):
            d.RecordFamily('R', self.module.telescope,
                           (d.RecordField('a','R.a',k.Unit()),
                            d.RecordField('a','R.b',k.Unit())))

    def test_reject_unknown_field(self):
        receiver = d.check_receiver(self.family, self.app,
                                    (k.Star(), k.Refl(k.Unit(),k.Star())))
        with self.assertRaises(d.DependentError):
            receiver.project('unknown')

    def test_dependent_sigma_elimination(self):
        sigma = k.Sigma(k.Unit(), k.Id(k.Unit(), k.Var(0),k.Var(0)))
        pair = k.Pair(k.Star(),k.Refl(k.Unit(),k.Star()), sigma)
        receiver = d.SigmaReceiver((),sigma,pair)
        self.assertEqual(k.normal(receiver.first().term),k.Star())
        self.assertTrue(k.convertible(receiver.second().typ,
                                      k.Id(k.Unit(),k.Star(),k.Star())))
        self.assertTrue(k.convertible(receiver.second().term,
                                      k.Refl(k.Unit(),k.Star())))

    def test_sigma_projection_under_ambient_context(self):
        ctx = (k.Unit(),)
        sigma = k.Sigma(k.Unit(), k.Id(k.Unit(),k.Var(0),k.Var(0)))
        pair = k.Pair(k.Var(0), k.Refl(k.Unit(),k.Var(0)),sigma)
        receiver = d.SigmaReceiver(ctx,sigma,pair)
        morph = d.ContextMorphism(ctx,ctx+(k.Unit(),),(k.Var(1),))
        self.assertEqual(receiver.reindex(morph).context,ctx+(k.Unit(),))

    def test_reject_mistyped_sigma_receiver(self):
        sigma = k.Sigma(k.Unit(),k.Id(k.Unit(),k.Var(0),k.Var(0)))
        with self.assertRaises(d.DependentError):
            d.SigmaReceiver((),sigma,k.Star())


if __name__ == '__main__':
    unittest.main()

# Shared fixtures for executable contextual publication checks. These are
# reference registry-backed origins, not production signed declarations.
RECORD_INTERFACE = m.ModuleInterface('Record.Dependent',
    (('A', k.Sort(0)), ('r', k.Var(0))),
    (m.Export('value','name','Record.value',k.Var(1),k.Var(0)),
     m.Export('proof','name','Record.proof',
              k.Id(k.Var(1),k.Var(0),k.Var(0)), k.Refl(k.Var(1),k.Var(0)))))
REG = g.ModuleRegistry((RECORD_INTERFACE,))
RECORD = d.family_from_registered(RECORD_INTERFACE)


def scoped_graph():
    return g.ScopeGraph(REG).bind('A',k.Sort(0)).bind('r',k.Var(0))


def ambient_record():
    return d.apply_module(RECORD, scoped_graph().context(), (k.Var(1),k.Var(0)))


def closed_record():
    return d.apply_module(RECORD, (), (k.Unit(), k.Star()))
