"""Exhaustive small-scope fusion and adversarial, proof-relevant J cases."""
import unittest
from itertools import product
import context_morphisms_reference as cm
import scoped_kernel_reference as sk
import cycle26_induction_reference as c26
import cycle27_fusion_reference as f


def substitutions(n,m):
    # Nontrivial *raw* maps: some images contain a binder, not only variables.
    atoms=[sk.Sort(0),sk.Unit(),sk.Star(),sk.Lam(sk.Unit(),sk.Var(0))]
    atoms += [sk.Var(i) for i in range(m)]
    for images in product(atoms,repeat=n):
        yield cm.Substitution(n,m,tuple(images))

class Fusion(unittest.TestCase):
    def test_16_constructors_three_laws(self):
        trials=0
        for n in (1,2):
            for m in (1,2):
                for k in (1,2):
                    for r in c26.all_renamings(n,m):
                        for s in substitutions(m,k):
                            for term in c26.representative_terms(n).values():
                                self.assertEqual(f.substitution_after_renaming(term,r,s).status,'AGREED_FINITE')
                                trials+=1
                    # Representative nonconstant substitutions and renamings
                    for s in substitutions(n,m):
                        for r in c26.all_renamings(m,k):
                            for term in c26.representative_terms(n).values():
                                self.assertEqual(f.renaming_after_substitution(term,s,r).status,'AGREED_FINITE')
                                trials+=1
                    for s in substitutions(n,m):
                        for u in substitutions(m,k):
                            # Rich J motive has #2 and the freshly bound #0,#1.
                            for name in ('J','Pi','Sigma','Let','Lam'):
                                t=c26.representative_terms(n)[name]
                                self.assertEqual(f.substitution_after_substitution(t,s,u).status,'AGREED_FINITE')
                                trials+=1
        self.assertGreater(trials,1500)

    def test_double_lift_naturality_all_small_maps(self):
        for n in (0,1,2):
            for m in (0,1,2):
                for k in (0,1,2):
                    for s in substitutions(n,m):
                        for u in substitutions(m,k):
                            self.assertTrue(f.double_lift_naturality(s,u))

    def test_motive_uses_all_three_indices(self):
        j=c26.representative_terms(1)['J']
        r=cm.Renaming(1,2,(1,))
        s=cm.Substitution(2,1,(sk.Star(),sk.Var(0)))
        self.assertEqual(f.substitution_after_renaming(j,r,s).status,'AGREED_FINITE')
        self.assertEqual(f.rename_as_substitution(j,r).status,'AGREED_FINITE')
        self.assertEqual(cm.rename(j,r).motive.ty,sk.Var(3))
        self.assertEqual(cm.rename(j,r).motive.left,sk.Var(0))
        self.assertEqual(cm.rename(j,r).motive.right,sk.Var(1))

    def test_wrong_double_lift_detected(self):
        j=c26.representative_terms(1)['J']
        with self.assertRaises(sk.KernelError):
            cm.substitute(j.motive,cm.lift_substitution(cm.Substitution(1,2,(sk.Var(0),))))

    def test_invalid_map_chain(self):
        t=sk.Var(0)
        with self.assertRaises(cm.IllScoped):
            f.substitution_after_renaming(t,cm.Renaming(1,2,(1,)),cm.Substitution(1,0,(sk.Unit(),)))
        with self.assertRaises(cm.IllScoped):
            f.renaming_after_substitution(t,cm.Substitution(1,0,(sk.Star(),)),cm.Renaming(1,1,(0,)))
        with self.assertRaises(cm.IllScoped):
            f.substitution_after_substitution(t,cm.Substitution(1,0,(sk.Star(),)),cm.Substitution(1,1,(sk.Unit(),)))

    def test_tiny_budget_unknown_not_certified(self):
        r=cm.Renaming(1,1,(0,))
        t=c26.representative_terms(1)['J']
        obs=f.rename_as_substitution(t,r,budget=1)
        self.assertEqual(obs.status,'UNKNOWN')
        self.assertNotEqual(obs.status,'AGREED_FINITE')

    def test_finite_observations_are_forgeable(self):
        o=f.FusionObservation('forged','AGREED_FINITE')
        self.assertEqual(o.status,'AGREED_FINITE')
        self.assertFalse(hasattr(o,'proof'))
        self.assertFalse(hasattr(o,'checked'))

    def test_capture_avoiding_snd_nested(self):
        t=sk.Let(sk.Unit(),sk.Var(0),sk.J(sk.Unit(),sk.Var(1),
             sk.App(sk.Var(2),sk.Var(3)),sk.Var(1),sk.Var(1),sk.Var(1)))
        self.assertTrue(sk.scoped(t,1))
        s=cm.Substitution(1,2,(sk.Var(1),))
        u=cm.Substitution(2,1,(sk.Var(0),sk.Star()))
        self.assertEqual(f.substitution_after_substitution(t,s,u).status,'AGREED_FINITE')

if __name__=='__main__':unittest.main()
