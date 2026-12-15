"""Cycle 23: laws as bounded executable obligations, not a formal proof."""
from __future__ import annotations
import itertools
import random
import unittest
import scoped_kernel_reference as s
import context_morphisms_reference as m


def samples(n):
    terms=[s.Unit(),s.Star(),s.Sort(0),s.Sort(1)]
    terms.extend(s.Var(i) for i in range(n))
    b=s.Var(0)
    for ctor in (s.Pi,s.Sigma,s.Lam):terms.append(ctor(s.Unit(),b))
    terms.extend((s.App(s.Lam(s.Unit(),b),s.Star()),
                  s.Pair(s.Star(),s.Star(),s.Sigma(s.Unit(),s.Unit())),
                  s.Fst(s.Pair(s.Star(),s.Star(),s.Sigma(s.Unit(),s.Unit()))),
                  s.Snd(s.Pair(s.Star(),s.Star(),s.Sigma(s.Unit(),s.Unit()))),
                  s.Id(s.Unit(),s.Star(),s.Star()),
                  s.Refl(s.Unit(),s.Star()),
                  s.Let(s.Unit(),s.Star(),s.Var(0)),
                  s.Ann(s.Star(),s.Unit()),
                  s.J(s.Unit(),s.Star(),s.Var(1),s.Star(),s.Star(),s.Refl(s.Unit(),s.Star()))))
    if n:
        terms.extend((s.Pi(s.Unit(),s.Var(1)),
                      s.Sigma(s.Unit(),s.Var(1)),
                      s.Lam(s.Unit(),s.Var(1)),
                      s.J(s.Unit(),s.Var(0),s.Var(2),s.Var(0),s.Var(0),s.Var(0))))
    return terms


class ArityAndScoping(unittest.TestCase):
    def test_invalid_renamings(self):
        for args in [(-1,0,()),(1,0,(0,)),(2,2,(0,)),(1,2,(2,)),(1,2,(-1,)),(1,2,(True,))]:
            with self.subTest(args=args), self.assertRaises(m.IllScoped):m.Renaming(*args)
    def test_invalid_substitutions(self):
        for args in [(1,0,(s.Var(0),)),(1,2,()),(1,2,(s.Var(2),)),(-1,0,())]:
            with self.subTest(args=args), self.assertRaises(m.IllScoped):m.Substitution(*args)
    def test_incompatible_composition(self):
        with self.assertRaises(m.IllScoped):m.compose_renaming(m.identity_renaming(1),m.identity_renaming(2))
        with self.assertRaises(m.IllScoped):m.compose_substitution(m.identity_substitution(1),m.identity_substitution(2))
    def test_ill_scoped_input_rejected(self):
        with self.assertRaises(s.KernelError):m.rename(s.Var(1),m.identity_renaming(1))
        with self.assertRaises(s.KernelError):m.substitute(s.Var(1),m.identity_substitution(1))
    def test_unsupported_constructor_rejected(self):
        with self.assertRaises((s.KernelError,m.IllScoped)):
            m.rename(object(),m.identity_renaming(0))


class AlgebraicLaws(unittest.TestCase):
    def test_renaming_identity_exhaustive(self):
        for n in range(4):
            for t in samples(n):
                with self.subTest(n=n,t=t):self.assertEqual(m.rename(t,m.identity_renaming(n)),t)
    def test_substitution_identity_exhaustive(self):
        for n in range(4):
            for t in samples(n):
                with self.subTest(n=n,t=t):self.assertEqual(m.substitute(t,m.identity_substitution(n)),t)
    def test_renaming_equals_variable_substitution(self):
        for n in range(3):
            for k in range(1,4):
                for row in itertools.product(range(k),repeat=n):
                    rho=m.Renaming(n,k,row)
                    for t in samples(n):
                        with self.subTest(row=row,t=t):
                            self.assertEqual(m.rename(t,rho),m.substitute(t,m.renaming_as_substitution(rho)))
    def test_renaming_composition(self):
        for n in range(3):
            for middle in range(1,3):
                for last in range(1,3):
                    for rows in itertools.product(range(middle),repeat=n):
                        rho=m.Renaming(n,middle,rows)
                        for second in itertools.product(range(last),repeat=middle):
                            tau=m.Renaming(middle,last,second)
                            comp=m.compose_renaming(rho,tau)
                            for t in samples(n):
                                self.assertEqual(m.rename(m.rename(t,rho),tau),m.rename(t,comp))
    def test_substitution_composition(self):
        for n in range(3):
            for mid in range(1,3):
                sigma=m.Substitution(n,mid,tuple(s.Var(i%mid) if i%2==0 else s.Star() for i in range(n)))
                tau=m.Substitution(mid,2,tuple(s.Var(i%2) if i%2==0 else s.Star() for i in range(mid)))
                for t in samples(n):
                    self.assertEqual(m.substitute(m.substitute(t,sigma),tau),
                                     m.substitute(t,m.compose_substitution(sigma,tau)))
    def test_left_right_substitution_identity(self):
        for n in range(4):
            sigma=m.Substitution(n,2,tuple(s.Var(i%2) for i in range(n)))
            self.assertEqual(m.compose_substitution(m.identity_substitution(n),sigma),sigma)
            self.assertEqual(m.compose_substitution(sigma,m.identity_substitution(2)),sigma)
    def test_double_lift_preserves_j_motive(self):
        sigma=m.Substitution(1,2,(s.Var(1),))
        j=s.J(s.Unit(),s.Var(0),s.Var(2),s.Var(0),s.Var(0),s.Var(0))
        got=m.substitute(j,sigma)
        self.assertEqual(got.motive,s.Var(3))
        self.assertEqual(got.anchor,s.Var(1))
    def test_rename_under_j_preserves_new_endpoint_and_proof(self):
        rho=m.Renaming(1,2,(1,))
        j=s.J(s.Unit(),s.Var(0),s.App(s.Var(1),s.Var(0)),s.Star(),s.Var(0),s.Var(0))
        result=m.rename(j,rho)
        self.assertEqual(result.motive,s.App(s.Var(1),s.Var(0)))
        self.assertEqual(result.target,s.Var(1))
    def test_lifting_intertwines_action(self):
        for n in range(3):
            rho=m.Renaming(n,n+1,tuple(i+1 for i in range(n)))
            sigma=m.renaming_as_substitution(rho)
            for t in samples(n+1):
                self.assertEqual(m.rename(t,m.lift_renaming(rho)),m.substitute(t,m.lift_substitution(sigma)))
    def test_congruence_with_reference_instantiate(self):
        for n in range(4):
            sigma=m.Substitution(n,2,tuple(s.Var(i%2) for i in range(n)))
            for t in samples(n):
                self.assertEqual(m.substitute(t,sigma),s.instantiate(t,sigma.images))
    def test_free_variable_weakening(self):
        for n in range(4):
            for t in samples(n):
                self.assertEqual(m.rename(t,m.drop_newest(n)),s.shift(t,1))


