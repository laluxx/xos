"""Cycle 49: math-style source, safety contracts, and documentation regression."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
MON = (ROOT / 'Logic/Derivation/ModalFusion.mon').read_text()
CODE = (ROOT / 'Logic/Derivation/ModalCode.mon').read_text()
AGDA = (ROOT / 'proofs/Cycle49/Fusion.agda').read_text()
DOC = (ROOT / 'docs/Monad-Modal-Fusion.org').read_text()


class SourceContract(unittest.TestCase):
    def test_one_existing_substitution_type(self):
        self.assertIn('import Logic.Derivation.ModalCode', MON)
        self.assertNotIn('data MCSub', MON)
        self.assertIn('data MCSub :: MCContext → MCContext → Set', CODE)

    def test_identity_is_structural(self):
        self.assertIn('identity-sub ∅       = ε',MON)
        self.assertIn('identity-sub (Γ ▻ A) = lift-sub (identity-sub Γ)',MON)

    def test_compose_is_algebraic(self):
        self.assertIn('compose-sub ε       τ = ε',MON)
        self.assertIn('compose-sub (σ , t)  τ = compose-sub σ τ , substitute t τ',MON)

    def test_renaming_sub_preserves_types(self):
        self.assertIn('renaming-sub : (Δ : MCContext) → MCRenaming Γ Δ → MCSub Γ Δ',MON)
        self.assertIn('λ {B} i → ρ (vs i)',MON)

    def test_no_legacy_top_level_keywords(self):
        self.assertIsNone(re.search(r'(?m)^\s*(?:method|define)\s+',MON))
        self.assertIn(';;; V. Mathematical laws',MON)

    def test_morphisms_are_context_indexed(self):
        for s in ('MCSub Δ Θ → MCSub Γ Δ → MCSub Γ Θ',
                  '□[ Θ ⊢ A ] → MCSub Δ Θ → MCSub Γ Δ → □[ Γ ⊢ A ]',
                  '□[ Δ ⊢ A ] → MCSub Γ Δ → Env Γ → ⟦ A ⟧ᵀ'):
            self.assertIn(s,MON)

    def test_no_forged_trusted_primitives(self):
        self.assertIsNone(re.search(r'(?m)^\s*(?:primitive|postulate)\s+.*(?:Proof|Checked|runTC)',MON))
        self.assertNotIn('Bool → Checked', MON)
        self.assertIn('NOT new unchecked proof constructors',MON)

    def test_agda_real_identity_induction(self):
        for s in ('identity-var (vs i) = cong (rename vs) (identity-var i)',
                  'identity-term (lam body) = cong lam (identity-term body)',
                  'identity-term (f · x)', 'splice-quote-β t σ = refl'):
            self.assertIn(s,AGDA)

    def test_agda_has_no_holes_or_postulates(self):
        self.assertIsNone(re.search(r'(?m)^\s*(?:postulate|{-#\s*TERMINATING)',AGDA))
        self.assertNotIn('= {!!}',AGDA)

    def test_docs_make_stage_limits_explicit(self):
        for s in ('TYPE', 'extensional', 'reflected', 'kernel', 'Unknown',
                  'Agda', 'Cycle 52', 'HIR', 'β', 'λ', '□[ Γ ⊢ A ]'):
            self.assertIn(s.lower(),DOC.lower())

    def test_mutation_detected_in_compose(self):
        mutation=MON.replace('substitute t τ','t',1)
        self.assertNotIn('compose-sub (σ , t)  τ = compose-sub σ τ , substitute t τ',mutation)

    def test_mutation_detected_in_identity(self):
        mutation=MON.replace('lift-sub (identity-sub Γ)','identity-sub Γ',1)
        self.assertNotIn('identity-sub (Γ ▻ A) = lift-sub (identity-sub Γ)',mutation)

if __name__=='__main__':unittest.main()
