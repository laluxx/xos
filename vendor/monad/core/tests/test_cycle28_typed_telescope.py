"""Cycle 28: oldest-first typed spines and dependent binder naturality."""
import unittest
from unittest.mock import patch
import scoped_kernel_reference as s
import context_morphisms_reference as cm
import independent_kernel_reference as ind
import typed_telescope_reference as tr
import typed_preservation_reference as old
from test_cycle25_preservation import proof_dependent_j, j_context, close_j


class Spines(unittest.TestCase):
    def review(self, src, dst, images):
        return tr.review_spine(src,dst,cm.Substitution(len(src),len(dst),images))

    def test_empty(self):
        v=self.review((),(),())
        self.assertEqual(v.status,'AGREED_TYPED')
        self.assertEqual(v.steps,())

    def test_one_closed_image(self):
        v=self.review((s.Unit(),),(),(s.Star(),))
        self.assertEqual(v.status,'AGREED_TYPED')
        self.assertEqual(v.steps[0].expected,s.Unit())
        self.assertEqual(v.steps[0].position,0)

    def test_open_identity(self):
        for src in ((s.Unit(),),(s.Sort(0),s.Var(0)),j_context()):
            with self.subTest(src=src):
                v=tr.review_spine(src,src,cm.identity_substitution(len(src)))
                self.assertEqual(v.status,'AGREED_TYPED')
                self.assertEqual(len(v.steps),len(src))

    def test_dependent_type_and_value(self):
        src=(s.Sort(0),s.Var(0))
        v=self.review(src,(),(s.Star(),s.Unit()))
        self.assertEqual(v.status,'AGREED_TYPED')
        self.assertEqual(v.steps[0].expected,s.Sort(0))
        self.assertEqual(v.steps[0].image,s.Unit())
        self.assertEqual(v.steps[1].expected,s.Unit())
        self.assertEqual(v.steps[1].image,s.Star())

    def test_nontrivial_destination(self):
        src=(s.Sort(0),s.Var(0))
        dst=(s.Sort(0),s.Var(0))
        self.assertEqual(self.review(src,dst,(s.Var(0),s.Var(1))).status,'AGREED_TYPED')

    def test_proof_relevant_context(self):
        v=tr.review_spine(j_context(),(),close_j())
        self.assertEqual(v.status,'AGREED_TYPED')
        self.assertEqual(v.steps[1].expected,s.Id(s.Unit(),s.Star(),s.Star()))

    def test_no_circular_dependence(self):
        src=(s.Sort(0),s.Var(0))
        # oldest type image cannot cite the *later* term image by using #0.
        self.assertEqual(self.review(src,(),(s.Star(),s.Star())).status,'AGREED_REJECTED')

    def test_wrong_fibre(self):
        src=(s.Sort(0),s.Var(0))
        self.assertEqual(self.review(src,(),(s.Unit(),s.Unit())).status,'AGREED_REJECTED')

    def test_wrong_type_in_universe(self):
        self.assertEqual(self.review((s.Sort(0),),(),(s.Sort(0),)).status,'AGREED_REJECTED')

    def test_bad_source_context(self):
        self.assertEqual(self.review((s.Star(),),(),(s.Star(),)).status,'AGREED_REJECTED')

    def test_bad_target_context(self):
        self.assertEqual(self.review((),(s.Star(),),()).status,'AGREED_REJECTED')

    def test_arity_disagreement(self):
        v=tr.review_spine((s.Unit(),),(),cm.Substitution(0,0,()))
        self.assertEqual(v.status,'AGREED_REJECTED')

    def test_unknown_preempts_acceptance(self):
        v=tr.review_spine((s.Unit(),),(),cm.Substitution(1,0,(s.Star(),)),budget=1)
        self.assertEqual(v.status,'UNKNOWN')

    def test_invalid_budgets(self):
        for budget in (False,0,-1,2.0,'20'):
            with self.subTest(budget=budget), self.assertRaises(ValueError):
                tr.review_spine((),(),cm.identity_substitution(0),budget=budget)

    def test_review_observation_has_no_authority(self):
        r=self.review((),(),())
        self.assertFalse(hasattr(r,'proof'))
        self.assertFalse(hasattr(r,'checked'))
        self.assertFalse(hasattr(r,'certificate'))
        self.assertNotIn('CERTIFIED',r.status)

    def test_independent_reference_agreement_on_existing_examples(self):
        examples=[((),(),cm.identity_substitution(0)),
                  ((s.Unit(),),(),cm.Substitution(1,0,(s.Star(),))),
                  ((s.Sort(0),s.Var(0)),(),cm.Substitution(2,0,(s.Star(),s.Unit()))),
                  (j_context(),(),close_j())]
        for src,dst,sub in examples:
            with self.subTest(src=src):
                self.assertEqual(tr.review_spine(src,dst,sub).status,'AGREED_TYPED')
                self.assertTrue(cm.typed_substitution(src,dst,sub))
                self.assertEqual(old.review_transport(src,dst,sub,s.Var(0)).status,'AGREED_PRESERVED' if src else 'AGREED_REJECTED')


