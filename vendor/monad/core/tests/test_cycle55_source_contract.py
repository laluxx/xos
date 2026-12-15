"""Cycle55 static source gates. These are NOT native compiler acceptance."""
from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[1]

class Contract(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.source=(ROOT/'Syntax/Agda/GeneratedNamespaces.mon').read_text()
        cls.docs=(ROOT/'docs/Monad-Agda-Generated-Namespaces-Cycle55.org').read_text()
        cls.proof=(ROOT/'proofs/Cycle55/GeneratedNamespaces.agda').read_text()
        cls.runner=(ROOT/'tests/run_cycle55_native.sh').read_text()
        cls.ref=(ROOT/'tests/cycle55_agda_generated_namespaces_reference.py').read_text()

    def test_01_reuses_53(self):
        self.assertIn('import Syntax.Agda.ModuleTheory',self.source)
    def test_02_reuses_54(self):
        self.assertIn('import Syntax.Agda.ScopeGraph',self.source)
    def test_03_reuses_reader(self):
        self.assertIn('import Syntax.Agda\n',self.source)
    def test_04_gadt_both_namespaces(self):
        self.assertIn('generated-presentations',self.source)
    def test_05_record_and_data_separate(self):
        self.assertIn('generated-datatype',self.source)
        self.assertIn('generated-record',self.source)
    def test_06_module_constructor_distinction(self):
        self.assertIn('copied-module-route',self.source)
        self.assertIn('unqualified-route',self.source)
    def test_07_only_special_qualified(self):
        self.assertIn('copy-preserves-special?',self.source)
        self.assertIn('copied-module-route _) = False',self.source)
    def test_08_public_semantics(self):
        self.assertIn('public-generated-view',self.source)
    def test_09_native_elaboration_gate(self):
        self.assertIn('opaque primitive elaborate-generated-familyTC',self.source)
    def test_10_separate_kernel_gate(self):
        self.assertIn('opaque primitive independent-check-generated-familyTC',self.source)
    def test_11_no_fake_proof_in_python(self):
        self.assertIn('not a signed kernel artifact',self.ref)
    def test_12_syntax_bridging(self):
        self.assertIn('def check_source_headers',self.ref)
    def test_13_proof_safe(self):
        self.assertIn('--safe --without-K',self.proof)
        self.assertNotIn('\npostulate',self.proof)
        self.assertNotIn('{!!}',self.proof)
    def test_14_identity_proof(self):
        self.assertIn('left-identity :',self.proof)
        self.assertIn('right-identity :',self.proof)
        self.assertIn('associative :',self.proof)
    def test_15_preservation_proof(self):
        self.assertIn('origin-preserved :',self.proof)
        self.assertIn('type-preserved :',self.proof)
    def test_16_native_gate_fails_closed(self):
        self.assertIn('BLOCKED (2)',self.runner)
        self.assertIn('MONAD_NATIVE_AGDA_GENERATED_GATE',self.runner)
    def test_17_proof_runner(self):
        self.assertIn('Cycle55/GeneratedNamespaces.agda',self.runner)
    def test_18_dependent_limit_honest(self):
        self.assertIn('NOT synthesized from dependent record fields',self.docs)
    def test_19_continuation_telescope(self):
        self.assertIn('Cycle 56 (dependent telescope',self.docs)
    def test_20_native_not_claimed(self):
        self.assertIn('Native monadc and Agda mechanization are not available',self.source)
    def test_21_against_agda_core(self):
        self.assertIn('jespercockx/agda-core',self.docs)
    def test_22_rejection_of_forged_views(self):
        self.assertIn('def validate_view',self.ref)

if __name__=='__main__':
    unittest.main()
