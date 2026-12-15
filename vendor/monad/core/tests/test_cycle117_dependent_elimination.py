"""Source contracts for common-context Sigma conversion and dependent elimination."""
from pathlib import Path
import re
import sys
import unittest
CORE=Path(__file__).resolve().parents[1]
K=CORE/'Syntax/Agda/Core'
sys.path.insert(0,str(CORE/'tools'))
from cycle101_bootstrap_closure import closure

class DependentEliminationContracts(unittest.TestCase):
    def test_converted_sigma_has_original_and_common_context_premises(self):
        rules=(K/'Rules/KernelCaseTyping.mon').read_text()
        start=rules.index('    KCSigmaDomains :')
        body=rules[start:rules.index('    |',start)]
        for premise in ('KernelHasType kernel Γ A (U ℓ)',
                        'KernelHasType kernel (Extend Γ D) C (U k)',
                        'KernelHasType kernel (Extend Γ A) C (U k)',
                        'KernelConverts kernel (Extend Γ A) B C'):
            self.assertIn(premise,body)

    def test_sigma_domain_search_is_mutual_and_smaller(self):
        text=(K/'Checkers/KernelDefinitionalChecking.mon').read_text()
        self.assertIn('compare-sigma-domains-from fuel budget checkFuel',text)
        self.assertIn('check-pi-context-transport checkFuel kernel Γ D E C k',text)
        self.assertIn('KDConvertedSigma D E B C',text)
        rules=(K/'Rules/KernelDefinitionalEquality.mon').read_text()
        self.assertEqual(rules.count('definitional-converts (KDConvertedSigma'),1)
        self.assertEqual(rules.count('definitional-source (KDConvertedSigma'),1)
        self.assertEqual(rules.count('definitional-target (KDConvertedSigma'),1)

    def test_application_retains_both_pi_views_and_result_fibres(self):
        rules=(K/'Rules/KernelDependentElimination.mon').read_text()
        for premise in ('CheckedApplicationTransport','CheckedKernelDefinition kernel Γ A D (U ℓ)',
                        '(instantiate n B a) (instantiate n C a) (U k)',
                        'KernelHasType kernel Γ (App f a) (instantiate n B a)',
                        'KernelHasType kernel Γ (App f a) (instantiate n C a)'):
            self.assertIn(premise,rules)

    def test_spine_reuses_the_transported_prefix_proof(self):
        text=(K/'Checkers/KernelDependentEliminationChecking.mon').read_text()
        self.assertIn('(App prefix argument) (instantiate n C argument)',text)
        self.assertIn('(application-common checked)',text)
        self.assertIn('same-scoped result expected',text)
        self.assertIn('same-scoped resultType expectedType',text)

    def test_sigma_projection_fibre_contains_first_projection(self):
        text=(K/'Checkers/KernelDependentEliminationChecking.mon').read_text()
        self.assertIn('(instantiate n B (First pair)) (instantiate n C (First pair))',text)
        self.assertIn('KFirstProjection commonPair',text)
        self.assertIn('KSecondProjection commonPair',text)
        self.assertIn('check-native-term checkFuel kernel Γ pair (Sigma A B)',text)

    def test_new_canary_closure_and_real_assertions(self):
        text=(K/'Checkers/KernelDependentEliminationCanaries.mon').read_text()
        self.assertEqual(len(re.findall(r'^  assert-eq ',text,re.M)),12)
        graph=closure(CORE,'Syntax.Agda.Core.Checkers.KernelDependentEliminationCanaries')
        self.assertGreater(graph['count'],100)

class TrustAndReplayContracts(unittest.TestCase):
    def test_original_grammar_and_no_proof_escape(self):
        for relative in ('Rules/KernelDependentElimination.mon',
                         'Checkers/KernelDependentEliminationChecking.mon'):
            text=(K/relative).read_text()
            self.assertNotRegex(text,r'\bdata (?:SCExpr|KernelSignature|KernelHasType|KernelConverts)\b')
            for forbidden in ('postulate ', 'unsafeCoerce', 'admitProof', 'fromBoolProof'):
                self.assertNotIn(forbidden,text)

    def test_transport_is_built_only_after_all_fibre_checks(self):
        text=(K/'Checkers/KernelDependentEliminationChecking.mon').read_text()
        application=text.split(';;; II.',1)[1].split(';;; III.',1)[0]
        self.assertIn('Right fibres →',application)
        self.assertIn('KApplication originalView originalArgument',application)
        self.assertIn('KApplication commonView commonArgument',application)
        self.assertIn('(KCSymmetric (checked-definition-conversion fibres))',application)
        self.assertLess(application.index('Right fibres →'),
                        application.index('ApplicationTransportChecked typeView'))

    def test_original_program_dispatcher_replays_both_new_goal_forms(self):
        rules=(K/'Rules/KernelProgramGoals.mon').read_text()
        checker=(K/'Checkers/KernelProgramChecking.mon').read_text()
        for name in ('GoalDependentSpine','GoalSigmaProjectionTransport'):
            self.assertIn(name,rules)
            self.assertIn(name,checker)
        self.assertIn('replay-exact-dependent-spine comparisonBudget headBudget fuel',checker)
        self.assertIn('check-sigma-projection-transport comparisonBudget headBudget fuel',checker)
        self.assertIn('GoalEliminationRejected err',checker)

    def test_compiler_evidence_handles_both_new_goals(self):
        text=(K/'Rules/KernelProgramEvidence.mon').read_text()
        self.assertIn('goal-judgment (GoalDependentSpine',text)
        self.assertIn('(spine-result-typing proof)',text)
        self.assertIn('goal-judgment (GoalSigmaProjectionTransport',text)
        self.assertIn('(sigma-returned-second proof)',text)

    def test_pair_entry_preserves_the_original_annotation(self):
        text=(K/'Checkers/KernelDependentEliminationChecking.mon').read_text()
        entry=text.split('check-transported-sigma-pair :',1)[1]
        self.assertIn('(Pair x y (Sigma A B)) A B D C ℓ k',entry)
        self.assertNotIn('(Pair x y (Sigma D C))',entry)
        self.assertIn('EliminationTail err',text)
        self.assertIn('check-dependent-spine-from fuel budget checkFuel',text)

if __name__=='__main__':unittest.main()
