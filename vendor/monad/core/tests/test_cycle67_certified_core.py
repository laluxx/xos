"""Cycle 67 source-invariant tests; they do NOT execute Monad code.

Native acceptance remains a separate monadc gate. The tests protect the
trusted-surface design while independent Cycle 60–66 oracles remain green.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
P = ROOT / 'Syntax/Agda/Core'

def source(name): return (P / name).read_text(encoding='utf-8')

class SignatureJudgmentTests(unittest.TestCase):
    def test_single_signature_indexed_judgment(self):
        s = source('Rules/Typing.mon')
        self.assertIn('data HasType :: (Σ : Signature k)', s)
        self.assertEqual(len(re.findall(r'data HasType ::', s)), 1)
    def test_global_evidence_is_intrinsic(self):
        s = source('Rules/Typing.mon')
        self.assertIn('TyGlobal : CheckedSignature Σ', s)
        self.assertIn('Entry Σ d', s)
    def test_global_does_not_claim_type_in_request(self):
        s = source('Rules/Typing.mon')
        self.assertIn('declared-type d', s)
        self.assertIn('Global (identifier d)', s)
    def test_membership_structural(self):
        s = source('Rules/Typing.mon')
        self.assertIn('AtEnd', s); self.assertIn('Earlier', s)
    def test_freshness_proof_not_bool(self):
        s = source('Rules/Typing.mon')
        for n in ['Apart', 'FreshNil', 'FreshSnoc', 'ZeroSuc', 'SucZero', 'SucSuc']:
            self.assertIn(n, s)
    def test_declaration_checked_against_prefix(self):
        s = source('Rules/Typing.mon')
        self.assertIn('CheckedSnoc : (d : Definition) → CheckedSignature Σ', s)
        self.assertIn('HasType Σ Empty (definition-body d) (declared-type d)', s)
    def test_no_unchecked_axiom_constructor(self):
        s = source('Rules/Typing.mon')
        for forbidden in ['TyAxiom', 'TyAdmit', 'ConvFromBool', 'ConvOracle']:
            self.assertNotIn(forbidden, s)
    def test_delta_requires_certified_transparent_entry(self):
        s = source('Rules/Typing.mon')
        self.assertRegex(s, r'ConvDelta : CheckedSignature Σ →\s*Entry Σ \(Define id A body Transparent\)')
    def test_no_unsafe_domain_congruence(self):
        s = source('Rules/Typing.mon')
        self.assertNotIn('ConvPiDomain', s)
        self.assertNotIn('ConvSigmaDomain', s)
    def test_conversion_indexed_by_same_signature(self):
        s = source('Rules/Typing.mon')
        self.assertIn('Converts Σ Γ', s)
        self.assertIn('TyConvert : HasType Σ Γ', s)

class IndexedLookupTests(unittest.TestCase):
    def test_entry_decision_uses_identity_evidence(self):
        s = source('Rules/SignatureMembership.mon')
        self.assertIn('equal-nat : (a b : Nat) → Maybe (a ≡ b)', s)
        self.assertIn('Just refl → Just (Located d AtEnd)', s)
    def test_member_lookup_uses_certificate_index(self):
        s = source('Rules/SignatureMembership.mon')
        self.assertIn('lookup-checked : (checked : CheckedSignature Σ)', s)
        self.assertIn('lookup-checked checked id', s)
    def test_membership_keeps_nominal_identity(self):
        s = source('Rules/SignatureMembership.mon')
        self.assertIn('Located Σ (identifier d)', s)
        self.assertIn('Located previous (Earlier member)', s)
    def test_transparency_tied_to_real_definition(self):
        s = source('Rules/SignatureMembership.mon')
        self.assertIn('Entry Σ (Define id A body Transparent)', s)
    def test_failed_lookup_cannot_prove_entry(self):
        s = source('Rules/SignatureMembership.mon')
        self.assertIn('lookup-checked CheckedNil _ = Nothing', s)
    def test_no_bool_to_membership_cast(self):
        s = source('Rules/SignatureMembership.mon')
        self.assertNotIn('fromBool', s)

class ConversionProofTests(unittest.TestCase):
    def test_propositional_equality_not_bool(self):
        s = source('Checkers/StructuralEquality.mon')
        self.assertIn('same-scoped : (a b : Term n) → Maybe (a ≡ b)', s)
        self.assertIn('Just refl', s)
    def test_total_constructor_coverage(self):
        s = source('Checkers/StructuralEquality.mon')
        for term in ['V', 'Global', 'U', 'Pi', 'Sigma', 'Lam', 'App', 'Pair', 'First',
                     'Second', 'Unit', 'Trivial', 'Equal', 'Refl', 'ElimJ', 'Let', 'Ascribe']:
            self.assertRegex(s, r'(?m)^\s*same-scoped \(' + term + r'\b|^\s*same-scoped ' + term + r'\b')
    def test_two_binder_j_equality(self):
        s = source('Checkers/StructuralEquality.mon')
        self.assertIn('same-scoped P Q', s)
        self.assertIn('same-scoped p q', s)
    def test_meta_levels_do_not_acquire_equality(self):
        s = source('Checkers/StructuralEquality.mon')
        self.assertIn('same-level-proof _ _ = Nothing', s)
    def test_conversion_has_proof_result(self):
        s = source('Checkers/Converter.mon')
        self.assertIn('Either ConversionError (Converts Σ Γ a b)', s)
    def test_converter_joins_checked_reduction_paths(self):
        s = source('Checkers/Converter.mon')
        self.assertIn('ConvTrans middle (ConvSym (path-conversion right))', s)
        self.assertIn('Just refl', s)
    def test_converter_distinguishes_fuel(self):
        s = source('Checkers/Converter.mon')
        self.assertIn('ConversionFuel', s)
        self.assertIn('DifferentHeads', s)
    def test_delta_uses_indexed_lookup(self):
        s = source('Rules/ConversionEvidence.mon')
        self.assertIn('transparent-checked valid id', s)
        self.assertIn('ConvDelta valid membership', s)
    def test_opaque_never_unfolds_by_name_only(self):
        s = source('Rules/SignatureMembership.mon')
        self.assertIn('Transparent) member', s)
        self.assertNotIn('Opaque) member', s)

class CertifiedAdmissionTests(unittest.TestCase):
    def test_atomic_batch_returns_only_complete_certificate(self):
        s = source('Checkers/CertifiedSignature.mon')
        self.assertIn('data CertifiedBatch', s)
        self.assertIn('Batch : CheckedSignature Σ', s)
        self.assertIn('certify-batch fuel next rest', s)
    def test_body_proof_produced_in_prefix(self):
        s = source('Checkers/CertifiedSignature.mon')
        self.assertIn('check-proof fuel checked Empty', s)
    def test_universe_formation_proven(self):
        s = source('Checkers/CertifiedSignature.mon')
        self.assertIn('sort-proof fuel checked Empty', s)
    def test_certify_untrusted_spine_from_empty(self):
        s = source('Checkers/CertifiedSignature.mon')
        self.assertIn('certify _ SigNil = Right CheckedNil', s)
        self.assertIn('certify-extension fuel checked d', s)
    def test_context_checked_propositionally(self):
        s = source('Checkers/CertifiedSignature.mon')
        self.assertIn('Either CertificationError (ValidContext Σ Γ)', s)
    def test_proof_checker_handles_globals(self):
        s = source('Checkers/Derivations.mon')
        self.assertIn('lookup-checked valid id', s)
        self.assertIn('TyGlobal valid d membership', s)
    def test_application_coerces_by_evidence(self):
        s = source('Checkers/Derivations.mon')
        self.assertIn('HeadPi A B conversion', s)
        self.assertIn('TyApp (TyConvert function formed conversion)', s)
    def test_projection_coerces_by_evidence(self):
        s = source('Checkers/Derivations.mon')
        self.assertIn('HeadSigma A B conversion', s)
    def test_proof_checker_never_promotes_bool(self):
        s = source('Checkers/Derivations.mon')
        for token in ['Right True', 'convert-in', 'unsafeCoerce', 'fromBool']:
            self.assertNotIn(token, s)
    def test_compatibility_path_separate_from_authority(self):
        s = source('Checkers/GlobalTypeCheck.mon')
        self.assertIn('infer-certified = synth-proof', s)
        self.assertIn('check-certified = check-proof', s)
    def test_existing_admission_has_certified_alternative(self):
        s = source('Checkers/Signature.mon')
        self.assertIn('admit-with-proof = certify-extension', s)
        self.assertIn('validate-with-proof = certify', s)

class ReleaseContracts(unittest.TestCase):
    def test_no_competing_scoped_ast(self):
        for filename in ['Checkers/Converter.mon','Checkers/StructuralEquality.mon',
                         'Checkers/CertifiedSignature.mon', 'Rules/SignatureMembership.mon']:
            self.assertNotRegex(source(filename), r'(?m)^data (Term|SCExpr)\b')
    def test_imports_of_agda_core_resolve(self):
        for p in P.rglob('*.mon'):
            for name in re.findall(r'(?m)^import (Syntax\.Agda\.Core\.[\w.]+)$', p.read_text()):
                self.assertTrue((ROOT / (name.replace('.','/') + '.mon')).exists(), (p, name))
    def test_mechanization_declares_no_shortcuts(self):
        s = (ROOT/'proofs/Cycle67/SignatureMembership.agda').read_text()
        self.assertIn('--safe --without-K', s)
        for forbidden in ['postulate', '{!!}', 'primTrustMe', 'TERMINATING']:
            self.assertNotIn(forbidden, s)
    def test_kernel_gate_is_fail_closed(self):
        s = (ROOT/'tests/run_cycle67_monadc.sh').read_text()
        self.assertIn('exit 2', s)
        self.assertIn('monadc', s)

if __name__ == '__main__': unittest.main()
