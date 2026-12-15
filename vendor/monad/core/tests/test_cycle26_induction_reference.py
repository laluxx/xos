"""Finite reference checks for Cycle 26's *proposed* parametric Agda lemmas."""
import unittest
import context_morphisms_reference as cm
import scoped_kernel_reference as sk
import cycle26_induction_reference as ref


class ScopedConstructors(unittest.TestCase):
    def test_exact_constructor_coverage(self):
        self.assertEqual(set(ref.representative_terms(1)),set(ref.CONSTRUCTORS))

    def test_all_representatives_scoped(self):
        for n in (1,2,3):
            for name,e in ref.representative_terms(n).items():
                with self.subTest(scope=n,constructor=name):
                    self.assertTrue(sk.scoped(e,n))

    def test_double_j_scope(self):
        t=ref.representative_terms(1)['J']
        self.assertEqual(t.motive,sk.Id(sk.Var(2),sk.Var(0),sk.Var(1)))
        self.assertTrue(sk.scoped(t.motive,3))
        self.assertFalse(sk.scoped(t.motive,2))

    def test_reject_zero_scope_representative(self):
        with self.assertRaises(ValueError):ref.representative_terms(0)


class StructuralLaws(unittest.TestCase):
    def test_small_scopes_exhaustive(self):
        trials=0
        for n in (1,2):
            cases=ref.representative_terms(n)
            for m in (1,2):
                for k in (1,2):
                    for r in ref.all_renamings(n,m):
                        for t in ref.all_renamings(m,k):
                            for name,e in cases.items():
                                with self.subTest(n=n,m=m,k=k,name=name):
                                    self.assertTrue(ref.first_order_laws(e,n,r,t))
                                trials+=1
        self.assertGreaterEqual(trials,200)

    def test_j_double_binder_maps_original_free_index(self):
        # Γ has #0. Its image crosses two proof-motive binders.
        r=cm.Renaming(1,3,(2,))
        t=cm.Renaming(3,2,(1,0,1))
        j=ref.representative_terms(1)['J']
        self.assertTrue(ref.first_order_laws(j,1,r,t))
        self.assertEqual(cm.rename(j,r).motive.ty,sk.Var(4))
        self.assertEqual(cm.rename(j,r).motive.left,sk.Var(0))
        self.assertEqual(cm.rename(j,r).motive.right,sk.Var(1))

    def test_lift_renaming_composition_all_depths(self):
        for n in (0,1,2):
            for m in (1,2):
                for k in (1,2):
                    for r in ref.all_renamings(n,m):
                        for t in ref.all_renamings(m,k):
                            for depth in (0,1,2,3):
                                self.assertTrue(ref.lift_comp_pointwise(r,t,depth=depth))

    def test_lifted_identity_substitution(self):
        for n in range(5):
            for depth in range(5):
                self.assertTrue(ref.lift_sub_id(n,depth))

    def test_invalid_maps_not_accepted(self):
        with self.assertRaises(cm.IllScoped):cm.Renaming(2,1,(0,1))
        with self.assertRaises(ValueError):ref.lift_comp_pointwise(
            cm.Renaming(1,2,(0,)),cm.Renaming(1,1,(0,)),depth=2)

    def test_counterexample_diagnostic(self):
        # A bad J renamer that fails to lift twice must be rejected.
        j=ref.representative_terms(1)['J']
        r=cm.Renaming(1,2,(1,))
        proper=cm.rename(j,r)
        # A single lift cannot even map the two-binder motive's source scope.
        with self.assertRaises(sk.KernelError):
            cm.rename(j.motive,cm.lift_renaming(r))
        self.assertEqual(proper.motive.ty,sk.Var(3))

if __name__=='__main__':unittest.main()
