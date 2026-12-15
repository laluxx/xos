"""Cycle 121 source/trust contracts, not native Monad execution."""
from pathlib import Path
import re
import sys
import unittest
CORE=Path(__file__).resolve().parents[1];K=CORE/'Syntax/Agda/Core'
sys.path.insert(0,str(CORE/'tools'))
from cycle101_bootstrap_closure import closure

class PositiveFormationContracts(unittest.TestCase):
    def test_original_certificate_cannot_omit_universe_bounds(self):
        s=(K/'Syntax/InductiveSignature.mon').read_text()
        self.assertIn('BoundedConstructorFormations forms level',s)
        s=(K/'Checkers/InductiveAdmission.mon').read_text()
        self.assertIn('bound-constructor-formations level forms',s)
        self.assertIn('forms bounds unique fresh',s)
        self.assertIn('InductiveUniverseRejected',s)

    def test_unsolved_family_universe_has_a_declared_error_constructor(self):
        s=(K/'Checkers/InductiveAdmission.mon').read_text()
        self.assertIn('OpenOrUnsolvedUniverse : Nat → InductiveError',s)

    def test_linked_certificate_has_mandatory_bounds_in_same_prefix(self):
        s=(K/'Syntax/KernelSignature.mon').read_text()
        self.assertIn('BoundedLinkedForms forms level',s)
        self.assertIn('LinkedFunction : NoSelf family A →',s)
        self.assertIn('LinkedDefinitionType',s)
        self.assertIn('LinkedRecordType',s)
        s=(K/'Checkers/KernelLinkedAdmission.mon').read_text()
        self.assertIn('bound-linked-forms level forms',s)
        self.assertIn('forms bounds unique fresh',s)

    def test_predecessor_level_comes_from_actual_source_inventory(self):
        s=(K/'Checkers/KernelInductiveUniverseBounds.mon').read_text()
        self.assertIn('LinkedPredecessor (DataBody',s)
        self.assertIn('LinkedFunction',s)
        self.assertIn('closed-level-below actual level',s)
        self.assertIn('bound-linked-forms',s)

    def test_indexed_fragment_rejects_new_higher_order_case_explicitly(self):
        s=(K/'Rules/IndexedConstructorFormation.mon').read_text()
        self.assertIn('Just (HigherRecursive _) → Left NegativeFieldOccurrence',s)

    def test_safe_functor_model_is_registered(self):
        registry=(CORE.parent/'src/testing/contracts/test_agda_proof_submissions.py').read_text()
        self.assertEqual(registry.count('"Cycle121/PositiveDescriptions.agda"'),2)
        proof=(CORE/'proofs/Cycle121/PositiveDescriptions.agda').read_text()
        for theorem in ('map-identity :','map-composition :','maximum-bounded :'):
            self.assertIn(theorem,proof)
        self.assertIn('--safe --without-K',proof)

    def test_native_canaries_cover_original_admission(self):
        s=(K/'Checkers/KernelPositivityCanaries.mon').read_text()
        self.assertEqual(len(re.findall(r'^  assert-eq ',s,re.M)),26)
        self.assertIn('\n\ntests\n',s)
        self.assertIn('admit-kernel-batch',s)
        self.assertIn('HasExpression',s)
        self.assertGreater(closure(CORE,'Syntax.Agda.Core.Checkers.KernelPositivityCanaries')['count'],100)

if __name__=='__main__':unittest.main()