class DependentJudgmentTransport(unittest.TestCase):
    def test_empty_context_maps_into_any_valid_target(self):
        target=(s.Sort(0),s.Var(0))
        self.assertTrue(m.typed_substitution((),target,m.Substitution(0,2,())))
    def test_identity_dependent_telescope(self):
        gamma=(s.Sort(0),s.Var(0),s.Id(s.Var(1),s.Var(0),s.Var(0)))
        self.assertTrue(m.typed_substitution(gamma,gamma,m.identity_substitution(3)))
    def test_weakening_of_dependent_telescope(self):
        gamma=(s.Sort(0),s.Var(0))
        delta=s.extend(gamma,s.Unit())
        rho=m.drop_newest(2)
        self.assertTrue(m.typed_renaming(gamma,delta,rho))
        self.assertEqual(m.typing_transport(gamma,delta,m.renaming_as_substitution(rho),s.Var(0)),
                         (s.Var(1),s.Var(2)))
    def test_nontrivial_dependent_substitution(self):
        source=(s.Sort(0),s.Var(0))
        sigma=m.Substitution(2,0,(s.Star(),s.Unit()))
        self.assertTrue(m.typed_substitution(source,(),sigma))
        self.assertEqual(m.typing_transport(source,(),sigma,s.Var(0)),(s.Star(),s.Unit()))
    def test_dependent_lift_typed(self):
        src=(s.Sort(0),s.Var(0))
        sigma=m.Substitution(2,0,(s.Star(),s.Unit()))
        extended=m.lift_typed(src,(),sigma,s.Var(1))
        self.assertEqual(extended[0][-1],s.Var(1))
        self.assertEqual(extended[1][-1],s.Unit())
        self.assertEqual(extended[2].images,(s.Var(0),s.Star(),s.Unit()))
    def test_rejects_incorrect_dependent_fibre(self):
        source=(s.Sort(0),s.Var(0))
        bad=m.Substitution(2,0,(s.Unit(),s.Unit()))
        with self.assertRaises(s.KernelError):m.typed_substitution(source,(),bad)
    def test_rejects_ill_formed_source_telescope(self):
        with self.assertRaises(s.KernelError):m.typed_substitution((s.Var(0),),(),m.Substitution(1,0,(s.Star(),)))
    def test_rejects_ill_formed_destination_telescope(self):
        with self.assertRaises(s.KernelError):m.typed_substitution((),(s.Star(),),m.Substitution(0,1,()))
    def test_rejects_wrong_telescope_lengths(self):
        with self.assertRaises(m.IllScoped):m.typed_substitution((s.Unit(),),(),m.Substitution(0,0,()))
    def test_transport_beta_redex(self):
        src=(s.Unit(),)
        sigma=m.Substitution(1,0,(s.Star(),))
        term=s.App(s.Lam(s.Unit(),s.Var(1)),s.Var(0))
        self.assertEqual(m.typing_transport(src,(),sigma,term),(s.App(s.Lam(s.Unit(),s.Star()),s.Star()),s.Unit()))
    def test_transport_identity_refl(self):
        src=(s.Unit(),)
        sigma=m.Substitution(1,0,(s.Star(),))
        term=s.Refl(s.Unit(),s.Var(0))
        out, ty=m.typing_transport(src,(),sigma,term)
        self.assertEqual(out,s.Refl(s.Unit(),s.Star()))
        self.assertEqual(ty,s.Id(s.Unit(),s.Star(),s.Star()))
    def test_transport_dependent_j(self):
        src=(s.Unit(),)
        sigma=m.Substitution(1,0,(s.Star(),))
        term=s.J(s.Unit(),s.Var(0),s.Id(s.Id(s.Unit(),s.Var(2),s.Var(1)),s.Var(0),s.Var(0)),
                 s.Refl(s.Id(s.Unit(),s.Var(0),s.Var(0)),s.Refl(s.Unit(),s.Var(0))),
                 s.Var(0),s.Refl(s.Unit(),s.Var(0)))
        result,_=m.typing_transport(src,(),sigma,term)
        self.assertIsInstance(result,s.J)
        self.assertTrue(s.scoped(result,0))


if __name__=='__main__':unittest.main()
