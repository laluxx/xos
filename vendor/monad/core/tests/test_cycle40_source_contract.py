import unittest
from constructor_signature_contract import replace_constructor_name
from pathlib import Path
from check_cycle40_universe import CORE, LEVELS, DEPENDENT, violations, preflight

class UniverseSourceContractTests(unittest.TestCase):
    def test_baseline(self):
        self.assertEqual(preflight(), [])

    def test_reject_missing_meta_constructor(self):
        bad=replace_constructor_name(DEPENDENT.read_text(), 'DCMeta', 'MissingDCMeta')
        self.assertTrue(violations(LEVELS.read_text(), bad))

    def test_reject_meta_default_zero(self):
        bad=LEVELS.read_text().replace('normalize-rigid? (DCMeta _) = nil',
                                       'normalize-rigid? (DCMeta _) = Supremum Z []')
        self.assertTrue(violations(bad, DEPENDENT.read_text()))

    def test_reject_unknown_as_solved(self):
        bad=LEVELS.read_text().replace('| nil = Unknown', '| nil = Solved')
        self.assertTrue(violations(bad, DEPENDENT.read_text()))

    def test_reject_missing_unbounded_parameter_check(self):
        bad=LEVELS.read_text().replace('parameter-dominated? :', 'lost-parameter-check :')
        self.assertTrue(violations(bad, DEPENDENT.read_text()))

    def test_reject_keyword_reintroduction(self):
        self.assertTrue(violations(LEVELS.read_text()+'\nmethod bad : Set\n',
                                   DEPENDENT.read_text()))

    def test_reject_bogus_proof_constructor(self):
        self.assertTrue(violations(LEVELS.read_text()+'\nProofFromBool : Bool → Proof P\n',
                                   DEPENDENT.read_text()))

    def test_motive_and_universe_still_distinct(self):
        scoped=(CORE/'Logic/Derivation/ScopedKernel.mon').read_text()
        self.assertIn('SCExpr (S (S n))',scoped)
        self.assertIn('data DCLevel :: Set',DEPENDENT.read_text())
        self.assertIn('data LevelPolynomial :: Set',LEVELS.read_text())

if __name__=='__main__':unittest.main()
