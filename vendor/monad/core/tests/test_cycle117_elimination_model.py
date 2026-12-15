"""Independent closure-based NbE oracle, not execution of Monad's proof builders.

The oracle infers whole applications/projections afresh. It does not implement
ApplicationTransportChecked, context transport, or the spine algorithm.
"""
import random
import unittest
import scoped_kernel_reference as k

U=k.Unit();STAR=k.Star();V=k.Var
FAMILY=k.Id(U,V(0),V(0))
FUNCTION=k.Lam(U,k.Refl(U,V(0)))
PAIR=k.Pair(STAR,k.Refl(U,STAR),k.Sigma(U,FAMILY))


def beta_type(ty,depth=1):
    for _ in range(depth):
        ty=k.App(k.Lam(k.Sort(0),V(0)),ty)
    return ty


def sigma_agrees(ctx,left,right):
    # Whole-type formation on both sides precedes semantic conversion.
    a,b=k.synth(ctx,left),k.synth(ctx,right)
    if a!=b or not isinstance(a,k.Sort):raise k.KernelError('sort mismatch')
    return k.convertible(left,right,len(ctx))


class IndependentDependentElimination(unittest.TestCase):
    def test_converted_sigma_with_genuinely_dependent_family(self):
        self.assertTrue(sigma_agrees((),k.Sigma(U,FAMILY),
            k.Sigma(beta_type(U),beta_type(FAMILY))))

    def test_fibre_changes_when_the_actual_argument_changes(self):
        # Open x,y : Unit are distinct neutrals: unit eta is not assumed.
        ctx=(U,U)
        x,y=V(1),V(0)
        left=k.instantiate(FAMILY,(x,));right=k.instantiate(FAMILY,(y,))
        self.assertFalse(k.convertible(left,right,len(ctx)))
        k.check(ctx,k.App(FUNCTION,x),left)
        with self.assertRaises(k.KernelError):k.check(ctx,k.App(FUNCTION,x),right)

    def test_whole_dependent_application_at_both_fibres(self):
        application=k.App(FUNCTION,STAR)
        original=k.instantiate(FAMILY,(STAR,))
        common=k.instantiate(beta_type(FAMILY),(STAR,))
        k.check((),application,original);k.check((),application,common)
        self.assertEqual(k.normal(original),k.normal(common))

    def test_two_step_spine_keeps_the_outer_argument(self):
        # The second binder must not capture the outer endpoint.
        ctx=(U,U)
        f=k.Lam(U,k.Lam(U,k.Refl(U,V(1))))
        application=k.App(k.App(f,V(1)),V(0))
        k.check(ctx,application,k.Id(U,V(1),V(1)))
        with self.assertRaises(k.KernelError):
            k.check(ctx,application,k.Id(U,V(0),V(0)))

    def test_projection_type_mentions_the_original_pair(self):
        got=k.synth((),k.Snd(PAIR))
        expected=k.Id(U,k.Fst(PAIR),k.Fst(PAIR))
        self.assertEqual(got,expected)
        self.assertNotEqual(got,k.Id(U,STAR,STAR))
        self.assertTrue(k.convertible(got,k.Id(U,STAR,STAR)))

    def test_neutral_second_projection_does_not_guess_first_field(self):
        sigma=k.Sigma(U,FAMILY);ctx=(sigma,)
        got=k.synth(ctx,k.Snd(V(0)))
        self.assertEqual(got,k.Id(U,k.Fst(V(0)),k.Fst(V(0))))
        self.assertFalse(k.convertible(got,k.Id(U,STAR,STAR),1))

    def test_original_pair_annotation_survives_a_changed_type_view(self):
        view=k.Sigma(beta_type(U),beta_type(FAMILY))
        k.check((),PAIR,view)
        self.assertEqual(k.synth((),PAIR),PAIR.sigma)
        self.assertNotEqual(PAIR.sigma,view)

    def test_pair_second_field_in_unrelated_fibre_is_rejected(self):
        ctx=(U,U)
        pair=k.Pair(V(1),k.Refl(U,V(0)),k.Sigma(U,FAMILY))
        with self.assertRaises(k.KernelError):k.synth(ctx,pair)

    def test_different_sigma_codomain_is_rejected(self):
        self.assertFalse(sigma_agrees((),k.Sigma(U,FAMILY),
            k.Sigma(beta_type(U),U)))

    def test_different_domain_is_rejected_even_for_constant_families(self):
        self.assertFalse(sigma_agrees((),k.Sigma(U,U),
            k.Sigma(k.Pi(U,U),U)))

    def test_malformed_family_cannot_be_converted(self):
        with self.assertRaises(k.KernelError):
            sigma_agrees((),k.Sigma(U,FAMILY),k.Sigma(U,STAR))

    def test_argument_must_have_the_original_domain(self):
        with self.assertRaises(k.KernelError):k.synth((),k.App(FUNCTION,U))

    def test_exhaustion_cannot_be_positive_equality(self):
        with self.assertRaises(ValueError):
            k.convertible(U,beta_type(U),fuel=0)

    def test_two_thousand_generated_dependent_view_instances(self):
        rng=random.Random(117)
        for _ in range(2000):
            context=(U,)*rng.randint(1,5)
            endpoint=V(rng.randrange(len(context)))
            domain=beta_type(U,rng.randint(1,4))
            family=beta_type(FAMILY,rng.randint(1,4))
            self.assertTrue(sigma_agrees(context,k.Sigma(U,FAMILY),k.Sigma(domain,family)))
            term=k.App(FUNCTION,endpoint)
            original=k.instantiate(FAMILY,(endpoint,))
            common=k.instantiate(family,(endpoint,))
            k.check(context,term,original);k.check(context,term,common)
            self.assertEqual(k.normal(original,len(context)),k.normal(common,len(context)))

if __name__=='__main__':unittest.main()
