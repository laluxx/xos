"""Cycle 49: independent operational, algebraic and adversarial modal tests."""
import random
import unittest

from cycle48_layered_modal_reference import (
    NAT, UNIT, Arr, Var, Lit, Star, Plus, Lam, App,
    Sub, Renaming, ModalError, quote, splice, substitute, rename, eval_code,
    interpret_sub, infer, eval_closed, head,
)
from cycle49_modal_fusion_reference import (
    UnknownEvaluation, Observation, identity_sub, renaming_sub, compose_sub,
    compose_renaming, shift, beta, close, reduce_closed, observe,
    compare_closed, compare_substitution, replay_observation,
)


class ModalFusion(unittest.TestCase):
    def test_identity_empty(self):
        self.assertEqual(identity_sub(()),Sub((),(),()))

    def test_identity_nested(self):
        for ctx in ((NAT,),(UNIT,NAT),(NAT,UNIT,Arr(NAT,NAT))):
            sigma=identity_sub(ctx)
            self.assertEqual(tuple(sigma.terms),tuple(Var(i) for i in reversed(range(len(ctx)))))
            term=Lam(NAT,Var(len(ctx)))
            self.assertEqual(substitute(term,sigma),term)

    def test_renaming_interpreted_as_substitution(self):
        source=(NAT,UNIT,NAT)
        target=(NAT,NAT,UNIT,NAT)
        r=Renaming(target,source,(0,1,3))
        s=renaming_sub(r)
        self.assertEqual(s.terms,(Var(3),Var(1),Var(0)))
        for term in (Var(0),Var(1),Var(2),Lam(NAT,Plus(Var(1),Var(0)))):
            self.assertEqual(rename(term,r),substitute(term,s))

    def test_renaming_composition(self):
        a=(NAT,NAT)
        b=(NAT,UNIT,NAT)
        c=(UNIT,NAT,NAT,UNIT)
        first=Renaming(b,a,(0,2))
        second=Renaming(c,b,(1,3,2))
        comp=compose_renaming(second,first)
        self.assertEqual(comp.indices,(1,2))
        for t in (Var(0),Var(1),Plus(Var(1),Var(0)),Lam(NAT,Plus(Var(2),Var(0)))):
            self.assertEqual(rename(rename(t,first),second),rename(t,comp))

    def test_substitution_composition(self):
        a=(NAT,NAT)
        b=(NAT,NAT)
        c=(NAT,)
        sigma=Sub(b,a,(Plus(Var(1),Lit(3)),Var(0)))
        tau=Sub(c,b,(Lit(2),Plus(Var(0),Lit(5))))
        comp=compose_sub(sigma,tau)
        for t in (Var(0),Var(1),Plus(Var(0),Var(1)),Lam(NAT,Plus(Var(2),Var(0)))):
            self.assertEqual(substitute(substitute(t,sigma),tau),substitute(t,comp))

    def test_substitution_associativity(self):
        a=(NAT,NAT)
        b=(NAT,)
        c=(NAT,NAT)
        d=()
        sigma=Sub(b,a,(Lit(3),Var(0)))
        tau=Sub(c,b,(Plus(Var(1),Var(0)),))
        ups=Sub(d,c,(Lit(9),Lit(8)))
        self.assertEqual(compose_sub(compose_sub(sigma,tau),ups),compose_sub(sigma,compose_sub(tau,ups)))

    def test_compose_refuses_wrong_telescopes(self):
        with self.assertRaises(ModalError): compose_sub(Sub((),(NAT,),(Lit(1),)),Sub((UNIT,),(NAT,),(Lit(2),)))

    def test_identity_splice(self):
        ctx=(NAT,NAT)
        q=quote(ctx,Lam(NAT,Plus(Var(2),Var(0))))
        self.assertEqual(splice(q,identity_sub(ctx)),q)

    def test_quote_splice_beta(self):
        ctx=(NAT,)
        q=quote(ctx,Lam(NAT,Plus(Var(1),Var(0))))
        sigma=Sub((),ctx,(Lit(7),))
        self.assertEqual(splice(q,sigma),quote((),substitute(q.term,sigma)))

    def test_splice_composition(self):
        a=(NAT,NAT); b=(NAT,); c=()
        q=quote(a,Lam(NAT,Plus(Var(2),Plus(Var(1),Var(0)))))
        sigma=Sub(b,a,(Lit(2),Plus(Var(0),Lit(3))))
        tau=Sub(c,b,(Lit(4),))
        self.assertEqual(splice(splice(q,sigma),tau),splice(q,compose_sub(sigma,tau)))

    def test_eval_fusion_nat(self):
        source=(NAT,UNIT,NAT); target=(NAT,)
        t=Plus(Var(2),Var(0))
        sigma=Sub(target,source,(Plus(Var(0),Lit(3)),Star(),Lit(10)))
        obs=compare_substitution(source,t,sigma,(Lit(5),))
        self.assertTrue(obs.equal)
        self.assertEqual(obs.left,18)
        self.assertTrue(replay_observation(obs,source,t,sigma,(Lit(5),)))

    def test_open_function_extensional_probes(self):
        source=(NAT,); target=()
        body=Lam(NAT,Plus(Var(1),Var(0)))
        sigma=Sub(target,source,(Lit(20),))
        obs=compare_substitution(source,body,sigma,())
        self.assertTrue(obs.equal)
        self.assertEqual(obs.left,(20,21,25,37))

    def test_lambda_nested_avoids_capture(self):
        source=(NAT,); target=()
        t=Lam(NAT,Lam(NAT,Plus(Var(2),Plus(Var(1),Var(0)))))
        sigma=Sub(target,source,(Lit(40),))
        obs=compare_substitution(source,t,sigma,())
        self.assertTrue(obs.equal)
        closed=close(substitute(t,sigma),(),())
        self.assertEqual(observe(App(App(closed,Lit(1)),Lit(1))),42)

    def test_beta_avoids_capture(self):
        body=Lam(NAT,Plus(Var(1),Var(0)))
        result=beta(body,Lit(5))
        self.assertEqual(result,Lam(NAT,Plus(Lit(5),Var(0))))

    def test_operational_reduction(self):
        t=App(Lam(NAT,Plus(Var(0),Lit(3))),Plus(Lit(2),Lit(4)))
        self.assertEqual(reduce_closed(t),Lit(9))
        self.assertEqual(observe(t),eval_closed(quote((),t)))

    def test_open_env_closed_terms(self):
        ctx=(NAT,UNIT,NAT)
        term=Plus(Var(2),Var(0))
        cl=close(term,ctx,(Lit(5),Star(),Plus(Lit(1),Lit(2))))
        self.assertEqual(observe(cl),8)
        self.assertEqual(observe(cl),eval_code(quote(ctx,term),(5,None,3)))

    def test_higher_order_env(self):
        typ=Arr(NAT,NAT)
        ctx=(typ,NAT)
        term=App(Var(1),Var(0))
        fun=Lam(NAT,Plus(Var(0),Lit(10)))
        self.assertEqual(observe(close(term,ctx,(fun,Lit(32)))),42)

    def test_quote_is_not_evaluation(self):
        q=quote((),Plus(Lit(1),Lit(2)))
        self.assertEqual(head(q),'add')
        self.assertEqual(observe(q.term),3)
        self.assertNotEqual(q.term,Lit(3))

    def test_finite_observation_is_not_proof(self):
        obs=compare_closed(Lit(3),Plus(Lit(1),Lit(2)))
        self.assertEqual(obs.name,'finite-extensional')
        self.assertTrue(obs.equal)
        self.assertFalse(hasattr(obs,'certificate'))
        self.assertFalse(hasattr(obs,'proof'))

    def test_forged_observation_rejected(self):
        s=Sub((),(NAT,),(Lit(10),))
        t=Plus(Var(0),Lit(3))
        forged=Observation('finite-extensional',13,13,False)
        self.assertFalse(replay_observation(forged,(NAT,),t,s,()))
        modified=Observation('kernel-certified',13,13,True)
        self.assertFalse(replay_observation(modified,(NAT,),t,s,()))
        with self.assertRaises(ModalError):replay_observation({'trusted': True},(NAT,),t,s,())

    def test_changed_result_is_detected(self):
        self.assertFalse(compare_closed(Lit(3),Lit(4)).equal)

    def test_budget_exhaustion_is_unknown(self):
        with self.assertRaises(UnknownEvaluation): reduce_closed(Plus(Lit(1),Lit(2)),0)
        with self.assertRaises(UnknownEvaluation): compare_closed(Plus(Lit(1),Lit(2)),Lit(3),0)

    def test_negative_fuel_rejected(self):
        with self.assertRaises(ModalError): reduce_closed(Lit(0),-1)

    def test_invalid_env_term_rejected(self):
        with self.assertRaises(ModalError):close(Var(0),(NAT,),(Star(),))

    def test_escape_shift_rejected(self):
        with self.assertRaises(ModalError):shift(Var(0),-1)

    def test_invalid_lambda_argument(self):
        with self.assertRaises(ModalError):infer((),App(Lam(NAT,Var(0)),Star()))

    def test_randomized_fusion_and_direct_evaluator(self):
        rng=random.Random(4907)
        for _ in range(350):
            length=rng.randrange(1,5)
            src=(NAT,)*length
            tgt=(NAT,)*rng.randrange(0,4)
            terms=tuple(Plus(Lit(rng.randrange(50)),Lit(rng.randrange(20))) for _ in src)
            sub=Sub(tgt,src,terms)
            i=rng.randrange(length)
            n=rng.randrange(40)
            term=Plus(Var(i),Lit(n)) if rng.randrange(2) else Lam(NAT,Plus(Var(i+1),Var(0)))
            env=tuple(Lit(rng.randrange(20)) for _ in tgt)
            self.assertTrue(compare_substitution(src,term,sub,env).equal)

    def test_randomized_substitution_algebra(self):
        rng=random.Random(4910)
        for _ in range(200):
            a=(NAT,)*rng.randrange(1,5)
            b=(NAT,)*rng.randrange(0,4)
            c=(NAT,)*rng.randrange(0,4)
            sigma=Sub(b,a,tuple(Lit(rng.randrange(20)) for _ in a))
            tau=Sub(c,b,tuple(Lit(rng.randrange(20)) for _ in b))
            t=Lam(NAT,Plus(Var(rng.randrange(len(a))+1),Var(0)))
            self.assertEqual(substitute(substitute(t,sigma),tau),substitute(t,compose_sub(sigma,tau)))

if __name__=='__main__': unittest.main()
