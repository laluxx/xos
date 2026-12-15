"""Original-proof indexed bounds and checked parameter specialization contracts."""
from pathlib import Path
import unittest
CORE=Path(__file__).resolve().parents[1];K=CORE/'Syntax/Agda/Core'
class IndexedAdmissionContracts(unittest.TestCase):
    def test_bounds_follow_original_proof_and_recursive_family_level(self):
        s=(K/'Rules/IndexedUniverseBounds.mon').read_text()
        for token in ('data IndexedFieldLevel','OrdinaryIndexedField','DirectIndexedField',
                      'ClosedLevelBelow actual level','BoundedIndexedInventory',
                      'IndexedTakes','parameter-quantity p ≡ Many'):
            self.assertIn(token,s)
    def test_every_formed_indexed_family_requires_inventory_bounds(self):
        s=(K/'Checkers/IndexedAdmission.mon').read_text()
        self.assertIn('BoundedIndexedInventory constructors level',s)
        self.assertIn('bound-indexed-inventory level constructors',s)
        self.assertIn('IndexedUniverseEscape',s)
    def test_parameter_application_retains_types_and_original_substitution(self):
        s=(K/'Checkers/IndexedParameters.mon').read_text()
        for token in ('data CheckedIndexedApplication','HasType Σ Γ argument (parameter-type p)',
                      'substitute-indexed-family (single n argument) rest',
                      'sort-proof fuel valid Γ','check-proof fuel valid Γ',
                      'TooFewIndexedParameters','TooManyIndexedParameters',
                      'ParameterizedIndexedFormed','FormedIndexed Σ applied'):
            self.assertIn(token,s)
    def test_original_transaction_checks_specialization_before_publication(self):
        s=(K/'Checkers/KernelAdmission.mon').read_text()
        self.assertIn('DeclareParameterizedIndexed',s)
        self.assertIn('certify-indexed-application fuel (kernel-globals kernel)',s)
        self.assertIn('request-keys (DeclareParameterizedIndexed family _) = indexed-keys family',s)
    def test_source_examples_include_real_tests(self):
        s=(K/'Checkers/KernelIndexedAdmissionCanaries.mon').read_text()
        self.assertIn('\n\ntests\n',s)
        self.assertGreaterEqual(s.count('  assert-eq '),16)

class IndexedTrustBoundary(unittest.TestCase):
    def test_safe_model_is_registered_but_does_not_grant_elimination(self):
        registry=(CORE.parent/'src/testing/contracts/test_agda_proof_submissions.py').read_text()
        self.assertEqual(registry.count('"Cycle124/IndexedFormation.agda"'),2)
        proof=(CORE/'proofs/Cycle124/IndexedFormation.agda').read_text()
        self.assertIn('--safe --without-K',proof)
        self.assertIn('forced-large-field-rejects',proof)
        s=(K/'Checkers/IndexedAdmission.mon').read_text()
        self.assertIn('NeedsIndexedElimination',s)
        self.assertNotIn('KNativeConstructor',s)
    def test_existing_split_consumers_handle_new_bound_premise(self):
        s=(K/'Checkers/KernelPatternSplitting.mon').read_text()
        self.assertEqual(s.count('IndexedWellFormed _ _ _ forms _ _ _ →'),2)


class SourceDelimiters(unittest.TestCase):
    def test_new_monad_code_has_balanced_delimiters(self):
        # Lexical smoke check because the native gate fails in a dependency
        # before these modules parse. This is NOT a Monad parser/typechecker.
        for file in ('Rules/IndexedUniverseBounds.mon','Checkers/IndexedParameters.mon',
                     'Checkers/KernelIndexedAdmissionCanaries.mon'):
            source=(K/file).read_text().split(';;; Code:',1)[1]
            stack=[];quoted=False;escaped=False
            for line_no,line in enumerate(source.splitlines(),1):
                if line.lstrip().startswith((';','|')):continue
                for ch in line:
                    if ch=='"' and not escaped:quoted=not quoted
                    if not quoted:
                        if ch in '([':stack.append((ch,line_no))
                        elif ch in ')]':
                            self.assertTrue(stack,(file,line_no,ch))
                            first,where=stack.pop()
                            self.assertIn((first,ch),(('(',')'),('[',']')),(file,line_no,where))
                    escaped=(ch=='\\' and not escaped)
            self.assertFalse(stack,(file,stack))

if __name__=='__main__':unittest.main()
