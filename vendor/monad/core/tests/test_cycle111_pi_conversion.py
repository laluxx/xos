"""Source-boundary contracts; these do not execute or typecheck Monad."""
from pathlib import Path
import os
import re
import subprocess
import unittest

CORE = Path(__file__).resolve().parents[1]
BASE = CORE/'Syntax/Agda/Core'

class PiConversionSourceContracts(unittest.TestCase):
    def setUp(self):
        self.rules = (BASE/'Rules/KernelPiDomainConversion.mon').read_text()
        self.checker = (BASE/'Checkers/KernelPiDomainConversionChecking.mon').read_text()
        self.canaries = (BASE/'Checkers/KernelPiDomainConversionCanaries.mon').read_text()

    def test_rule_has_domains_and_both_original_codomain_contexts(self):
        kernel = (BASE/'Rules/KernelCaseTyping.mon').read_text()
        rule = kernel.split('    KCPiDomains :', 1)[1].split('    |', 1)[0]
        for premise in ('KernelHasType kernel Γ A (U ℓ)',
                        'KernelHasType kernel Γ D (U ℓ)',
                        'KernelConverts kernel Γ A D',
                        'KernelHasType kernel (Extend Γ A) B (U k)',
                        'KernelHasType kernel (Extend Γ D) C (U k)',
                        'KernelHasType kernel (Extend Γ A) C (U k)',
                        'KernelConverts kernel (Extend Γ A) B C',
                        'KernelConverts kernel Γ (Pi A B) (Pi D C)'):
            self.assertIn(premise, rule)

    def test_certificate_retains_two_maps_and_exact_transported_expression(self):
        for premise in ('KernelPiDomainAgreement', 'KernelTypedMap kernel',
                        '(Extend Γ A) (Extend Γ D) (identity (S n))',
                        '(Extend Γ D) (Extend Γ A) (identity (S n))',
                        'KernelPreservedFormation',
                        'reindex (identity (S n)) C ≡ C',
                        'pi-left-formed', 'pi-right-formed', 'KCPiDomains'):
            self.assertIn(premise, self.rules)

    def test_checker_replays_transport_and_never_assumes_context_equality(self):
        for step in ('check-pi-domains', 'check-typed-map',
                     'check-preserved-formation-with',
                     'same-scoped (reindex (identity (S n)) C) C',
                     'PiForwardMapRejected', 'PiBackwardMapRejected',
                     'PiFormationRejected', 'PiIdentityMismatch'):
            self.assertIn(step, self.checker)
        self.assertGreaterEqual(self.checker.count('check-typed-map'), 2)
        self.assertNotIn('postulate ', self.rules+self.checker)
        self.assertNotIn('unsafeCoerce', self.rules+self.checker)
        self.assertNotIn('data SCExpr', self.rules+self.checker)

    def test_type_application_sort_is_synthesized_with_fuel(self):
        native = (BASE/'Checkers/KernelBidirectional.mon').read_text()
        arm = native.split('native-sort (S fuel) kernel Γ valid (App f x) =', 1)[1]
        arm = arm.split('native-sort (S fuel)', 1)[0]
        self.assertIn('synth-native fuel kernel Γ valid (App f x)', arm)
        self.assertIn('NativeInferred (U ℓ) formed', arm)
        self.assertIn('Left NativeTypeMismatch', arm)
        domain = (BASE/'Checkers/KernelDomainTransportChecking.mon').read_text()
        self.assertIn('check-native-context checkFuel kernel Γ', domain)
        self.assertIn('native-sort checkFuel kernel Γ valid A', domain)

    def test_canaries_cover_dependency_capture_and_budget_dimensions(self):
        ids = re.findall(r'PiConversionOf (111\d\d)', self.canaries)
        self.assertEqual(len(ids), 14)
        self.assertEqual(len(set(ids)), 14)
        for example in ('computed-shade-domain', 'reflexive-shade-codomain',
                        'outer-codomain', 'captured-codomain',
                        'PiNoComparison', 'PiNoHead', 'PiNoChecking',
                        'PiValueIsNotType', 'PiIllTypedApplication',
                        'run-pi-domain-conversion-suite', 'linked-declarations'):
            self.assertIn(example, self.canaries)
        self.assertNotIn('pi-error-matches? _ _ = True', self.canaries)
        self.assertNotIn('(PiAgreementRejected _) = True', self.canaries)

    def test_native_gate_refuses_absent_driver(self):
        env = dict(os.environ)
        env.pop('MONAD_PI_DOMAIN_NATIVE_DRIVER', None)
        ret = subprocess.run(['bash', str(CORE/'tests/run_pi_domain_conversion_monadc.sh')],
                             env=env, capture_output=True, text=True)
        self.assertEqual(ret.returncode, 2, ret.stderr)
        self.assertIn('BLOCKED', ret.stderr)

    def test_pinned_upstream_correspondence(self):
        doc = (CORE/'docs/Cycle111-Converted-Domain-Pi-Congruence.org').read_text()
        for text in ('0c2d2cf3a99c9687f6aae93ab0344f18e6a60dbc', 'CPi',
                     'convPis', 'replay', 'not a proof', 'What should be done next'):
            self.assertIn(text, doc)

if __name__ == '__main__':
    unittest.main()
