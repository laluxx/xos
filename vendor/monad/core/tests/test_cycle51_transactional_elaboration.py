"""Cycle 51 — transactional TC, hygienic quote and staged dependent declarations."""
import unittest
from dataclasses import replace
from unittest.mock import patch

import cycle51_transactional_reference as tr
import scoped_kernel_reference as sk
import cycle50_dependent_modal_reference as dm
import universe_constraints_reference as uc
import universe_levels_reference as ul

ONE,STAR=sk.Unit(),sk.Star()
REFL=sk.Refl(ONE,STAR)
ID=sk.Id(ONE,STAR,STAR)


def define(engine, name='unit'):
    s=engine.fresh_name('Proofs',name)
    def op(tx):
        tx.declare_def(s, ONE)
        tx.define_fun(s,STAR)
        return s
    return engine.run(op),s


class TransactionalElaboration(unittest.TestCase):
    def setUp(self):self.e=tr.Elaborator()

    def test_declares_checked_definition(self):
        outcome,s=define(self.e)
        self.assertEqual(outcome.status,'REFERENCE_ACCEPTED')
        self.assertEqual(self.e.get(s).term,STAR)
        self.assertEqual(self.e.published()[0].state,'DEFINED')

    def test_revision_increases_on_success_only(self):
        self.assertEqual(self.e.revision,0)
        a,s=define(self.e)
        self.assertEqual((a.revision,self.e.revision),(1,1))
        rejected=self.e.run(lambda tx:tx.declare_postulate())
        self.assertEqual((rejected.revision,self.e.revision),(1,1))

    def test_incomplete_declaration_never_leaks(self):
        n=self.e.fresh_name('T','unfinished')
        r=self.e.run(lambda tx:tx.declare_def(n,ONE))
        self.assertEqual(r.status,'BLOCKED')
        self.assertEqual(self.e.published(),())

    def test_bad_definition_rollback(self):
        n=self.e.fresh_name('T','bad')
        def op(t):
            t.declare_def(n,ONE)
            t.define_fun(n,ONE)    # type instead of inhabitant
        self.assertEqual(self.e.run(op).status,'REJECTED')
        self.assertEqual(self.e.published(),())

    def test_nonexistent_definition_rejected(self):
        n=self.e.fresh_name('T','missing')
        self.assertEqual(self.e.run(lambda tx:tx.define_fun(n,STAR)).status,'REJECTED')

    def test_duplicate_names_are_not_silently_shadowed(self):
        a,sa=define(self.e,'same')
        nb=self.e.fresh_name('Proofs','same')
        self.assertEqual(self.e.run(lambda tx:tx.declare_def(nb,ONE)).status,'REJECTED')
        self.assertEqual(len(self.e.published()),1)

    def test_signature_is_a_well_formed_type(self):
        n=self.e.fresh_name('Proofs','wrongType')
        self.assertEqual(self.e.run(lambda tx:tx.declare_def(n,STAR)).status,'REJECTED')

    def test_pi_signature_and_lambda_definition(self):
        s=self.e.fresh_name('Proofs','id')
        ty=sk.Pi(ONE,ONE)
        term=sk.Lam(ONE,sk.Var(0))
        def op(t):
            t.declare_def(s,ty)
            t.define_fun(s,term)
        self.assertEqual(self.e.run(op).status,'REFERENCE_ACCEPTED')
        self.assertEqual(self.e.get(s).term,term)

    def test_j_identity_proof_in_transaction(self):
        s=self.e.fresh_name('Proofs','j')
        motive=sk.Id(sk.Id(ONE,STAR,sk.Var(1)),sk.Var(0),sk.Var(0))
        term=sk.J(ONE,STAR,motive,sk.Refl(ID,REFL),STAR,REFL)
        typ=sk.Id(ID,REFL,REFL)
        def op(t):
            t.declare_def(s,typ)
            t.define_fun(s,term)
        self.assertEqual(self.e.run(op).status,'REFERENCE_ACCEPTED')

    def test_speculative_false_rolls_back(self):
        n=self.e.fresh_name('Proofs','discard')
        def op(t):
            val=t.speculative(lambda u:(u.declare_def(n,ONE),'unused')[1:] + (False,))
            return val
        self.assertEqual(self.e.run(op).status,'REFERENCE_ACCEPTED')
        self.assertIsNone(self.e.get(n))

    def test_speculative_true_keeps(self):
        n=self.e.fresh_name('Proofs','keep')
        def op(t):
            def branch(u):
                u.declare_def(n,ONE)
                u.define_fun(n,STAR)
                return ('done',True)
            return t.speculative(branch)
        self.assertEqual(self.e.run(op).status,'REFERENCE_ACCEPTED')
        self.assertIsNotNone(self.e.get(n))

    def test_speculative_missing_keep_boolean_rejected(self):
        r=self.e.run(lambda tx:tx.speculative(lambda _:('x',1)))
        self.assertEqual(r.status,'REJECTED')

    def test_speculative_exception_restores(self):
        n=self.e.fresh_name('Proofs','escape')
        def op(t):
            def branch(u):
                u.declare_def(n,ONE)
                raise tr.Rejected('fail')
            return t.catch(lambda u:u.speculative(branch), lambda _:None)
        self.assertEqual(self.e.run(op).status,'REFERENCE_ACCEPTED')
        self.assertIsNone(self.e.get(n))

    def test_catch_rollback_and_fallback(self):
        n=self.e.fresh_name('Proofs','rollback')
        m=self.e.fresh_name('Proofs','fallback')
        def op(t):
            def failing(u):
                u.declare_def(n,ONE)
                raise tr.Rejected('failure')
            def fallback(u):
                u.declare_def(m,ONE)
                u.define_fun(m,STAR)
            t.catch(failing,fallback)
        self.assertEqual(self.e.run(op).status,'REFERENCE_ACCEPTED')
        self.assertIsNone(self.e.get(n))
        self.assertIsNotNone(self.e.get(m))

    def test_catch_does_not_catch_blockers(self):
        outcome=self.e.run(lambda t:t.catch(lambda u:u.block('meta unsolved'),lambda _: 'bad'))
        self.assertEqual(outcome.status,'BLOCKED')

    def test_commit_tc_cannot_override_block(self):
        n=self.e.fresh_name('Proofs','blocked')
        def op(t):
            t.declare_def(n,ONE)
            t.commit_tc()
            t.block('unresolved meta')
        self.assertEqual(self.e.run(op).status,'BLOCKED')
        self.assertIsNone(self.e.get(n))

    def test_postulate_forbidden(self):
        self.assertEqual(self.e.run(lambda t:t.declare_postulate(ONE)).status,'REJECTED')

    def test_fake_symbol_rejected(self):
        fake=tr.Symbol('Proofs',0,'guess')
        self.assertEqual(self.e.run(lambda t:t.declare_def(fake,ONE)).status,'REJECTED')

    def test_fresh_names_do_not_reuse_stamps_after_rollback(self):
        first=[None]
        self.e.run(lambda _: (first.__setitem__(0,self.e.fresh_name('P','a')),
                             (_ for _ in ()).throw(tr.Rejected('rollback'))))
        second=self.e.fresh_name('P','a')
        self.assertNotEqual(first[0],second)

    def test_quoted_closed_term_unquotes_after_recheck(self):
        def op(tx):
            q=tx.quote((),STAR,ONE)
            return tx.unquote(q,ONE)
        self.assertEqual(self.e.run(op).status,'REFERENCE_ACCEPTED')

    def test_open_context_hygiene_and_reconstruction(self):
        def op(tx):
            q=tx.quote((ONE,),sk.Var(0),ONE,hints=('x',))
            return tx.unquote(q,ONE,scope=(q.binders[0].mark,))
        self.assertEqual(self.e.run(op).status,'REFERENCE_ACCEPTED')

    def test_alpha_equivalent_hints_have_distinct_marks(self):
        def op(t):
            a=t.quote((ONE,),sk.Var(0),ONE,hints=('x',))
            b=t.quote((ONE,),sk.Var(0),ONE,hints=('x',))
            self.assertNotEqual(a.binders[0].mark,b.binders[0].mark)
            return t.unquote(a,ONE,scope=(b.binders[0].mark,))
        self.assertEqual(self.e.run(op).status,'REJECTED')

    def test_forged_scoped_binder_rejected(self):
        def op(t):
            q=t.quote((ONE,),sk.Var(0),ONE,hints=('x',))
            forged=replace(q,binders=(tr.Binding(tr.Symbol('binder',999,'x'),ONE),))
            return t.unquote(forged,ONE,scope=(q.binders[0].mark,))
        self.assertEqual(self.e.run(op).status,'REJECTED')

    def test_forged_term_rechecked(self):
        def op(t):
            q=t.quote((),STAR,ONE)
            return t.unquote(replace(q,term=ONE),ONE)
        self.assertEqual(self.e.run(op).status,'REJECTED')

    def test_escaped_debruijn_var_rejected(self):
        self.assertEqual(self.e.run(lambda t:t.quote((),sk.Var(0),ONE)).status,'REJECTED')

    def test_unquote_wrong_expected_type_rejected(self):
        def op(t):
            q=t.quote((),STAR,ONE)
            return t.unquote(q,sk.Sort(0))
        self.assertEqual(self.e.run(op).status,'REJECTED')

    def test_unquote_checker_disagreement_fail_closed(self):
        with patch.object(dm,'_attempt_secondary',return_value=('REJECTED','forced')):
            self.assertEqual(self.e.run(lambda t:t.quote((),STAR,ONE)).status,'BLOCKED')

    def test_catch_can_recover_from_unquote_type_error(self):
        def op(t):
            q=t.quote((),STAR,ONE)
            return t.catch(lambda u:u.unquote(q,sk.Sort(0)),lambda _: 'fallback')
        self.assertEqual(self.e.run(op).value,'fallback')

    def test_universe_rigid_constraint_passes(self):
        self.assertEqual(self.e.run(lambda t:t.add_universe_constraint(
            uc.Constraint('<=',ul.Parameter('ℓ'),ul.Successor(ul.Parameter('ℓ'))))).status,
            'REFERENCE_ACCEPTED')

    def test_universe_unresolved_meta_blocks(self):
        self.assertEqual(self.e.run(lambda t:t.add_universe_constraint(
            uc.Constraint('==',uc.Meta(0),ul.Zero()))).status,'BLOCKED')

    def test_universe_rigid_false_constraint_rejected(self):
        self.assertEqual(self.e.run(lambda t:t.add_universe_constraint(
            uc.Constraint('<=',ul.Successor(ul.Parameter('ℓ')),ul.Zero()))).status,'REJECTED')

    def test_universe_meta_assignment_solves(self):
        def op(t):
            t.add_universe_constraint(uc.Constraint('==',uc.Meta(1),ul.Successor(ul.Zero())))
            t.assign_universe(1,ul.Successor(ul.Zero()))
        self.assertEqual(self.e.run(op).status,'REFERENCE_ACCEPTED')

    def test_universe_meta_cycle_blocks(self):
        def op(t):
            t.add_universe_constraint(uc.Constraint('==',uc.Meta(0),ul.Zero()))
            t.assign_universe(0,uc.Meta(0))
        self.assertEqual(self.e.run(op).status,'BLOCKED')

    def test_universe_conflicting_assignment_rejected(self):
        def op(t):
            t.assign_universe(0,ul.Zero())
            t.assign_universe(0,ul.Successor(ul.Zero()))
        self.assertEqual(self.e.run(op).status,'REJECTED')

    def test_universe_failed_constraint_rolls_back_complete_transaction(self):
        n=self.e.fresh_name('P','p')
        def op(t):
            t.declare_def(n,ONE)
            t.define_fun(n,STAR)
            t.add_universe_constraint(uc.Constraint('==',ul.Zero(),ul.Successor(ul.Zero())))
        self.assertEqual(self.e.run(op).status,'REJECTED')
        self.assertEqual(self.e.published(),())

    def test_one_unit_of_fuel_blocks_and_does_not_publish(self):
        n=self.e.fresh_name('P','fuel')
        def op(t):
            t.declare_def(n,ONE)
            t.define_fun(n,STAR)
        self.assertEqual(self.e.run(op,fuel=1).status,'BLOCKED')
        self.assertIsNone(self.e.get(n))

    def test_rolled_back_quotation_scope_is_invalidated(self):
        def op(t):
            q=t.speculative(lambda u:(u.quote((ONE,),sk.Var(0),ONE,hints=('x',)),False))
            return t.unquote(q,ONE,scope=(q.binders[0].mark,))
        self.assertEqual(self.e.run(op).status,'REJECTED')

    def test_speculation_rollback_discards_universe_assignments(self):
        def op(t):
            t.speculative(lambda u:(u.assign_universe(0,ul.Zero()),False))
            t.add_universe_constraint(uc.Constraint('==',uc.Meta(0),ul.Zero()))
        self.assertEqual(self.e.run(op).status,'BLOCKED')

    def test_catch_rollback_discards_universe_assignments(self):
        def op(t):
            def failed(u):
                u.assign_universe(0,ul.Zero())
                raise tr.Rejected('cancel')
            t.catch(failed,lambda _:None)
            t.add_universe_constraint(uc.Constraint('==',uc.Meta(0),ul.Zero()))
        self.assertEqual(self.e.run(op).status,'BLOCKED')

    def test_nested_top_level_transaction_cannot_escape_outer_rollback(self):
        n=self.e.fresh_name('P','nested')
        def inner(t):
            t.declare_def(n,ONE);t.define_fun(n,STAR)
        def outer(_):
            nested=self.e.run(inner)
            self.assertEqual(nested.status,'REJECTED')
            raise tr.Rejected('outer failure')
        self.assertEqual(self.e.run(outer).status,'REJECTED')
        self.assertIsNone(self.e.get(n))

    def test_malformed_fuel_rejected(self):
        # Transaction construction happens before invoking user action.
        self.assertEqual(self.e.run(lambda _:None,fuel=0).status,'REJECTED')

    def test_mutated_published_snapshot_cannot_change_real_registry(self):
        o,s=define(self.e)
        snapshot=self.e.published()
        self.assertIsInstance(snapshot,tuple)
        self.assertEqual(self.e.get(s).term,STAR)

    def test_multiple_successful_declarations_atomic(self):
        a=self.e.fresh_name('P','a'); b=self.e.fresh_name('P','b')
        def op(t):
            t.declare_def(a,ONE);t.declare_def(b,ONE)
            t.define_fun(a,STAR);t.define_fun(b,STAR)
        self.assertEqual(self.e.run(op).status,'REFERENCE_ACCEPTED')
        self.assertEqual(len(self.e.published()),2)

    def test_cannot_publish_only_one_of_two_definitions(self):
        a=self.e.fresh_name('P','a'); b=self.e.fresh_name('P','b')
        def op(t):
            t.declare_def(a,ONE);t.declare_def(b,ONE)
            t.define_fun(a,STAR)
        self.assertEqual(self.e.run(op).status,'BLOCKED')
        self.assertEqual(self.e.published(),())

    def test_intensional_quote_does_not_normalize(self):
        t=sk.App(sk.Lam(ONE,sk.Var(0)),STAR)
        def op(tx):
            q=tx.quote((),t,ONE)
            self.assertEqual(q.term,t)
            return tx.unquote(q,ONE)
        self.assertEqual(self.e.run(op).status,'REFERENCE_ACCEPTED')

    def test_reference_output_never_claims_certificate(self):
        o,s=define(self.e)
        self.assertEqual(o.status,'REFERENCE_ACCEPTED')
        self.assertIn('NOT a proof',o.detail)


if __name__=='__main__':unittest.main()
