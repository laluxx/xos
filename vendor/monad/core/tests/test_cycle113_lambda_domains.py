"""Converted lambda source contracts; do not execute or typecheck Monad."""
from pathlib import Path
import os
import re
import subprocess
import unittest

CORE=Path(__file__).resolve().parents[1]
BASE=CORE/'Syntax/Agda/Core'

class ConvertedLambdaContracts(unittest.TestCase):
    def test_native_checker_retypes_synthesized_lambda_at_formed_product(self):
        text=(BASE/'Checkers/KernelBidirectional.mon').read_text()
        arm=text.split('  check-converted-native-lambda :',1)[1]
        self.assertIn('synth-native fuel kernel Γ valid (Lam D body)',arm)
        self.assertIn('native-sort fuel kernel Γ valid (Pi A B)',arm)
        self.assertIn('check-old-kernel-conversion fuel kernel Γ inferred (Pi A B)',arm)
        self.assertIn('KKernelConversion original formed conversion',arm)
        self.assertIn('check-converted-native-lambda fuel kernel Γ valid domain body A B',text)

    def test_body_transport_checks_original_reindexed_and_common_typings(self):
        rules=(BASE/'Rules/KernelPiContextTransport.mon').read_text()
        replay=(BASE/'Checkers/KernelPiContextTransportChecking.mon').read_text()
        for term in ('KernelLambdaBodyTransport','LambdaBodyTransportChecked',
                     'KernelHasType kernel (Extend Γ D) body B',
                     'reindex (identity (S n)) body',
                     'reindex (identity (S n)) B',
                     'lambda-body-original','lambda-body-common'):
            self.assertIn(term,rules)
        for term in ('check-lambda-body-transport','check-pi-context-transport',
                     'LambdaBodyOriginal','LambdaBodyReindexed','LambdaBodyCommon'):
            self.assertIn(term,replay)
        self.assertNotIn('import Syntax.Agda.Core.Checkers.KernelDefinitionalChecking',replay)

    def test_rule_retains_domains_bodies_and_both_whole_function_typings(self):
        kernel=(BASE/'Rules/KernelCaseTyping.mon').read_text()
        rule=kernel.split('    KCLambdaDomains :',1)[1].split('    |',1)[0]
        for term in ('KernelConverts kernel Γ D A','KernelConverts kernel Γ E A',
                     'KernelHasType kernel (Extend Γ D) body B',
                     'KernelHasType kernel (Extend Γ E) other B',
                     'KernelHasType kernel (Extend Γ A) B (U k)',
                     'KernelConverts kernel (Extend Γ A) body other',
                     'KernelHasType kernel Γ (Lam D body) (Pi A B)',
                     'KernelHasType kernel Γ (Lam E other) (Pi A B)'):
            self.assertIn(term,rule)

    def test_general_checker_has_decreasing_mutual_lambda_path(self):
        rules=(BASE/'Rules/KernelDefinitionalEquality.mon').read_text()
        checker=(BASE/'Checkers/KernelDefinitionalChecking.mon').read_text()
        for term in ('KDConvertedLambda','definitional-converts (KDConvertedLambda',
                     'definitional-source (KDConvertedLambda',
                     'definitional-target (KDConvertedLambda'):
            self.assertIn(term,rules)
        helper=checker.split('  compare-lambda-domains-from :',1)[1]
        self.assertIn('compare-lambda-domains-from (S fuel)',helper)
        self.assertGreaterEqual(helper.count('compare-native-from fuel budget checkFuel'),3)
        self.assertGreaterEqual(helper.count('check-lambda-body-transport checkFuel'),2)
        self.assertIn('Right (KDAnnotatedLambda',checker)
        self.assertNotIn('check-kernel-definitional',helper.split(';;; VI. Atomic public interface',1)[0])

    def test_canaries_include_lambda_methods_and_precise_rejection_cases(self):
        text=(BASE/'Checkers/KernelConvertedLambdaCanaries.mon').read_text()
        ids=re.findall(r'Lambda(?:EqualityOf|CheckOf|MotiveOf) (113\d\d)',text)
        self.assertEqual(len(ids),14)
        self.assertEqual(len(set(ids)),14)
        for term in ('replay-raw-motive','lambda-method-arms','Lam computed',
                     'LambdaCapturedBinder','LambdaDifferentDomains','LambdaNoFuel',
                     'LambdaNoHead','LambdaNoChecking','run-converted-lambda-suite'):
            self.assertIn(term,text)
        self.assertNotIn('lambda-error-matches? _ _ = True',text)

    def test_native_gate_refuses_absent_driver(self):
        env=dict(os.environ);env.pop('MONAD_CYCLE113_NATIVE_DRIVER',None)
        ret=subprocess.run(['bash',str(CORE/'tests/run_cycle113_monadc.sh')],
                           capture_output=True,text=True,env=env)
        self.assertEqual(ret.returncode,2,ret.stderr)
        self.assertIn('BLOCKED',ret.stderr)

if __name__=='__main__':unittest.main()
