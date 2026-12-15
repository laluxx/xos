"""Source integration assertions for Cycle 57 mathematical and native contracts."""
from pathlib import Path
import unittest
import cycle57_agda_module_fusion_reference as ref

ROOT=Path(__file__).resolve().parents[1]
MON=(ROOT/'Syntax/Agda/ModuleFusion.mon').read_text()
ORG=(ROOT/'docs/Monad-Agda-Substitution-Fusion-Cycle57.org').read_text()
PROOF=(ROOT/'proofs/Cycle57/SubstitutionNaturality.agda').read_text()
GATE=(ROOT/'tests/run_cycle57_native.sh').read_text()

class Contracts(unittest.TestCase):
    def test_01_uses_existing_substitution(self):self.assertIn('import Logic.Derivation.ContextMorphisms',MON)
    def test_02_dependent_source(self):self.assertIn('import Syntax.Agda.DependentModules',MON)
    def test_03_no_unchecked_theorem(self):self.assertIn('NOT a proof',MON)
    def test_04_nested_indexed(self):self.assertIn('data NestedApplication (outer inner target : Nat)',MON)
    def test_05_context_mapping(self):self.assertIn('reindex-nested-member : CMSubstitution',MON)
    def test_06_public_naturality(self):self.assertIn('reindex-nested-public : CMSubstitution',MON)
    def test_07_two_binder_motive(self):self.assertIn('TWO lifts',MON)
    def test_08_trust_boundary(self):self.assertIn('independently-check-nested-viewTC',MON)
    def test_09_opaque_primitive(self):self.assertIn('opaque primitive elaborate-nested-moduleTC',MON)
    def test_10_no_assumed_native(self):self.assertIn('NOT proved',MON)
    def test_11_proof_safe(self):self.assertIn('{-# OPTIONS --safe --without-K #-}',PROOF)
    def test_12_proof_scope(self):self.assertIn('lift²',PROOF)
    def test_13_j_motive(self):self.assertIn('rename (lift² ρ) p',PROOF)
    def test_14_public_proof(self):self.assertIn('public-compose',PROOF)
    def test_15_no_postulates(self):self.assertNotIn('\npostulate',PROOF)
    def test_16_proof_not_mistaken_for_full_thing(self):self.assertIn('not full ΠΣIdJ',PROOF)
    def test_17_upstream_agda_core(self):self.assertIn('Substitute.agda',ORG)
    def test_18_upstream_module_manual(self):self.assertIn('module M1 Δ = M2',ORG)
    def test_19_next_implementation(self):self.assertIn('Cycle 58',ORG)
    def test_20_explicit_hash_semantics(self):self.assertIn('not a signature',ORG)
    def test_21_native_blocked(self):self.assertIn('exit 2',GATE)
    def test_22_no_fake_native_success(self):self.assertNotIn('exit 0',GATE)
    def test_23_owns_original_family(self):self.assertIn('d.apply_module',Path(ref.__file__).read_text())
    def test_24_canonical_not_pickle(self):self.assertNotIn('pickle',Path(ref.__file__).read_text())
    def test_25_schema_version(self):self.assertEqual(ref.VERSION,1)
    def test_26_bounded_replay(self):self.assertLess(ref.MAX_BYTES,1000000)
    def test_27_replay_rechecks(self):self.assertIn('return apply_nested(',Path(ref.__file__).read_text())
    def test_28_no_pretend_kernel(self):self.assertIn('*not* Monad\'s native kernel',Path(ref.__file__).read_text())

if __name__=='__main__':unittest.main()
