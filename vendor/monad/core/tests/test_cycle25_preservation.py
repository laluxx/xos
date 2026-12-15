"""Cycle 25: independent open typed transport, dependent J and adversarial gates."""
import unittest
from unittest.mock import patch
import scoped_kernel_reference as s
import context_morphisms_reference as cm
import independent_kernel_reference as ind
import typed_preservation_reference as pr
from test_cycle24_structural_laws import corpus


def j_context():
    return (s.Unit(), s.Id(s.Unit(),s.Star(),s.Var(0)))


def proof_dependent_j():
    # Γ,y:Unit,p:Id Unit Star y ⊢ Id (Id Unit Star y) p p : U0
    path_type = s.Id(s.Unit(),s.Star(),s.Var(1))
    motive = s.Id(path_type,s.Var(0),s.Var(0))
    base = s.Refl(s.Id(s.Unit(),s.Star(),s.Star()),
                  s.Refl(s.Unit(),s.Star()))
    return s.J(s.Unit(),s.Star(),motive,base,s.Var(1),s.Var(0))


def close_j():
    return cm.Substitution(2,0,(s.Refl(s.Unit(),s.Star()),s.Star()))


class OpenPreservation(unittest.TestCase):
    def test_open_var(self):
        self.assertEqual(pr.review_transport((s.Unit(),),(),
                         cm.Substitution(1,0,(s.Star(),)),s.Var(0)).status,
                         'AGREED_PRESERVED')

    def test_type_variable_in_dependent_telescope(self):
        src=(s.Sort(0),s.Var(0))
        for term in (s.Var(0),s.Var(1)):
            with self.subTest(term=term):
                self.assertEqual(pr.review_transport(src,(),
                    cm.Substitution(2,0,(s.Star(),s.Unit())),term).status,
                    'AGREED_PRESERVED')

    def test_empty_context_identity(self):
        for term in (s.Unit(),s.Star(),s.Sort(0),s.Lam(s.Unit(),s.Var(0)),
                     s.App(s.Lam(s.Unit(),s.Var(0)),s.Star()),
                     s.Pair(s.Star(),s.Star(),s.Sigma(s.Unit(),s.Unit())),
                     s.Refl(s.Unit(),s.Star()),
                     s.Ann(s.Star(),s.Unit())):
            with self.subTest(term=term):
                self.assertEqual(pr.review_transport((),(),cm.identity_substitution(0),term).status,
                                 'AGREED_PRESERVED')

    def test_open_proof_dependent_j(self):
        self.assertEqual(pr.review_transport(j_context(),(),close_j(),
                         proof_dependent_j()).status,'AGREED_PRESERVED')

    def test_preserve_open_j_by_identity(self):
        self.assertEqual(pr.review_transport(j_context(),j_context(),
                         cm.identity_substitution(2),proof_dependent_j()).status,
                         'AGREED_PRESERVED')

    def test_j_double_binder_in_motive(self):
        case=proof_dependent_j()
        target=cm.substitute(case,close_j())
        self.assertEqual(target.motive,case.motive)
        self.assertEqual(target.target,s.Star())
        self.assertEqual(target.path,s.Refl(s.Unit(),s.Star()))
        self.assertEqual(pr.review_transport(j_context(),(),close_j(),case).status,
                         'AGREED_PRESERVED')

    def test_shifted_open_j(self):
        src=j_context()
        dst=src+(s.Unit(),)
        sigma=cm.Substitution(2,3,(s.Var(1),s.Var(2)))
        self.assertEqual(pr.review_transport(src,dst,sigma,proof_dependent_j()).status,
                         'AGREED_PRESERVED')

    def test_j_composition_via_identity(self):
        src=j_context()
        self.assertEqual(pr.review_composition(src,src,(),cm.identity_substitution(2),
                         close_j(),proof_dependent_j()).status,'AGREED_PRESERVED')

    def test_j_composition_via_extension(self):
        src=j_context()
        dst=src+(s.Unit(),)
        sigma=cm.Substitution(2,3,(s.Var(1),s.Var(2)))
        tau=cm.Substitution(3,0,(s.Star(),s.Refl(s.Unit(),s.Star()),s.Star()))
        self.assertEqual(pr.review_composition(src,dst,(),sigma,tau,
                         proof_dependent_j()).status,'AGREED_PRESERVED')

    def test_composition_on_dependent_fibre(self):
        src=(s.Sort(0),s.Var(0))
        middle=src
        sigma=cm.identity_substitution(2)
        tau=cm.Substitution(2,0,(s.Star(),s.Unit()))
        self.assertEqual(pr.review_composition(src,middle,(),sigma,tau,s.Var(0)).status,
                         'AGREED_PRESERVED')


