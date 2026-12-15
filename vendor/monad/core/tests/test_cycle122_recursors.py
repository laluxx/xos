"""Source/trust contracts for method schemes and typed finite unfoldings."""
from pathlib import Path
import re
import sys
import unittest
CORE=Path(__file__).resolve().parents[1];K=CORE/'Syntax/Agda/Core'
sys.path.insert(0,str(CORE/'tools'))
from cycle101_bootstrap_closure import closure

class RecursorContracts(unittest.TestCase):
    def test_pointwise_hypothesis_uses_original_binder_and_application(self):
        s=(K/'Syntax/RecursorSchemes.mon').read_text()
        self.assertIn('data RecursorHypothesis',s)
        self.assertIn('NoSelf family A',s)
        self.assertIn('(App (weaken n value) (V FZ))',s)
        self.assertIn('weaken-motive n motive',s)
        self.assertIn('Pi A goal',s)
        self.assertIn('Lam A witness',s)
        self.assertIn('HypothesisAbsent',s)

    def test_motive_weakening_protects_the_scrutinee_binder(self):
        substitution=(K/'Syntax/Substitute.mon').read_text()
        self.assertIn('lift-renaming (shift-renaming (identity-renaming n))',substitution)
        self.assertIn('weaken-motive n motive',(K/'Checkers/DependentBranches.mon').read_text())
        self.assertNotIn('weaken (S n) motive',(K/'Syntax/RecursorSchemes.mon').read_text())

    def test_methods_keep_fields_before_hypothesis_binders(self):
        s=(K/'Syntax/RecursorSchemes.mon').read_text()
        self.assertIn('close-hypothesis-goals',s)
        self.assertIn('weaken-recursor-terms',s)
        self.assertIn('constructor-method-goal',s)
        self.assertIn('instantiate n motive (Con id arguments)',s)
        self.assertNotIn('data SCExpr',s)

    def test_owner_is_original_admitted_family_not_an_external_inventory(self):
        s=(K/'Rules/KernelRecursorFormation.mon').read_text()
        for premise in ('DataMember kernel','CertifiedInductive Σ',
                        'LinkedDataMember kernel','LinkedClosedFormation prefix',
                        'KernelHasType kernel (Extend Empty (Global family)) motive (U level)',
                        'CheckedRecursorMethods kernel family constructors motive methods'):
            self.assertIn(premise,s)

    def test_checker_reconstructs_and_checks_all_original_method_goals(self):
        s=(K/'Checkers/KernelRecursorChecking.mon').read_text()
        for call in ('lookup-kernel-data kernel family','lookup-kernel-linked kernel family',
                     'constructor-method-goal','check-native-term fuel kernel Empty method goal',
                     'check-native-term fuel kernel Empty step'):
            self.assertIn(call,s)
        self.assertIn('RecursorMethodOrder',s)
        self.assertIn('RecursorMissingMethod',s)
        self.assertIn('RecursorExtraMethod',s)

    def test_unfolding_is_structural_seeded_and_has_no_recursive_kernel_rule(self):
        s=(K/'Syntax/RecursorSchemes.mon').read_text()
        for token in ('data RecursorUnfold','UnfoldZero','UnfoldSuccess',
                      'unfold-recursor','RecursorUnfoldBudget'):
            self.assertIn(token,s)
        s=(K/'Checkers/KernelRecursorChecking.mon').read_text()
        self.assertIn('check-native-term fuel kernel Empty seed R',s)
        self.assertIn('check-native-term fuel kernel Empty function R',s)
        typing=(K/'Rules/KernelCaseTyping.mon').read_text()
        self.assertNotIn('KRecursor',typing)
        self.assertNotIn('KCRecursor',typing)

    def test_exact_replay_requires_actual_typing_and_existing_conversion(self):
        s=(K/'Checkers/KernelRecursorChecking.mon').read_text()
        for token in ('same-scoped A expectedType','replay-exact-weak-head fuel headBudget',
                      'check-native-term fuel kernel Empty input (Global family)'):
            self.assertIn(token,s)
        s=(K/'Rules/KernelRecursorFormation.mon').read_text()
        self.assertIn('ExactWeakHead kernel Empty (App function input) target A',s)

    def test_original_compiler_goal_exposes_typed_conversion(self):
        for path in ('Rules/KernelProgramGoals.mon','Checkers/KernelProgramChecking.mon',
                     'Rules/KernelProgramEvidence.mon'):
            self.assertIn('GoalRecursorApproximation',(K/path).read_text())
        self.assertIn('HasTypedConversion',(K/'Rules/KernelProgramEvidence.mon').read_text())

    def test_safe_model_is_registered_and_states_coverage(self):
        registry=(CORE.parent/'src/testing/contracts/test_agda_proof_submissions.py').read_text()
        self.assertEqual(registry.count('"Cycle122/FiniteRecursor.agda"'),2)
        proof=(CORE/'proofs/Cycle122/FiniteRecursor.agda').read_text()
        for theorem in ('dependent-induct :','covered-agreement :','seed-independence :',
                        'protected-motive-binder :'):
            self.assertIn(theorem,proof)
        self.assertIn('--safe --without-K',proof)

    def test_actual_canaries_and_acyclic_closure(self):
        s=(K/'Checkers/KernelRecursorCanaries.mon').read_text()
        self.assertEqual(len(re.findall(r'^  assert-eq ',s,re.M)),24)
        self.assertIn('\n\ntests\n',s)
        self.assertIn('HasTypedConversion',s)
        self.assertGreater(closure(CORE,'Syntax.Agda.Core.Checkers.KernelRecursorCanaries')['count'],100)

if __name__=='__main__':unittest.main()
