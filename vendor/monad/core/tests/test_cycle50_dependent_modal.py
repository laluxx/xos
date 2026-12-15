"""Cycle 50 — dependent contextual quotation, substitution and evaluation."""
import random
import unittest
from unittest.mock import patch

import scoped_kernel_reference as sk
import context_morphisms_reference as cm
import cycle50_dependent_modal_reference as dm


ONE=sk.Unit()
STAR=sk.Star()
ID=sk.Id(ONE,STAR,STAR)
REFL=sk.Refl(ONE,STAR)


def j_proof():
    # Γ,y:Unit,p:Id Unit star y ⊢ Id (Id Unit star y) p p : Set₀
    motive=sk.Id(sk.Id(ONE,STAR,sk.Var(1)),sk.Var(0),sk.Var(0))
    base=sk.Refl(ID,REFL)
    t=sk.J(ONE,STAR,motive,base,STAR,REFL)
    goal=sk.Id(ID,REFL,REFL)
    return t,goal


class DependentModal(unittest.TestCase):
    def test_unit_closed(self):
        self.assertEqual(dm.eval_closed(dm.quote((),STAR,ONE)).term,STAR)

    def test_type_universe_predicativity(self):
        e=dm.eval_closed(dm.quote((),ONE,sk.Sort(0)))
        self.assertEqual((e.term,e.type),(ONE,sk.Sort(0)))

    def test_pi_type_formation(self):
        term=sk.Pi(ONE,ONE)
        self.assertEqual(dm.eval_closed(dm.quote((),term,sk.Sort(0))).term,term)

    def test_pi_lambda(self):
        lam=sk.Lam(ONE,sk.Var(0))
        q=dm.quote((),lam,sk.Pi(ONE,ONE))
        self.assertEqual(dm.syntax_head(q),'Lam')
        self.assertEqual(dm.eval_closed(q).term,lam)

    def test_pi_beta(self):
        t=sk.App(sk.Lam(ONE,sk.Var(0)),STAR)
        q=dm.quote((),t,ONE)
        self.assertEqual(dm.syntax_head(q),'App')
        self.assertEqual(dm.eval_closed(q).term,STAR)

    def test_sigma_pair(self):
        sigma=sk.Sigma(ONE,ONE)
        t=sk.Pair(STAR,STAR,sigma)
        self.assertEqual(dm.eval_closed(dm.quote((),t,sigma)).term,t)

    def test_sigma_projections(self):
        sigma=sk.Sigma(ONE,ONE)
        t=sk.Pair(STAR,STAR,sigma)
        for proj in (sk.Fst(t),sk.Snd(t)):
            self.assertEqual(dm.eval_closed(dm.quote((),proj,ONE)).term,STAR)

    def test_identity_refl(self):
        self.assertEqual(dm.eval_closed(dm.quote((),REFL,ID)).term,REFL)

    def test_j_motive_depends_on_endpoint_and_proof(self):
        t,goal=j_proof()
        q=dm.quote((),t,goal)
        self.assertEqual(dm.syntax_head(q),'J')
        self.assertEqual(dm.eval_closed(q).term,sk.Refl(ID,REFL))

    def test_set_hierarchy(self):
        self.assertEqual(dm.review((),sk.Sort(0),sk.Sort(1)).status,'AGREED_TYPED')
        self.assertEqual(dm.review((),sk.Sort(0),sk.Sort(0)).status,'AGREED_REJECTED')

    def test_open_dependent_telescope(self):
        ctx=(ONE,sk.Id(ONE,STAR,sk.Var(0)))
        q=dm.quote(ctx,sk.Var(0),sk.Id(ONE,STAR,sk.Var(1)))
        result=dm.eval(q,(STAR,REFL))
        self.assertEqual(result.term,REFL)
        self.assertEqual(result.type,ID)

    def test_reject_open_untyped_environment(self):
        ctx=(ONE,sk.Id(ONE,STAR,sk.Var(0)))
        q=dm.quote(ctx,sk.Var(0),sk.Id(ONE,STAR,sk.Var(1)))
        with self.assertRaises(dm.DependentModalError):dm.eval(q,(STAR,STAR))

    def test_reject_wrong_environment_length(self):
        q=dm.quote((ONE,),sk.Var(0),ONE)
        for env in ((),(STAR,STAR)):
            with self.assertRaises(dm.DependentModalError):dm.eval(q,env)

    def test_reject_bad_first_environment_value(self):
        q=dm.quote((ONE,),sk.Var(0),ONE)
        with self.assertRaises(dm.DependentModalError):dm.eval(q,(ONE,))

    def test_closed_only_rejects_open(self):
        with self.assertRaises(dm.DependentModalError):
            dm.eval_closed(dm.quote((ONE,),sk.Var(0),ONE))

    def test_dependent_splice_changes_type(self):
        ctx=(ONE,sk.Id(ONE,STAR,sk.Var(0)))
        q=dm.quote(ctx,sk.Var(0),sk.Id(ONE,STAR,sk.Var(1)))
        s=cm.Substitution(2,0,(REFL,STAR))
        closed=dm.splice(q,(),s)
        self.assertEqual(closed.type,ID)
        self.assertEqual(dm.eval_closed(closed).term,REFL)

    def test_substitution_with_nonempty_destination(self):
        q=dm.quote((ONE,),sk.Var(0),ONE)
        target=(ONE,)
        s=cm.Substitution(1,1,(sk.Var(0),))
        self.assertEqual(dm.splice(q,target,s),q)

    def test_substitution_into_j_body(self):
        t,goal=j_proof()
        q=dm.quote((ONE,),sk.shift(t,1),sk.shift(goal,1))
        closed=dm.splice(q,(),cm.Substitution(1,0,(STAR,)))
        self.assertEqual(dm.eval_closed(closed).term,sk.Refl(ID,REFL))

    def test_reject_invalid_telescope(self):
        self.assertEqual(dm.review((sk.Var(0),),STAR,ONE).status,'AGREED_REJECTED')

    def test_reject_escaped_variable(self):
        self.assertEqual(dm.review((),sk.Var(0),ONE).status,'AGREED_REJECTED')

    def test_reject_ill_typed_pi_application(self):
        t=sk.App(sk.Lam(ONE,sk.Var(0)),ONE)
        self.assertEqual(dm.review((),t,ONE).status,'AGREED_REJECTED')

    def test_reject_ill_formed_j(self):
        t,g=j_proof()
        wrong=sk.J(t.ty,t.anchor,t.motive,t.base,t.target,STAR)
        self.assertEqual(dm.review((),wrong,g).status,'AGREED_REJECTED')

    def test_universe_bad_level_rejected(self):
        self.assertEqual(dm.review((),sk.Sort(33),sk.Sort(34)).status,'AGREED_REJECTED')

    def test_unknown_from_work_budget(self):
        r=dm.review((),sk.Lam(ONE,sk.Var(0)),sk.Pi(ONE,ONE),budget=1)
        self.assertEqual(r.status,'UNKNOWN')

    def test_disagreement_fail_closed(self):
        with patch.object(dm,'_attempt_secondary',return_value=('REJECTED','injected error')):
            self.assertEqual(dm.review((),STAR,ONE).status,'DISAGREEMENT')
            with self.assertRaises(dm.DependentModalError):dm.quote((),STAR,ONE)

    def test_unknown_quote_fail_closed(self):
        with self.assertRaises(dm.DependentModalError):
            dm.quote((),sk.Lam(ONE,sk.Var(0)),sk.Pi(ONE,ONE),budget=1)

    def test_forged_box_rechecks(self):
        forged=dm.DependentBox((),STAR,sk.Sort(0))
        with self.assertRaises(dm.DependentModalError):dm.eval_closed(forged)

    def test_forged_env_cannot_be_typed(self):
        q=dm.DependentBox((ONE,),sk.Var(0),ONE)
        with self.assertRaises(dm.DependentModalError):dm.eval(q,(sk.Var(0),))

    def test_bad_substitution_not_accepted(self):
        q=dm.quote((ONE,),sk.Var(0),ONE)
        with self.assertRaises(dm.DependentModalError):
            dm.splice(q,(),cm.Substitution(1,0,(ONE,)))

    def test_disallow_ambient_reflection(self):
        for malicious in ({'trusted':True}, 'TC', object(), 3):
            self.assertEqual(dm.review((),malicious,ONE).status,'AGREED_REJECTED')

    def test_reject_wrong_proof_type(self):
        self.assertEqual(dm.review((),REFL,sk.Id(ONE,STAR,ONE)).status,'AGREED_REJECTED')

    def test_no_proof_issuer_on_evaluated(self):
        e=dm.eval_closed(dm.quote((),STAR,ONE))
        self.assertEqual(e.status,'AGREED_NORMAL')
        self.assertFalse(hasattr(e,'certificate'))
        self.assertFalse(hasattr(e,'proof'))
        self.assertNotIn('TRUSTED',e.checker)

    def test_quote_does_not_normalize(self):
        t=sk.Fst(sk.Pair(STAR,STAR,sk.Sigma(ONE,ONE)))
        q=dm.quote((),t,ONE)
        self.assertEqual(dm.syntax_head(q),'Fst')
        self.assertEqual(dm.eval_closed(q).term,STAR)

    def test_budget_invalid(self):
        for b in (0,-1,1.0,True,1_000_001):
            self.assertEqual(dm.review((),STAR,ONE,budget=b).status,'AGREED_REJECTED')

    def test_randomized_normal_forms(self):
        rng=random.Random(5050)
        for _ in range(120):
            depth=rng.randrange(1,5)
            ctx=(ONE,)*depth
            chosen=rng.randrange(depth)
            q=dm.quote(ctx,sk.Var(chosen),ONE)
            self.assertEqual(dm.eval(q,(STAR,)*depth).term,STAR)


if __name__=='__main__':unittest.main()
