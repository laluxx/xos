"""Regression contracts for original-inventory, exact-body structural guards."""
from pathlib import Path
import unittest
CORE=Path(__file__).resolve().parents[1];K=CORE/'Syntax/Agda/Core'
class StructuralGuards(unittest.TestCase):
    def test_original_telescope_is_retained_by_every_branch(self):
        s=(K/'Rules/RecursorGuard.mon').read_text()
        for token in ('data GuardedBranch','GuardReturn','GuardAbsent','GuardRecursive',
                      'NoSelf family','RecursorHypothesis family','hypothesis-witness',
                      'weaken-motive n motive','constructor-id c'):
            self.assertIn(token,s)
    def test_exact_body_and_original_inventory_are_mandatory(self):
        s=(K/'Rules/RecursorGuard.mon').read_text()
        for token in ('data GuardedStep','GuardedBranches','same-scoped candidate generated',
                      'GuardBodyMismatch','GuardMethodOrder','GuardMissingMethod','GuardExtraMethod'):
            self.assertIn(token,s)
        self.assertNotIn('data SCExpr',s)
    def test_checked_plan_cannot_omit_guard(self):
        s=(K/'Rules/KernelRecursorFormation.mon').read_text()
        self.assertIn('GuardedStep family constructors motive methods step',s)
        s=(K/'Checkers/KernelRecursorChecking.mon').read_text()
        self.assertIn('check-recursor-guard family constructors motive methods step',s)
        self.assertIn('RecursorGuardRejected',s)
    def test_canaries_are_native_test_entries(self):
        s=(K/'Checkers/RecursorGuardCanaries.mon').read_text()
        self.assertIn('\n\ntests\n',s)
        self.assertGreaterEqual(s.count('  assert-eq '),12)
    def test_safe_accessibility_model_exists(self):
        s=(CORE/'proofs/Cycle123/StructuralDescent.agda').read_text()
        for token in ('--safe --without-K','data _≺_','accessible :','guarded-induct :'):
            self.assertIn(token,s)

class GuardedPublication(unittest.TestCase):
    def test_publication_stores_actual_prefix_proofs_and_guard(self):
        s=(K/'Syntax/KernelSignature.mon').read_text()
        for token in ('GuardedDefinitionFormed','StoredRecursorMethods','StoredRecursorOwner',
                      'GuardedStep family constructors motive methods step',
                      'DefinitionDerivation prefix (Extend Empty (Global family)) motive',
                      '(App step (Global id))'):
            self.assertIn(token,s)
    def test_original_transaction_is_the_publication_boundary(self):
        s=(K/'Checkers/KernelAdmission.mon').read_text()
        self.assertIn('DeclareGuardedRecursor',s)
        self.assertIn('certify-guarded-recursor',s)
        s=(K/'Checkers/KernelRecursorPublication.mon').read_text()
        for token in ('quote-definition-typing','check-recursor fuel prefix',
                      'RecursorPublicationUnsupportedProof','GuardedDefinitionFormed'):
            self.assertIn(token,s)

class RequestProjections(unittest.TestCase):
    def test_guarded_request_has_keys_and_phase(self):
        s=(K/'Checkers/KernelAdmission.mon').read_text()
        self.assertIn('request-keys (DeclareGuardedRecursor id _ _ _ _) = [id]',s)
        self.assertIn('request-phase (DeclareGuardedRecursor _ _ _ _ _) = IntroductionAdmitted',s)
    def test_publication_canaries_exercise_original_evidence(self):
        s=(K/'Checkers/KernelRecursorPublicationCanaries.mon').read_text()
        self.assertGreaterEqual(s.count('  assert-eq '),12)
        self.assertIn('HasTypedConversion',s)
        self.assertIn('GoalDefinitionDelta',s)

class GuardedReductionPolicy(unittest.TestCase):
    def test_recursive_formation_cannot_grant_unrestricted_delta(self):
        s=(K/'Syntax/KernelSignature.mon').read_text()
        self.assertIn('(App step (Global id)) (guarded-transparency policy)',s)
        self.assertIn('GuardedTransparent',(K/'Syntax/Signature.mon').read_text())
    def test_guarded_delta_requires_an_actual_constructor_argument(self):
        s=(K/'Rules/KernelCaseTyping.mon').read_text()
        self.assertIn('KCGuardedDefinitionDelta',s)
        self.assertIn('KernelHasType kernel Γ (Con c args) (Global family)',s)
        s=(K/'Checkers/KernelRecursorPublication.mon').read_text()
        self.assertIn('GuardedDeltaNeedsConstructor',s)
        self.assertIn('GuardedDeltaWrongTarget',s)

if __name__=='__main__':unittest.main()
