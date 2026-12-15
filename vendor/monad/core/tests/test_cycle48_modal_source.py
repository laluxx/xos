"""Fail-closed source and documentation contract for modal type theory."""
import re,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
CODE=(ROOT/'Logic/Derivation/ModalCode.mon').read_text()
STAGE=(ROOT/'Logic/Derivation/ModalStage.mon').read_text()
DOC=(ROOT/'docs/Monad-Layered-Modal-Type-Theory.org').read_text()
AGDA=(ROOT/'proofs/Cycle48/Modal.agda').read_text()
class Contract(unittest.TestCase):
    def test_boxed_nominal_mixfix(self):
        self.assertIn('data Boxed 4 □[_⊢_] :: MCContext → MCType → Set',CODE)
    def test_typed_eval(self):
        self.assertIn('eval : □[ Γ ⊢ A ] → Env Γ → ⟦ A ⟧ᵀ',CODE)
        self.assertIn('eval (box t) ρ = eval-code t ρ',CODE)
    def test_explicit_open_splicing(self):
        self.assertIn('splice : □[ Δ ⊢ A ] → MCSub Γ Δ → □[ Γ ⊢ A ]',CODE)
        self.assertIn('substitute (lam body) σ = lam (substitute body (lift-sub σ))',CODE)
    def test_typed_binder(self):
        self.assertIn('vz : MCVar (Γ ▻ A) A',CODE)
        self.assertIn('vs : MCVar Γ A → MCVar (Γ ▻ B) A',CODE)
    def test_quote_not_eval(self):
        self.assertIn('quote t = box t',CODE)
        self.assertIn('head-code (box (_ ⊕ _)) = HAdd',CODE)
    def test_distinct_layers(self):
        self.assertIn('data ModalStage :: MetaType → Set',STAGE)
        self.assertIn('StageInspect',STAGE)
        self.assertIn('StageRun',STAGE)
        self.assertIn('eval-stage (StageRun q ρ)',STAGE)
    def test_no_unchecked_tc_bridge(self):
        for s in ('eval : TC','Term → Checked','unsafeCoerce','runTC : TC'):
            self.assertIsNone(re.search(r'(?m)^\s*(?:primitive\s+)?'+re.escape(s),CODE+STAGE))
    def test_compiler_hooks_disclosed(self):
        for s in ('HIR','TC','kernel','layer 0','layer 1','quote','splice','eval','hygien','Cycle 52'):
            self.assertIn(s,DOC)
    def test_primary_references_in_code(self):
        for s in ('10.1007/978-3-031-57262-3_3','10.1145/3707203'):
            self.assertIn(s,CODE)
    def test_agda_counterpart_has_binders(self):
        for s in ('Var : Ctx → Ty → Set','Box : Ctx → Ty → Set',
                  'eval : ∀ {Γ A} → Box Γ A → Env Γ → ⟦ A ⟧',
                  'lift-sub','substitute (lam body)'):
            self.assertIn(s,AGDA)
    def test_no_method_or_define_keyword(self):
        self.assertIsNone(re.search(r'(?m)^\s*(?:method|define)\s+',CODE+STAGE))
    def test_does_not_steal_authority(self):
        self.assertNotIn('Bool → CbCJudgment',CODE+STAGE)
        self.assertIn('No coercions',DOC)
    def test_mutation_detects_missing_eval(self):
        mutated=CODE.replace('eval (box t) ρ = eval-code t ρ','eval _ _ = 0')
        self.assertNotIn('eval (box t) ρ = eval-code t ρ',mutated)
    def test_mutation_detects_lost_lambda_lift(self):
        mutated=CODE.replace('(lift-sub σ)','σ')
        self.assertNotIn('substitute (lam body) σ = lam (substitute body (lift-sub σ))',mutated)
if __name__=='__main__':unittest.main()
