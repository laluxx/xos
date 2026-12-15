"""Differential demonstrations across the independently implemented C19/C20 models."""
from __future__ import annotations
import unittest
import dependent_core_reference as N
import scoped_kernel_reference as S
from scoped_lowering_reference import lower,lower_context

class LoweringTests(unittest.TestCase):
    def test_alpha_variants_lower_to_identical_terms(self):
        a=N.Lam('x',N.Unit(),N.Var('x'))
        b=N.Lam('long_human_name',N.Unit(),N.Var('long_human_name'))
        self.assertEqual(lower(a),lower(b))
    def test_nested_lambda_capture_free(self):
        term=N.Lam('x',N.Unit(),N.Lam('y',N.Unit(),N.Var('x')))
        self.assertEqual(lower(term),S.Lam(S.Unit(),S.Lam(S.Unit(),S.Var(1))))
    def test_closed_pi_identity_matches_named_typing(self):
        tm=N.Lam('A',N.Sort(0),N.Lam('x',N.Var('A'),N.Var('x')))
        ty=N.Pi('T',N.Sort(0),N.Pi('z',N.Var('T'),N.Var('T')))
        N.check_closed(tm,ty)
        S.check_closed(lower(tm),lower(ty))
        self.assertEqual(lower(N.synth((),tm)),S.synth((),lower(tm)))
    def test_closed_pair_and_conversion(self):
        sig=N.Sigma('T',N.Sort(0),N.Var('T'))
        tm=N.Pair(N.Unit(),N.Star(),sig)
        N.check_closed(tm,sig)
        S.check_closed(lower(tm),lower(sig))
        self.assertTrue(S.convertible(lower(N.normalize(N.Snd(tm))),S.normal(lower(N.Snd(tm)))))
    def test_full_j_motive_depends_on_two_binders(self):
        ctx=(('A',N.Sort(0)),('a',N.Var('A')))
        A=N.Var('A');a=N.Var('a')
        motive=N.Id(N.Id(A,a,N.Var('y')),N.Var('p'),N.Var('p'))
        base=N.Refl(N.Id(A,a,a),N.Refl(A,a))
        term=N.J(A,a,'y','p',motive,base,a,N.Refl(A,a))
        self.assertTrue(N.convertible(N.synth(ctx,term),N.synth(ctx,base)))
        scctx=lower_context(ctx)
        sc_term=lower(term,('A','a'))
        self.assertTrue(S.convertible(S.synth(scctx,sc_term),S.synth(scctx,lower(base,('A','a'))),2))
        self.assertTrue(S.convertible(sc_term,lower(base,('A','a')),2))
    def test_unbound_free_name_rejected(self):
        with self.assertRaises(S.KernelError):lower(N.Var('ghost'))
    def test_illformed_duplicate_context_rejected(self):
        with self.assertRaises(S.KernelError):lower_context((('x',N.Unit()),('x',N.Unit())))
    def test_j_motive_colliding_names_rejected(self):
        term=N.J(N.Unit(),N.Star(),'y','y',N.Unit(),N.Star(),N.Star(),N.Refl(N.Unit(),N.Star()))
        with self.assertRaises(S.KernelError):lower(term)

if __name__=='__main__':unittest.main()
