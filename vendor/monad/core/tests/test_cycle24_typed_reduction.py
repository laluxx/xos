"""Cycle 24: typing judgments and small-step preservation in finite examples."""
import unittest
import scoped_kernel_reference as sk
import context_morphisms_reference as cm
import typed_reduction_reference as tr

PAIR=sk.Pair(sk.Star(),sk.Star(),sk.Sigma(sk.Unit(),sk.Unit()))

class PreservationExamples(unittest.TestCase):
    def test_pi_beta(self):
        t=sk.App(sk.Lam(sk.Unit(),sk.Var(0)),sk.Star())
        self.assertEqual(tr.check_step((),t),tr.CheckedStep('Π-β',t,sk.Star(),sk.Unit()))

    def test_zeta(self):
        t=sk.Let(sk.Unit(),sk.Star(),sk.Var(0))
        self.assertEqual(tr.check_step((),t).after,sk.Star())

    def test_sigma_first_beta(self):
        self.assertEqual(tr.check_step((),sk.Fst(PAIR)).rule,'Σ-β₁')

    def test_sigma_second_beta(self):
        self.assertEqual(tr.check_step((),sk.Snd(PAIR)).rule,'Σ-β₂')

    def test_j_beta(self):
        t=sk.J(sk.Unit(),sk.Star(),sk.Unit(),sk.Star(),sk.Star(),sk.Refl(sk.Unit(),sk.Star()))
        self.assertEqual(tr.check_step((),t).after,sk.Star())

    def test_open_beta_non_capture(self):
        ctx=(sk.Unit(),)
        t=sk.App(sk.Lam(sk.Unit(),sk.Var(1)),sk.Var(0))
        self.assertEqual(tr.check_step(ctx,t).after,sk.Var(0))

    def test_root_only_not_redex(self):
        with self.assertRaises(tr.NotRedex):tr.check_step((),sk.Star())

    def test_ill_typed_redex_rejected(self):
        t=sk.App(sk.Lam(sk.Unit(),sk.Var(0)),sk.Unit())
        with self.assertRaises(sk.KernelError):tr.check_step((),t)

    def test_bad_j_endpoint_is_not_admitted(self):
        t=sk.J(sk.Unit(),sk.Star(),sk.Unit(),sk.Star(),sk.Star(),sk.Refl(sk.Unit(),sk.Unit()))
        with self.assertRaises(sk.KernelError):tr.reduce_root(t,0)

    def test_unsupported_reduction_not_silently_accepted(self):
        with self.assertRaises(tr.NotRedex):tr.reduce_root(sk.Fst(sk.Var(0)),1)

    def test_bad_context_rejected(self):
        with self.assertRaises(sk.KernelError):
            tr.check_step((sk.Star(),),sk.App(sk.Lam(sk.Unit(),sk.Var(0)),sk.Star()))

    def test_typed_substitution_composition_dependent_fibre(self):
        source=(sk.Sort(0),sk.Var(0))
        middle=(sk.Sort(0),sk.Var(0))
        dest=()
        sigma=cm.identity_substitution(2)
        tau=cm.Substitution(2,0,(sk.Star(),sk.Unit()))
        self.assertEqual(tr.transport_composition(source,middle,dest,sigma,tau,sk.Var(0)),
                         (sk.Star(),sk.Unit()))

    def test_typed_substitution_composition_identity_proof(self):
        src=(sk.Unit(),)
        sigma=cm.identity_substitution(1)
        tau=cm.Substitution(1,0,(sk.Star(),))
        term=sk.Refl(sk.Unit(),sk.Var(0))
        out, ty=tr.transport_composition(src,src,(),sigma,tau,term)
        self.assertEqual(out,sk.Refl(sk.Unit(),sk.Star()))
        self.assertEqual(ty,sk.Id(sk.Unit(),sk.Star(),sk.Star()))

    def test_counterfeit_telescope_morphism_rejected(self):
        src=(sk.Sort(0),sk.Var(0))
        with self.assertRaises(sk.KernelError):
            tr.transport_composition(src,src,(),cm.identity_substitution(2),
                                     cm.Substitution(2,0,(sk.Unit(),sk.Unit())),sk.Var(0))

    def test_mismatched_morphisms_rejected(self):
        with self.assertRaises(cm.IllScoped):
            tr.transport_composition((),(),(),cm.identity_substitution(0),
                                     cm.identity_substitution(1),sk.Unit())


if __name__=='__main__':unittest.main()
