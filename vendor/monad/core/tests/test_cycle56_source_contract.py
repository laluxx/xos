"""Cycle 56 compiler-facing research contract, not native acceptance."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]


class Cycle56SourceContract(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.source = (ROOT/'Syntax/Agda/DependentModules.mon').read_text()
        cls.proof = (ROOT/'proofs/Cycle56/DependentReindexing.agda').read_text()
        cls.docs = (ROOT/'docs/Monad-Agda-Dependent-Modules-Cycle56.org').read_text()
        cls.runner = (ROOT/'tests/run_cycle56_native.sh').read_text()
        cls.reference = (ROOT/'tests/cycle56_agda_dependent_modules_reference.py').read_text()

    def test_01_reuses_prior_modules(self):
        for dependency in ('ModuleTheory', 'ScopeGraph', 'GeneratedNamespaces'):
            self.assertIn('import Syntax.Agda.' + dependency, self.source)

    def test_02_no_new_term_language(self):
        self.assertIn('substitute-expression', self.source)
        self.assertNotIn('data SCExpr ', self.source)

    def test_03_telescope_indexed_in_source(self):
        self.assertIn('DependentModuleTelescope :: Nat → Nat → Set', self.source)
        self.assertIn('DependentModuleParameter :: Nat → Set', self.source)

    def test_04_checked_application_morphism(self):
        self.assertIn('DependentModuleApplication :: Nat → Nat → Set', self.source)
        self.assertIn('CMSubstitution n m', self.source)

    def test_05_record_prefix_fields(self):
        self.assertIn('DependentRecordFields :: Nat → Nat → Set', self.source)
        self.assertIn('prefix context with i prior field witnesses', self.docs)

    def test_06_dependent_sigma_projection(self):
        self.assertIn('project-second-type', self.source)
        self.assertIn('fst receiver', self.source)
        self.assertIn('SigmaReceiver', self.reference)

    def test_07_actual_scope_graph_integration(self):
        self.assertIn('def instantiate_registered', self.reference)
        self.assertIn('graph.registry.fetch(path)', self.reference)
        self.assertIn('graph.import_resolved(resolved', self.reference)

    def test_08_context_morphism_checks_each_fibre(self):
        for token in ('class ContextMorphism:', 'k.validate_context(self.source)',
                      'k.validate_context(self.target)', 'k.check(self.target, arg, expected)'):
            self.assertIn(token, self.reference)

    def test_09_composition_and_transport(self):
        for token in ('def identity(', 'def compose(', 'def transport(',
                      'def reindex('):
            self.assertIn(token, self.reference)

    def test_10_no_kernel_evidence_from_reference(self):
        self.assertIn('not proof', self.reference)
        self.assertIn('independent kernel', self.docs)

    def test_11_native_tc_separate_operations(self):
        for token in ('elaborate-dependent-moduleTC',
                      'elaborate-record-receiverTC',
                      'independent-check-module-applicationTC'):
            self.assertIn('opaque primitive ' + token, self.source)

    def test_12_proof_no_axioms(self):
        self.assertIn('--safe --without-K', self.proof)
        for forbidden in ('postulate', '{!!}', 'TERMINATING', 'trustMe'):
            self.assertNotIn('\n' + forbidden, self.proof)

    def test_13_proof_has_real_binder_fusion(self):
        for token in ('lift-composes :', 'rename-ext :',
                      'rename-identity :', 'rename-fusion :', 'category-associativity :'):
            self.assertIn(token, self.proof)

    def test_14_weakening_not_claimed_full_proof(self):
        self.assertIn('substitution theorem for Π/Σ/Id/J', self.proof)

    def test_15_native_gate_blocks(self):
        self.assertIn('BLOCKED (2)', self.runner)
        self.assertIn('MONAD_NATIVE_AGDA_TELESCOPE_GATE', self.runner)
        self.assertIn('Cycle56/DependentReindexing.agda', self.runner)

    def test_16_roadmap_continuity(self):
        for cycle in ('Cycle 57', 'Cycle 58', 'Cycle 59', 'Cycle 60'):
            self.assertIn(cycle, self.docs)

    def test_17_correct_directions(self):
        self.assertIn('oldest first', self.reference)
        self.assertIn('newest first', self.reference)

    def test_18_rejects_implicit_automatic_inference(self):
        self.assertIn('caller must supply checked terms', self.docs)

    def test_19_delta_scope(self):
        self.assertTrue((ROOT/'Syntax/Agda/DependentModules.mon').exists())
        self.assertTrue((ROOT/'proofs/Cycle56/DependentReindexing.agda').exists())


if __name__ == '__main__':
    unittest.main()
