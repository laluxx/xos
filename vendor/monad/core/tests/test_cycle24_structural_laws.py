"""Finite structural induction instances and hostile evidence mutations."""
from __future__ import annotations
from dataclasses import replace
import unittest
import context_morphisms_reference as cm
import scoped_kernel_reference as sk
import structural_laws_reference as law


def corpus(n):
    base=[sk.Unit(),sk.Star(),sk.Sort(0),sk.Sort(1)]
    base.extend(sk.Var(i) for i in range(n))
    base += [sk.Pi(sk.Unit(),sk.Var(0)),sk.Sigma(sk.Unit(),sk.Var(0)),
             sk.Lam(sk.Unit(),sk.Var(0)),sk.App(sk.Lam(sk.Unit(),sk.Var(0)),sk.Star()),
             sk.Pair(sk.Star(),sk.Star(),sk.Sigma(sk.Unit(),sk.Unit())),
             sk.Fst(sk.Pair(sk.Star(),sk.Star(),sk.Sigma(sk.Unit(),sk.Unit()))),
             sk.Snd(sk.Pair(sk.Star(),sk.Star(),sk.Sigma(sk.Unit(),sk.Unit()))),
             sk.Id(sk.Unit(),sk.Star(),sk.Star()),sk.Refl(sk.Unit(),sk.Star()),
             sk.Let(sk.Unit(),sk.Star(),sk.Var(0)),sk.Ann(sk.Star(),sk.Unit()),
             sk.J(sk.Unit(),sk.Star(),sk.Var(1),sk.Star(),sk.Star(),
                  sk.Refl(sk.Unit(),sk.Star()))]
    if n:
        base.extend([sk.Pi(sk.Unit(),sk.Var(1)),sk.Sigma(sk.Unit(),sk.Var(1)),
                     sk.Lam(sk.Unit(),sk.Var(1)),
                     sk.J(sk.Unit(),sk.Var(0),sk.Var(2),sk.Var(0),sk.Var(0),sk.Var(0))])
    assert all(sk.scoped(e,n) for e in base)
    return base


class StructuralEvidence(unittest.TestCase):
    def test_all_constructors_are_exercised(self):
        self.assertEqual({type(e).__name__ for e in corpus(2)},
                         {'Var','Sort','Pi','Lam','App','Sigma','Pair','Fst','Snd',
                          'Unit','Star','Id','Refl','J','Let','Ann'})

    def test_all_laws_at_empty_scope(self):
        rho=cm.Renaming(0,2,())
        tau=cm.Renaming(2,1,(0,0))
        sigma=cm.Substitution(0,2,())
        upsilon=cm.Substitution(2,1,(sk.Var(0),sk.Star()))
        for term in corpus(0):
            for instance in [law.Instance('ρ-id',term,0),law.Instance('σ-id',term,0),
                             law.Instance('ρ-comp',term,0,rho,tau),
                             law.Instance('σ-comp',term,0,sigma,upsilon),
                             law.Instance('ρ≡σ',term,0,rho)]:
                with self.subTest(term=term,law=instance.law):
                    self.assertTrue(law.replay(law.derive(instance)))

    def test_all_laws_with_open_variables(self):
        rho=cm.Renaming(2,3,(2,0))
        tau=cm.Renaming(3,2,(1,0,1))
        sigma=cm.Substitution(2,3,(sk.Var(2),sk.App(sk.Lam(sk.Unit(),sk.Var(0)),sk.Star())))
        upsilon=cm.Substitution(3,2,(sk.Var(1),sk.Unit(),sk.Var(0)))
        for term in corpus(2):
            for instance in (law.Instance('ρ-id',term,2),
                             law.Instance('σ-id',term,2),
                             law.Instance('ρ-comp',term,2,rho,tau),
                             law.Instance('σ-comp',term,2,sigma,upsilon),
                             law.Instance('ρ≡σ',term,2,rho)):
                with self.subTest(term=type(term).__name__,law=instance.law):
                    self.assertTrue(law.replay(law.derive(instance)))

    def test_nested_binders_and_proof_relevant_j(self):
        term=sk.Lam(sk.Unit(),sk.J(sk.Unit(),sk.Var(0),
                  sk.Id(sk.Unit(),sk.Var(2),sk.Var(1)),sk.Var(0),
                  sk.Var(0),sk.Refl(sk.Unit(),sk.Var(0))))
        self.assertTrue(sk.scoped(term,0))
        for k in ('ρ-id','σ-id'):
            self.assertTrue(law.replay(law.derive(law.Instance(k,term,0))))

    def test_second_lift_is_visible_in_premise(self):
        t=sk.J(sk.Unit(),sk.Var(0),sk.Var(2),sk.Var(0),sk.Var(0),sk.Var(0))
        rho=cm.Renaming(1,2,(1,))
        ev=law.derive(law.Instance('ρ≡σ',t,1,rho))
        motive=ev.premises[2]
        self.assertEqual(motive.instance.source,3)
        self.assertEqual(motive.instance.first,cm.lift_renaming(cm.lift_renaming(rho)))
        self.assertTrue(law.replay(ev))

    def test_forged_conclusion_rejected(self):
        ev=law.derive(law.Instance('σ-id',sk.Var(0),1))
        bogus=replace(ev,conclusion=law.Equation(sk.Var(0),sk.Var(1)))
        with self.assertRaises(law.LawError):law.replay(bogus)

    def test_missing_premise_rejected(self):
        ev=law.derive(law.Instance('ρ-id',sk.Pi(sk.Unit(),sk.Var(0)),0))
        with self.assertRaises(law.LawError):law.replay(replace(ev,premises=()))

    def test_altered_binder_premise_rejected(self):
        ev=law.derive(law.Instance('σ-id',sk.Lam(sk.Unit(),sk.Var(0)),0))
        wrong=law.derive(law.Instance('σ-id',sk.Var(1),2))
        with self.assertRaises(law.LawError):law.replay(replace(ev,premises=(ev.premises[0],wrong)))

    def test_unknown_for_exhausted_derivation(self):
        with self.assertRaises(law.Exhausted):
            law.derive(law.Instance('ρ-id',sk.Pi(sk.Unit(),sk.Var(0)),0),fuel=1)

    def test_unknown_for_exhausted_replay(self):
        ev=law.derive(law.Instance('ρ-id',sk.Pi(sk.Unit(),sk.Var(0)),0))
        with self.assertRaises(law.Exhausted):law.replay(ev,fuel=1)

    def test_mismatched_map_rejected(self):
        with self.assertRaises(law.LawError):
            law.derive(law.Instance('ρ-comp',sk.Var(0),1,cm.Renaming(1,1,(0,)),
                                        cm.Renaming(2,2,(1,0))))

    def test_unknown_law_rejected(self):
        with self.assertRaises(law.LawError):
            law.derive(law.Instance('admit',sk.Unit(),0))

    def test_escape_rejected(self):
        with self.assertRaises(sk.KernelError):law.derive(law.Instance('ρ-id',sk.Var(1),1))

    def test_truncated_evidence_rejected(self):
        ev=law.derive(law.Instance('ρ-id',sk.Let(sk.Unit(),sk.Star(),sk.Var(0)),0))
        with self.assertRaises(law.LawError):law.replay(replace(ev,premises=ev.premises[:2]))

    def test_witness_is_instance_specific(self):
        ev=law.derive(law.Instance('σ-id',sk.Star(),0))
        with self.assertRaises(law.LawError):
            law.replay(replace(ev,instance=law.Instance('σ-id',sk.Unit(),0)))


if __name__=='__main__':unittest.main()
