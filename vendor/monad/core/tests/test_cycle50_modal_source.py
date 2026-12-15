"""Cycle 50 — source-level implementation pressure and negative mutation gates."""
from pathlib import Path
import re
import unittest

ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'Logic'/'Derivation'/'DependentModal.mon'
DOC=ROOT/'docs'/'Monad-Dependent-Layered-Modal-Type-Theory.org'
REFERENCE=ROOT/'tests'/'cycle50_dependent_modal_reference.py'
AGDA=ROOT/'proofs'/'Cycle50'/'DependentModal.agda'


def scrub(s):
    return '\n'.join(line.split('|',1)[0] for line in s.splitlines() if not line.lstrip().startswith(('|',';;;')))


class ModalSource(unittest.TestCase):
    def test_critical_files_present(self):
        for path in (SOURCE,DOC,REFERENCE,AGDA):self.assertTrue(path.is_file(),path)

    def test_nominal_mixfix(self):
        self.assertIn('data DependentBox 4 □[_⊢_∶_]',SOURCE.read_text())

    def test_box_requires_opaque_typing_evidence(self):
        s=scrub(SOURCE.read_text())
        self.assertRegex(s,r'opaque primitive DMTyping\s*:')
        self.assertRegex(s,r'boxᴰ\s*:\s*DMTyping Γ t A\s*→')
        self.assertNotRegex(s,r'\b(Admit|Axiom|TrustMe|CastToProof|RunTCToProof)\s*:')

    def test_no_free_term_to_proof(self):
        s=scrub(SOURCE.read_text())
        self.assertNotRegex(s,r'\bBool\s*→\s*(?:DMTyping|Proof|Checked)')
        self.assertNotRegex(s,r'\bTerm\s*→\s*DMTyping')

    def test_j_full_motive(self):
        s=SOURCE.read_text()
        self.assertIn('head-scoped (J _ _ _ _ _ _) = DJ',s)
        self.assertIn('TWO dependent binders',s)
        self.assertIn('SCJ', (ROOT/'Logic'/'Derivation'/'ScopedKernel.mon').read_text())

    def test_dependent_type_splice(self):
        s=scrub(SOURCE.read_text())
        self.assertIn('substitute-expression σ t',s)
        self.assertIn('substitute-expression σ A',s)
        self.assertIn('check-dependent-judgment Γ',s)

    def test_eval_type_mentions_closing_environment(self):
        s=scrub(SOURCE.read_text())
        self.assertIn('DMEvaluation (close-termᴰ t ρ) (close-typeᴰ A ρ)',s)
        self.assertRegex(s,r'opaque primitive DNormalizes')

    def test_telescope_constructor_requires_proof(self):
        s=scrub(SOURCE.read_text())
        self.assertIn('DMTyping SCEmpty v (substitute-expression (closing-sub ρ) A)',s)
        self.assertIn('CMConsSubstitution value (closing-sub ρ)',s)

    def test_predicative_universes_contract(self):
        d=DOC.read_text()
        for key in ('Set ℓ','Set (ℓ ⊔ κ)','universe polymorphism', 'no silent defaulting'):
            self.assertIn(key.lower(),d.lower())

    def test_mathematical_source_style(self):
        s=scrub(SOURCE.read_text())
        self.assertIn('head-scoped (Id _ _ _)',s)
        self.assertIn('head-scoped (Σ _ _)',s)
        self.assertNotIn('method head-scoped',s)
        self.assertIn('data DCodeHead :: Set',s)

    def test_reference_checks_two_algorithms(self):
        s=REFERENCE.read_text()
        for marker in ('sk.check(ctx,term,ty)','ik.verify(ictx','ik.normal(','sk.normal(','review_spine('):
            self.assertIn(marker,s)

    def test_reference_rejects_forgery(self):
        s=REFERENCE.read_text()
        for marker in ('NO PROOF AUTHORITY','DISAGREEMENT','UNKNOWN','AGREED_REJECTED','_require_box(q,budget)'):
            self.assertIn(marker,s)

    def test_agda_semantics_no_proof_holes(self):
        s=AGDA.read_text()
        for pattern in ('reindex-composition','reindex-identity','J-β','refl'):
            self.assertIn(pattern,s)
        self.assertNotIn('{!!}',s)
        self.assertNotIn('postulate\n',s)

    def test_research_citations(self):
        d=DOC.read_text()
        for url in ('https://arxiv.org/abs/2404.17065','building-a-cbc-type-checker.pdf',
                    'Normalization-by-Evaluation','https://lean-lang.org/doc/reference/latest/'):
            self.assertIn(url.lower(),d.lower())

    def test_runner_fails_closed(self):
        s=(ROOT/'tests'/'run_cycle50_modal_native.sh').read_text()
        self.assertIn('exit 2',s)
        self.assertIn('MONAD_NATIVE_MODAL_GATE',s)


if __name__=='__main__':unittest.main()
