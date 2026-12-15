"""Mutation-resistant style & proof-boundary checks, not semantic certification."""
import sys
from pathlib import Path
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parent))
from check_cycle39_type_theory_style import CORE, TYPE_THEORY, SUPPORT, violations, preflight


class MathematicalSourceTests(unittest.TestCase):
    def test_full_scope_is_covered(self):
        self.assertGreaterEqual(len(TYPE_THEORY), 29)
        self.assertEqual(len(SUPPORT), 6)
        self.assertEqual(preflight(), [])

    def test_no_ambient_type_universe(self):
        for f in TYPE_THEORY + SUPPORT:
            with self.subTest(f=f.name):self.assertEqual(violations(f,f.read_text()),[])

    def test_top_level_keyword_regression(self):
        f=CORE/'Logic/Derivation.mon';txt=f.read_text()
        self.assertIn('search-check :',txt)
        self.assertIn('search-check fuel context term expected =',txt)
        self.assertIn('data Derivation :: Set',txt)
        self.assertEqual([x for x in ('method search-check ::','define example-term ::') if x in txt],[])

    def test_double_binder_identity_elimination_preserved(self):
        scoped=(CORE/'Logic/Derivation/ScopedKernel.mon').read_text()
        morph=(CORE/'Logic/Derivation/ContextMorphisms.mon').read_text()
        self.assertIn('SCExpr (S (S n))',scoped)
        self.assertIn('lift-renaming (lift-renaming rho)',morph)
        self.assertIn('lift-substitution (lift-substitution',morph)

    def test_proof_structures_are_not_boolean_oracle(self):
        src=(CORE/'Logic/Derivation/Equivalence.mon').read_text()
        self.assertIn('((x y : A) → x ≈ y → y ≈ x)',src)
        self.assertIn('(f : A → B)',src)
        self.assertIn('((x y : A) → x ≈ₐ y → f x ≈ᵦ f y)',src)
        self.assertNotIn('Bool → Equivalence',src)

    def test_bad_universe_is_rejected(self):
        f=CORE/'Logic/Derivation/ScopedKernel.mon'
        src=f.read_text().replace('data SCExpr :: Nat → Set','data SCExpr :: Nat → Type')
        self.assertTrue(violations(f,src))

    def test_method_regression_is_rejected(self):
        f=CORE/'Logic/Derivation.mon'
        self.assertTrue(violations(f,f.read_text()+'\nmethod injected :: Set\n'))

    def test_test_drawer_indentation_guard(self):
        f=CORE/'prelude/Data/Vec.mon'
        src=f.read_text().replace('tests\n  :total-observation:',
                                  'tests\nvec-test-pair = :total-observation:')
        self.assertIn('test drawer', ' '.join(violations(f,src)))

    def test_unchecked_constructor_is_rejected(self):
        f=CORE/'Logic/Derivation/Equivalence.mon'
        self.assertTrue(violations(f,f.read_text()+'\n  ProofFromBool : Bool → Equivalence A _≈_\n'))

    def test_mixfix_nominality(self):
        s=(CORE/'prelude/Data/Embedding.mon').read_text()
        self.assertIn('data Embedding 4 _↝_ :: Set → Set → Set',s)
        self.assertIn('AsEmbedding : Injection a b → a ↝ b',s)

    def test_preserves_source_contract_and_trust_boundary(self):
        s=(CORE/'docs/Monad-Type-Theory-Source-Standard.org').read_text()
        for x in ('Set ℓ', 'keyword-free','GADT','independent proof checker','universe'):
            self.assertIn(x,s)


if __name__=='__main__':unittest.main()