class IndependentRawAction(unittest.TestCase):
    def test_all_sixteen_constructors(self):
        sigma=cm.Substitution(2,3,(s.Var(2),s.App(s.Lam(s.Unit(),s.Var(0)),s.Star())))
        for term in corpus(2):
            with self.subTest(type=type(term).__name__):
                w=ind.Work(100000)
                raw=pr._tuple_tree(term)
                imgs=tuple(pr._tuple_tree(x) for x in sigma.images)
                self.assertEqual(pr._second_substitute(raw,imgs,w),
                                 pr._tuple_tree(cm.substitute(term,sigma)))

    def test_independent_action_double_lift(self):
        sigma=cm.Substitution(1,2,(s.Var(1),))
        e=s.J(s.Unit(),s.Var(0),s.App(s.Var(1),s.Var(2)),
              s.Star(),s.Var(0),s.Var(0))
        a=pr._second_substitute(pr._tuple_tree(e),
                                tuple(pr._tuple_tree(x) for x in sigma.images),
                                ind.Work(10000))
        self.assertEqual(a,pr._tuple_tree(cm.substitute(e,sigma)))
        self.assertEqual(a[3],('app',('var',1),('var',3)))

    def test_unmapped_variables_fail_closed(self):
        with self.assertRaises(ind.BadJudgment):
            pr._second_substitute(('var',2),(('star',),),ind.Work(100))

    def test_deep_action_budget_terminates(self):
        e=('lam',('unit',),('app',('var',0),('var',1)))
        with self.assertRaises(ind.Indeterminate):
            pr._second_substitute(e,(('star',),),ind.Work(1))

    def test_raw_action_composition(self):
        source=s.J(s.Unit(),s.Var(0),s.Var(2),s.Var(0),s.Var(0),s.Var(0))
        sigma=cm.Substitution(1,2,(s.Var(1),))
        tau=cm.Substitution(2,1,(s.Var(0),s.Star()))
        t=pr._tuple_tree(source)
        w=ind.Work(100000)
        a=pr._second_substitute(pr._second_substitute(t,
             tuple(map(pr._tuple_tree,sigma.images)),w),
             tuple(map(pr._tuple_tree,tau.images)),w)
        comp=cm.compose_substitution(sigma,tau)
        b=pr._second_substitute(t,tuple(map(pr._tuple_tree,comp.images)),w)
        self.assertEqual(a,b)


class FailClosedAdversaries(unittest.TestCase):
    def test_reject_wrong_fibre(self):
        src=(s.Sort(0),s.Var(0))
        sigma=cm.Substitution(2,0,(s.Unit(),s.Unit()))
        self.assertEqual(pr.review_transport(src,(),sigma,s.Var(0)).status,'AGREED_REJECTED')

    def test_reject_incorrect_source_term(self):
        self.assertEqual(pr.review_transport((),(),cm.identity_substitution(0),
                         s.App(s.Star(),s.Star())).status,'AGREED_REJECTED')

    def test_reject_illformed_context(self):
        self.assertEqual(pr.review_transport((s.Star(),),(),
                         cm.Substitution(1,0,(s.Star(),)),s.Var(0)).status,'AGREED_REJECTED')

    def test_reject_type_in_type(self):
        self.assertEqual(pr.review_transport((s.Sort(0),),(),
                         cm.Substitution(1,0,(s.Sort(0),)),s.Var(0)).status,'AGREED_REJECTED')

    def test_reject_invalid_j_base(self):
        bad=s.J(s.Unit(),s.Star(),s.Id(s.Unit(),s.Var(1),s.Var(1)),
                s.Star(),s.Star(),s.Refl(s.Unit(),s.Star()))
        self.assertEqual(pr.review_transport((),(),cm.identity_substitution(0),bad).status,
                         'AGREED_REJECTED')

    def test_unknown_has_priority(self):
        v=pr.review_transport((s.Unit(),),(),cm.Substitution(1,0,(s.Star(),)),
                              s.Var(0),budget=1)
        self.assertEqual(v.status,'UNKNOWN')

    def test_invalid_budget_rejected(self):
        for budget in (0,-1,True,1.5):
            with self.subTest(budget=budget),self.assertRaises(ValueError):
                pr.review_transport((),(),cm.identity_substitution(0),s.Star(),budget=budget)

    def test_sabotaged_primary_checker_detected(self):
        with patch.object(s,'synth',side_effect=s.KernelError('sabotage')):
            v=pr.review_transport((),(),cm.identity_substitution(0),s.Star())
        self.assertEqual(v.status,'DISAGREEMENT')

    def test_sabotaged_second_checker_detected(self):
        with patch.object(ind,'infer',side_effect=ind.BadJudgment('sabotage')):
            v=pr.review_transport((),(),cm.identity_substitution(0),s.Star())
        self.assertEqual(v.status,'DISAGREEMENT')

    def test_no_boolean_admission(self):
        v=pr.review_transport((),(),cm.identity_substitution(0),s.Star())
        self.assertNotEqual(v.status,'CERTIFIED')
        self.assertFalse(hasattr(v,'proof'))
        self.assertFalse(hasattr(v,'checked'))


if __name__=='__main__':unittest.main()
