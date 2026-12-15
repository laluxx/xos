"""Executable reference properties for Cycle 20 (not native soundness proof)."""
from __future__ import annotations
import random
import unittest
from scoped_kernel_reference import (
    Var,Sort,Pi,Lam,App,Sigma,Pair,Fst,Snd,Unit,Star,Id,Refl,J,Let,Ann,
    KernelError,Unknown,scoped,require_scoped,shift,instantiate,normal,
    convertible,synth,check,extend,check_closed,level_of,validate_context
)

class ScopeProperties(unittest.TestCase):
    def test_variable_bounds(self):
        self.assertTrue(scoped(Var(0),1))
        self.assertFalse(scoped(Var(0),0))
        self.assertFalse(scoped(Var(-1),2))
        self.assertFalse(scoped(Var(True),1))
        self.assertFalse(scoped(Var(3),3))
    def test_scope_in_pi_sigma_lambda(self):
        for ctor in (Pi,Sigma,Lam):
            self.assertTrue(scoped(ctor(Unit(),Var(0)),0))
            self.assertFalse(scoped(ctor(Unit(),Var(1)),0))
    def test_scope_in_j_has_two_binders_exactly(self):
        ok=J(Unit(),Star(),Id(Unit(),Var(1),Var(0)),Star(),Star(),Refl(Unit(),Star()))
        bad=J(Unit(),Star(),Id(Unit(),Var(2),Var(0)),Star(),Star(),Refl(Unit(),Star()))
        self.assertTrue(scoped(ok,0))
        self.assertFalse(scoped(bad,0))
    def test_shift_lift_under_binder_and_j(self):
        e=Lam(Unit(),App(Var(0),Var(1)))
        self.assertEqual(shift(e,1),Lam(Unit(),App(Var(0),Var(2))))
        j=J(Unit(),Var(0),App(Var(1),Var(2)),Var(0),Var(0),Var(0))
        self.assertEqual(shift(j,1).motive,App(Var(1),Var(3)))
    def test_simultaneous_substitution_order(self):
        motive=Id(Unit(),Var(1),Var(0))
        self.assertEqual(instantiate(motive,(Star(),Var(0))),Id(Unit(),Var(0),Star()))
    def test_simultaneous_substitution_is_not_sequential_capture(self):
        body=Lam(Unit(),App(Var(1),Var(2)))
        self.assertEqual(instantiate(body,(Var(1),Var(0))),Lam(Unit(),App(Var(2),Var(1))))
    def test_substitution_identity(self):
        for n in range(1,8):
            for i in range(n):
                self.assertEqual(instantiate(Var(i),()),Var(i))
    def test_shift_composition_on_generated_terms(self):
        rng=random.Random(0xC020)
        for _ in range(300):
            n=rng.randrange(1,20);i=rng.randrange(n)
            k=rng.randrange(0,6);j=rng.randrange(0,6)
            e=Lam(Unit(),App(Var(0),Var(i+1)))
            self.assertEqual(shift(shift(e,k),j),shift(e,k+j))
    def test_context_prefix_lookup_weakens_types(self):
        ctx=extend(extend((),Sort(0)),Var(0))
        self.assertEqual(synth(ctx,Var(0)),Var(1))
        self.assertEqual(synth(ctx,Var(1)),Sort(0))
    def test_reject_malformed_open_context(self):
        with self.assertRaises(KernelError):extend((),Var(0))
    def test_reject_unchecked_context_telescope(self):
        # A raw tuple is not a derivation that every declaration is a type.
        with self.assertRaises(KernelError):synth((Star(),),Var(0))
        with self.assertRaises(KernelError):check((Star(),),Var(0),Star())
        with self.assertRaises(KernelError):validate_context((Unit(),Var(1)))
    def test_reject_scope_smuggling_via_annotation(self):
        with self.assertRaises(KernelError):synth((),Ann(Star(),Var(0)))

