"""Cycle 19 proof-relevant reference acceptance, rejection and metatheory probes."""
from __future__ import annotations
import random
import unittest
from dependent_core_reference import (
    Var,Sort,Pi,Lam,App,Sigma,Pair,Fst,Snd,Unit,Star,Id,Refl,J,Let,Ann,
    synth,check,check_closed,convertible,subst,free,normalize,Unknown,KernelError
)
from universe_levels_reference import Zero,Parameter,Successor,Maximum,normal,evaluate,recheck_equal

A=Var('A'); a=Var('a')

class UniverseTests(unittest.TestCase):
    def test_type_in_type_rejected(self):
        with self.assertRaises(KernelError): check_closed(Sort(0),Sort(0))
    def test_successor_hierarchy(self):
        self.assertEqual(synth((),Sort(0)),Sort(1))
        self.assertEqual(synth((),Sort(8)),Sort(9))
    def test_noncumulative_universes(self):
        with self.assertRaises(KernelError): check((),Sort(0),Sort(2))
    def test_agda_level_laws(self):
        u,v=Parameter('u'),Parameter('v')
        join=lambda x,y:Maximum(x,y)
        self.assertEqual(normal(join(u,v)),normal(join(v,u)))
        self.assertEqual(normal(join(u,u)),normal(u))
        self.assertEqual(normal(join(join(u,v),u)),normal(join(u,join(v,u))))
        self.assertEqual(normal(Successor(join(u,v))),normal(join(Successor(u),Successor(v))))
    def test_universe_simplification_sound_over_small_models(self):
        rng=random.Random(0xC019)
        u,v=Parameter('u'),Parameter('v')
        gen=[Zero(),u,v,Successor(Zero()),Successor(u),Successor(v),
             Maximum(u,v),Maximum(Successor(u),v),Successor(Maximum(u,v))]
        for _ in range(140):
            x,y=rng.choice(gen),rng.choice(gen)
            level=Maximum(Successor(x),Maximum(y,x))
            nf=normal(level)
            for us,vs in ((0,0),(0,2),(1,0),(3,1),(7,6)):
                assign={'u':us,'v':vs}
                expect=max([nf.constant]+[assign[k]+n for k,n in nf.parameters])
                self.assertEqual(evaluate(level,assign),expect)
    def test_universe_constraints_fail_closed(self):
        u=Parameter('u')
        with self.assertRaises(KeyError): recheck_equal(u,Zero(),{})
        self.assertFalse(recheck_equal(Successor(u),u,{'u':4}))

class DependentTypingTests(unittest.TestCase):
    def test_universe_poly_identity_is_a_pi_telescope(self):
        tm=Lam('A',Sort(0),Lam('x',Var('A'),Var('x')))
        expected=Pi('T',Sort(0),Pi('element',Var('T'),Var('T')))
        check_closed(tm,expected)
        self.assertEqual(synth((),expected),Sort(1))
    def test_beta_and_alpha_are_conversion_not_axioms(self):
        f=Lam('x',Unit(),Var('x'))
        self.assertTrue(convertible(App(f,Star()),Star()))
        self.assertTrue(convertible(Pi('x',Unit(),Var('x')),Pi('z',Unit(),Var('z'))))
    def test_dependent_sigma_eliminators(self):
        ty=Sigma('T',Sort(0),Var('T'))
        pair=Pair(Unit(),Star(),ty)
        self.assertEqual(synth((),pair),ty)
        self.assertTrue(convertible(Fst(pair),Unit()))
        self.assertTrue(convertible(synth((),Snd(pair)),Unit()))
        self.assertTrue(convertible(Snd(pair),Star()))
    def test_sigma_bad_second_component_rejected(self):
        with self.assertRaises(KernelError): synth((),Pair(Unit(),Unit(),Sigma('T',Sort(0),Var('T'))))
    def test_pi_application_substitutes_into_codomain(self):
        id_term=Lam('A',Sort(0),Lam('x',Var('A'),Var('x')))
        applied=App(App(id_term,Unit()),Star())
        self.assertEqual(synth((),applied),Unit())
        self.assertTrue(convertible(applied,Star()))
    def test_let_zeta_reduction_and_annotation(self):
        body=Let('u',Unit(),Star(),Var('u'))
        self.assertTrue(convertible(body,Star()))
        check_closed(Ann(body,Unit()),Unit())
    def test_refl_and_id_formation(self):
        proof=Refl(Unit(),Star())
        check_closed(proof,Id(Unit(),Star(),Star()))
        self.assertEqual(synth((),Id(Unit(),Star(),Star())),Sort(0))
    def test_full_motive_depends_on_y_and_path(self):
        ctx=(('A',Sort(0)),('a',A))
        p_type=Id(A,a,Var('y'))
        motive=Id(p_type,Var('p'),Var('p'))
        base=Refl(Id(A,a,a),Refl(A,a))
        term=J(A,a,'y','p',motive,base,a,Refl(A,a))
        self.assertTrue(convertible(synth(ctx,term),Id(Id(A,a,a),Refl(A,a),Refl(A,a))))
        self.assertTrue(convertible(term,base))
    def test_bad_j_base_rejected(self):
        with self.assertRaises(KernelError):
            synth((),J(Unit(),Star(),'y','p',Id(Unit(),Star(),Var('y')),
                       Star(),Star(),Refl(Unit(),Star())))
    def test_equality_reflection_not_permitted(self):
        self.assertFalse(convertible(Var('x'),Var('y')))
        with self.assertRaises(KernelError): synth((),Var('oracle_certificate'))
    def test_unknown_variables_and_binder_shadowing_rejected(self):
        with self.assertRaises(KernelError): synth((),Var('unbound'))
        with self.assertRaises(KernelError):
            synth((),Pi('x',Unit(),Pi('x',Unit(),Unit())))
    def test_substitution_avoids_variable_capture(self):
        original=Lam('y',Unit(),Var('x'))
        out=subst(original,'x',Var('y'))
        self.assertEqual(free(out),frozenset({'y'}))
        self.assertNotEqual(out.var,'y')
    def test_substitution_avoids_j_motive_capture(self):
        t=J(Unit(),Star(),'y','p',Id(Unit(),Var('x'),Var('y')),
            Star(),Star(),Refl(Unit(),Star()))
        result=subst(t,'x',Var('y'))
        self.assertIn('y',free(result))
        self.assertNotEqual(result.y,'y')
    def test_reduction_budget_is_not_falsehood(self):
        with self.assertRaises(Unknown): convertible(App(Lam('x',Unit(),Var('x')),Star()),Star(),budget=1)

if __name__=='__main__': unittest.main()