class Extensions(unittest.TestCase):
    def test_simple_binder(self):
        self.assertEqual(tr.review_lift((),(),cm.identity_substitution(0),s.Unit()).status,'AGREED_TYPED')

    def test_dependent_binder(self):
        src=(s.Sort(0),)
        dst=()
        sigma=cm.Substitution(1,0,(s.Unit(),))
        self.assertEqual(tr.review_lift(src,dst,sigma,s.Var(0)).status,'AGREED_TYPED')

    def test_open_dependent_binder(self):
        src=(s.Sort(0),s.Var(0))
        sigma=cm.identity_substitution(2)
        self.assertEqual(tr.review_lift(src,src,sigma,s.Id(s.Var(1),s.Var(0),s.Var(0))).status,'AGREED_TYPED')

    def test_two_binder_j_motive(self):
        # Γ=·, y:Unit, p:Id Unit Star y.
        second=s.Id(s.Unit(),s.Star(),s.Var(0))
        out=tr.review_double_lift((),(),cm.identity_substitution(0),s.Unit(),second)
        self.assertEqual(out.status,'AGREED_TYPED')
        self.assertEqual(len(out.steps),2)
        self.assertEqual(out.steps[-1].expected,s.Id(s.Unit(),s.Star(),s.Var(1)))
        # In the full Γ ▷ y ▷ p context, y is #1, not #0.

    def test_double_lift_nontrivial_source(self):
        src=(s.Unit(),)
        sub=cm.Substitution(1,0,(s.Star(),))
        second=s.Id(s.Unit(),s.Star(),s.Var(0))
        self.assertEqual(tr.review_double_lift(src,(),sub,s.Unit(),second).status,'AGREED_TYPED')

    def test_reject_bad_first_extension(self):
        self.assertEqual(tr.review_lift((),(),cm.identity_substitution(0),s.Star()).status,'AGREED_REJECTED')

    def test_reject_bad_second_extension(self):
        self.assertEqual(tr.review_double_lift((),(),cm.identity_substitution(0),s.Unit(),s.Star()).status,'AGREED_REJECTED')

    def test_double_lift_budget(self):
        r=tr.review_double_lift((),(),cm.identity_substitution(0),s.Unit(),s.Unit(),budget=1)
        self.assertEqual(r.status,'UNKNOWN')


class Composition(unittest.TestCase):
    def test_identity(self):
        src=(s.Unit(),)
        v=tr.review_composition(src,src,src,cm.identity_substitution(1),cm.identity_substitution(1))
        self.assertEqual(v.status,'AGREED_TYPED')

    def test_proof_relevant_j_composition(self):
        src=j_context()
        middle=src+(s.Unit(),)
        sigma=cm.Substitution(2,3,(s.Var(1),s.Var(2)))
        tau=cm.Substitution(3,0,(s.Star(),s.Refl(s.Unit(),s.Star()),s.Star()))
        self.assertEqual(tr.review_composition(src,middle,(),sigma,tau).status,'AGREED_TYPED')

    def test_dependent_fibre_composition(self):
        src=(s.Sort(0),s.Var(0))
        sigma=cm.identity_substitution(2)
        tau=cm.Substitution(2,0,(s.Star(),s.Unit()))
        self.assertEqual(tr.review_composition(src,src,(),sigma,tau).status,'AGREED_TYPED')

    def test_reject_illtyped_first_leg(self):
        src=(s.Sort(0),s.Var(0))
        sigma=cm.Substitution(2,0,(s.Unit(),s.Unit()))
        self.assertEqual(tr.review_composition(src,(),(),sigma,cm.identity_substitution(0)).status,'AGREED_REJECTED')

    def test_reject_illtyped_second_leg(self):
        src=(s.Unit(),)
        sigma=cm.identity_substitution(1)
        tau=cm.Substitution(1,0,(s.Unit(),))
        self.assertEqual(tr.review_composition(src,src,(),sigma,tau).status,'AGREED_REJECTED')


class IndependentAdversaries(unittest.TestCase):
    def test_independent_checker_sabotage(self):
        with patch.object(ind,'verify',side_effect=ind.BadJudgment('tampered')):
            r=tr.review_spine((s.Unit(),),(),cm.Substitution(1,0,(s.Star(),)))
        self.assertEqual(r.status,'DISAGREEMENT')

    def test_primary_checker_sabotage(self):
        with patch.object(s,'check',side_effect=s.KernelError('tampered')):
            r=tr.review_spine((s.Unit(),),(),cm.Substitution(1,0,(s.Star(),)))
        self.assertEqual(r.status,'DISAGREEMENT')

    def test_both_refuse(self):
        r=tr.review_spine((s.Sort(0),s.Var(0)),(),cm.Substitution(2,0,(s.Unit(),s.Unit())))
        self.assertEqual(r.status,'AGREED_REJECTED')

    def test_mismatched_expected_detected(self):
        with patch.object(tr,'_independent_spine',return_value=((0,('unit',),('unit',)),)):
            r=tr.review_spine((s.Unit(),),(),cm.Substitution(1,0,(s.Star(),)))
        self.assertEqual(r.status,'DISAGREEMENT')

    def test_extension_must_be_independently_rechecked(self):
        original=ind.verify_context
        def tamper(ctx, work):
            if len(ctx)==1:
                raise ind.BadJudgment('sabotaged extension')
            return original(ctx,work)
        with patch.object(ind,'verify_context',side_effect=tamper):
            r=tr.review_lift((),(),cm.identity_substitution(0),s.Unit())
        self.assertEqual(r.status,'DISAGREEMENT')

    def test_unknown_never_admits(self):
        with patch.object(ind,'verify_context',side_effect=ind.Indeterminate('budget')):
            r=tr.review_spine((),(),cm.identity_substitution(0))
        self.assertEqual(r.status,'UNKNOWN')


if __name__=='__main__': unittest.main()