class DependentRules(unittest.TestCase):
    def test_universe_identity_function(self):
        term=Lam(Sort(0),Lam(Var(0),Var(0)))
        ty=Pi(Sort(0),Pi(Var(0),Var(1)))
        check_closed(term,ty)
        self.assertEqual(synth((),ty),Sort(1))
    def test_beta_open_and_closed(self):
        term=App(Lam(Unit(),Var(0)),Star())
        self.assertEqual(normal(term),Star())
        self.assertTrue(convertible(App(Lam(Unit(),Var(0)),Var(0)),Var(0),1))
    def test_dependent_pair_and_projections(self):
        sig=Sigma(Sort(0),Var(0))
        pair=Pair(Unit(),Star(),sig)
        self.assertEqual(synth((),pair),sig)
        self.assertEqual(normal(Fst(pair)),Unit())
        self.assertEqual(normal(Snd(pair)),Star())
        self.assertTrue(convertible(synth((),Snd(pair)),Unit()))
    def test_sigma_bad_fibre_rejected(self):
        with self.assertRaises(KernelError):synth((),Pair(Unit(),Unit(),Sigma(Sort(0),Var(0))))
    def test_j_full_dependent_motive(self):
        # Γ = (A : U0, a : A) ; Γ,y:A,p:Id A a y
        ctx=extend(extend((),Sort(0)),Var(0))
        A=Var(1);a=Var(0)
        path_ty=Id(Var(3),Var(2),Var(1))
        motive=Id(path_ty,Var(0),Var(0))
        base=Refl(Id(A,a,a),Refl(A,a))
        j=J(A,a,motive,base,a,Refl(A,a))
        expected=Id(Id(A,a,a),Refl(A,a),Refl(A,a))
        self.assertTrue(convertible(synth(ctx,j),expected,2))
        self.assertTrue(convertible(j,base,2))
    def test_j_raw_reflexivity_endpoint_mismatch_rejected(self):
        # NbE must not equate invalid J endpoints merely because path is refl.
        malformed=J(Unit(),Star(),Unit(),Star(),Unit(),Refl(Unit(),Star()))
        with self.assertRaises(KernelError):normal(malformed)
    def test_bad_j_base_rejected(self):
        j=J(Unit(),Star(),Id(Unit(),Var(1),Var(1)),Star(),Star(),Refl(Unit(),Star()))
        with self.assertRaises(KernelError):synth((),j)
    def test_nontrivial_j_path_remains_neutral(self):
        # In Γ = (a: Unit, b:Unit, q: Id Unit a b), q is neutral.
        ctx=extend(extend(extend((),Unit()),Unit()),Id(Unit(),Var(1),Var(0)))
        motive=Unit()
        j=J(Unit(),Var(2),motive,Star(),Var(1),Var(0))
        self.assertEqual(synth(ctx,j),Unit())
        self.assertEqual(normal(j,len(ctx)),j)
    def test_universe_not_type_in_type(self):
        with self.assertRaises(KernelError):check_closed(Sort(0),Sort(0))
    def test_non_cumulative(self):
        with self.assertRaises(KernelError):check((),Sort(0),Sort(2))
    def test_no_equality_reflection(self):
        self.assertFalse(convertible(Var(0),Var(1),2))
    def test_unknown_name_cannot_be_encoded(self):
        with self.assertRaises(KernelError):synth((),Var(0))
    def test_zeta_and_annotation(self):
        tm=Ann(Let(Unit(),Star(),Var(0)),Unit())
        self.assertEqual(normal(tm),Star())
        check_closed(tm,Unit())
    def test_normalization_is_idempotent_on_well_typed(self):
        terms=(Unit(),Star(),Lam(Unit(),Var(0)),
               App(Lam(Unit(),Var(0)),Star()),
               Fst(Pair(Star(),Star(),Sigma(Unit(),Unit()))))
        for term in terms:self.assertEqual(normal(normal(term)),normal(term))
    def test_budget_exhaustion_never_returns_false(self):
        with self.assertRaises(Unknown):convertible(App(Lam(Unit(),Var(0)),Star()),Star(),fuel=1)
        with self.assertRaises(Unknown):normal(Lam(Unit(),Var(0)),fuel=1)
    def test_ill_formed_annotation_rejected(self):
        with self.assertRaises(KernelError):check_closed(Ann(Star(),Sort(0)),Unit())
    def test_beta_preserves_known_types(self):
        term=App(Lam(Unit(),Var(0)),Star())
        check_closed(term,Unit())
        check_closed(normal(term),Unit())

if __name__=='__main__':unittest.main()
