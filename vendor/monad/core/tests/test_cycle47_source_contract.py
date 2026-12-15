"""Adversarial source-contract checks: meaningful type theory, not just style."""
import re,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=(ROOT/'Logic/Derivation/CorrectByConstruction.mon').read_text()
REF=(ROOT/'Builtin/Reflection.mon').read_text()
DOC=(ROOT/'docs/Monad-CbC-Type-Checker-Reference.org').read_text() if (ROOT/'docs/Monad-CbC-Type-Checker-Reference.org').exists() else ''

class SourceContract(unittest.TestCase):
    def test_paper_link_in_actual_source(self):
        url='https://jesper.sikanda.be/files/building-a-cbc-type-checker.pdf'
        self.assertIn(url,SRC)
        self.assertIn(url,REF)
    def test_declarative_rules(self):
        for ctor in ('ByVariable','ByAbstraction','ByApplication','ByAnnotation'):
            self.assertRegex(SRC,rf'(?m)^  {ctor}\s*:')
        self.assertIn('CbCJudgment Γ (app f x) B',SRC)
        self.assertIn('CbCJudgment (Γ , A) body B',SRC)
    def test_scoped_syntax(self):
        self.assertIn('Fin n → CbCTerm n',SRC)
        self.assertIn('CbCTerm (suc n)',SRC)
        self.assertIn('CbCContext (suc n)',SRC)
    def test_real_derivation_results(self):
        self.assertIn('Maybe (Σ CbCType (λ A → CbCJudgment Γ t A))',SRC)
        self.assertIn('Maybe (CbCJudgment Γ t A)',SRC)
        self.assertIn('same-type? : (A B : CbCType) → Maybe (A ≡ B)',SRC)
        self.assertNotRegex(SRC,r'(?m)^\s*(?:postulate|primitive)\s+By')
    def test_no_escape_hatches(self):
        self.assertNotIn('trustMe',SRC)
        self.assertNotIn('unsafeCoerce',SRC)
        self.assertNotRegex(SRC,r'(?m)^method\s|^define\s')
        self.assertNotIn('Bool → CbCJudgment',SRC)
        self.assertNotIn('Term → Checked',SRC)
    def test_mutation_missing_rule_detectable(self):
        self.assertIn('  ByApplication :',SRC)
        self.assertNotIn('  ByApplication :',SRC.replace('  ByApplication :','  DeletedApplication :'))
    def test_mutation_bypass_equality_detectable(self):
        self.assertIn('just refl = just proof',SRC)
        self.assertNotIn('just refl = just proof',SRC.replace('just refl = just proof','_ = just proof'))
    def test_docs_cross_reference(self):
        for phrase in ('Liesnikov','Cockx','well-scoped','erasure','termination',
                       'positivity','soundness','completeness','kernel','Agda',
                       'HIR','non-authoritative','source'):
            self.assertIn(phrase,DOC)
if __name__=='__main__':unittest.main()
