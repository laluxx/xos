"""General-converter source contracts, not execution of Monad definitions."""
from pathlib import Path
import os
import re
import subprocess
import unittest

CORE=Path(__file__).resolve().parents[1]
BASE=CORE/'Syntax/Agda/Core'

class GeneralPiContracts(unittest.TestCase):
    def setUp(self):
        self.rules=(BASE/'Rules/KernelDefinitionalEquality.mon').read_text()
        self.checker=(BASE/'Checkers/KernelDefinitionalChecking.mon').read_text()
        self.transport=(BASE/'Rules/KernelPiContextTransport.mon').read_text()
        self.replay=(BASE/'Checkers/KernelPiContextTransportChecking.mon').read_text()
        self.canaries=(BASE/'Checkers/KernelGeneralPiCanaries.mon').read_text()

    def test_general_equality_carries_converted_pi_and_total_projections(self):
        for term in ('KDConvertedPi', 'KernelPiContextTransport',
                     'KernelDefinitionalEquality kernel Γ A D (U ℓ)',
                     'KernelDefinitionalEquality kernel (Extend Γ A) B C (U k)',
                     'definitional-converts (KDConvertedPi',
                     'definitional-source (KDConvertedPi',
                     'definitional-target (KDConvertedPi', 'KCPiDomains'):
            self.assertIn(term,self.rules)
        self.assertIn('\n  definitional-source :',self.rules)
        self.assertIn('\n  definitional-target :',self.rules)

    def test_changed_domain_uses_decreasing_mutual_comparison(self):
        for term in ('compare-pi-domains-from', 'DefinitionPiDomain',
                     'DefinitionPiTransport', 'check-pi-context-transport',
                     'Right (KDConvertedPi'):
            self.assertIn(term,self.checker)
        helper=self.checker.split('  compare-pi-domains-from :',1)[1]
        helper=helper.split(';;; VI. Atomic public interface',1)[0]
        self.assertIn('compare-pi-domains-from (S fuel)',helper)
        self.assertGreaterEqual(helper.count('compare-native-from fuel budget checkFuel'),2)
        self.assertNotIn('check-kernel-definitional',helper)
        self.assertIn('Right (KDFixedPiCodomain',self.checker)

    def test_lower_transport_has_no_converter_dependency(self):
        for forbidden in ('KernelDefinitionalChecking','KernelDomainTransportChecking',
                          'KernelPiDomainConversionChecking','KernelSubstitutionPreservationChecking'):
            self.assertNotIn('import Syntax.Agda.Core.Checkers.'+forbidden,self.replay)
            self.assertNotIn('import Syntax.Agda.Core.Checkers.'+forbidden,self.checker)
        self.assertGreaterEqual(self.replay.count('check-typed-map'),2)
        for term in ('reindex (identity (S n)) C','PiContextTransportChecked',
                     'pi-context-original','pi-context-common','pi-context-reindexed'):
            self.assertIn(term,self.transport+self.replay)
        for forbidden in ('postulate ','unsafeCoerce','data SCExpr'):
            self.assertNotIn(forbidden,self.transport+self.replay+self.checker)

    def test_local_general_converter_import_graph_is_acyclic(self):
        active=set();done=set();missing=set()
        def visit(name):
            if name in done:return
            self.assertNotIn(name,active,'import cycle at '+name)
            file=CORE/(name.replace('.','/')+'.mon')
            if not file.exists():file=CORE/'prelude'/(name.replace('.','/')+'.mon')
            if not file.exists():missing.add(name);return
            active.add(name)
            for dep in re.findall(r'^import ([\w.]+)',file.read_text(),re.M):visit(dep)
            active.remove(name);done.add(name)
        visit('Syntax.Agda.Core.Checkers.KernelDefinitionalChecking')
        self.assertIn('Syntax.Agda.Core.Checkers.KernelPiContextTransportChecking',done)
        # Missing inherited modules remain a native blocker, not an acyclicity pass.
        self.assertNotIn('Syntax.Agda.Core.Rules.KernelPiContextTransport',missing)

    def test_raw_canaries_use_general_api_and_actual_motive_checker(self):
        ids=re.findall(r'GeneralPi(?:Of|MotiveOf) (112\d\d)',self.canaries)
        self.assertEqual(len(ids),12)
        self.assertEqual(len(set(ids)),12)
        for term in ('check-kernel-definitional','replay-raw-motive',
                     'general-pi-function-context','general-pi-motive',
                     'general-pi-computed-motive','GeneralPiNoFuel',
                     'GeneralPiCapturedBinder','run-general-pi-suite'):
            self.assertIn(term,self.canaries)
        self.assertNotIn('replay-pi-conversion',self.canaries)
        self.assertNotIn('general-pi-error-matches? _ _ = True',self.canaries)

    def test_native_gate_refuses_absent_driver(self):
        env=dict(os.environ);env.pop('MONAD_CYCLE112_NATIVE_DRIVER',None)
        ret=subprocess.run(['bash',str(CORE/'tests/run_cycle112_monadc.sh')],
                           env=env,capture_output=True,text=True)
        self.assertEqual(ret.returncode,2,ret.stderr)
        self.assertIn('BLOCKED',ret.stderr)

if __name__=='__main__':unittest.main()
