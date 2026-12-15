"""Static audit of Cycle 126 Monad integration; not native behavior tests."""
from __future__ import annotations
import pathlib
import re
import unittest

CORE = pathlib.Path(__file__).resolve().parents[1]


def read(relative: str) -> str:
    return (CORE / relative).read_text(encoding='utf-8')


class Cycle126SourceContract(unittest.TestCase):
    def test_original_term_substitution_types_reused(self):
        code = read('Syntax/Agda/Core/Rules/KernelSingletonContraction.mon')
        for name in ('Syntax.Term', 'Syntax.Context', 'Syntax.Substitute',
                     'KernelTypedSubstitutions', 'KernelCaseTyping'):
            self.assertIn(name, code)
        for name in ('SCExpr', 'CMSubstitution', 'KernelHasType'):
            self.assertIn(name, code)

    def test_exact_fresh_two_binder_source(self):
        code = read('Syntax/Agda/Core/Rules/KernelSingletonContraction.mon')
        self.assertRegex(code, r'Extend \(Extend Γ A\)\s*\(Equal \(weaken n A\) \(V FZ\) \(weaken n t\)\)')

    def test_canonical_map_images_and_orientation(self):
        code = read('Syntax/Agda/Core/Rules/KernelSingletonContraction.mon')
        self.assertIn('CMConsSubstitution (Refl A t)', code)
        self.assertIn('CMConsSubstitution t (identity n)', code)
        self.assertIn('(singleton-expand n) (singleton-collapse n A t)', code)

    def test_motive_has_both_j_binders(self):
        code = read('Syntax/Agda/Core/Rules/KernelSingletonContraction.mon')
        self.assertIn('let y = V (FS FZ)', code)
        self.assertIn('let q = V FZ', code)
        self.assertIn('singleton-J-witness n A t', code)
        self.assertIn('ElimJ sourceA xS', code)

    def test_continuation_dependent_on_both_removed_binders(self):
        code = read('Syntax/Agda/Core/Rules/KernelSingletonContraction.mon')
        self.assertIn('Second (V (FS FZ))', code)
        self.assertIn('First (V (FS FZ))', code)
        self.assertIn('singleton-shift-four n', code)
        self.assertIn('ElimJ pack centre', code)

    def test_checker_rechecks_both_maps_the_path_and_transport(self):
        code = read('Syntax/Agda/Core/Checkers/KernelSingletonContraction.mon')
        self.assertEqual(len(re.findall('check-typed-map fuel kernel', code)), 3)
        self.assertIn('(singleton-J-witness n A t)', code)
        self.assertIn('(singleton-transport n A t C base) C', code)
        self.assertIn('native-sort fuel kernel sourceΓ source-valid C', code)
        self.assertIn('SingletonTransportRejected', code)

    def test_checker_does_not_claim_false_convertibility(self):
        code = read('Syntax/Agda/Core/Checkers/KernelSingletonContraction.mon')
        self.assertIn('same-raw-substitution', code)
        self.assertNotIn('KernelConverts kernel sourceΓ', code)
        self.assertNotIn('KCIota', code)
        self.assertNotIn('KCOrdinary', code)

    def test_program_goals_handoff_paths(self):
        paths = ('Rules/KernelProgramGoals.mon',
                 'Rules/KernelProgramEvidence.mon',
                 'Checkers/KernelProgramChecking.mon')
        for p in paths:
            self.assertIn('SingletonContraction', read('Syntax/Agda/Core/' + p))
        evidence = read('Syntax/Agda/Core/Rules/KernelProgramEvidence.mon')
        self.assertIn('HasSingletonContraction A t C base checked', evidence)

    def test_native_assertions_are_not_pretend_python_results(self):
        code = read('Syntax/Agda/Core/Checkers/KernelSingletonContractionCanaries.mon')
        self.assertEqual(len(re.findall(r'^  assert-eq\b', code, re.M)), 24)
        self.assertIn('inspect-kernel-work', code)

    def test_agda_proof_is_safe(self):
        code = read('proofs/Cycle126/SingletonContraction.agda')
        self.assertIn('{-# OPTIONS --safe --without-K #-}', code)
        self.assertIn('J-right x', code)
        self.assertIn('transport-continuation', code)
        self.assertNotRegex(code, r'(?m)^\s*postulate\b')

    def test_lean_reference_clearly_distinguishes_proof_irrelevance(self):
        code = read('proofs/Cycle126/SingletonContraction.lean')
        self.assertIn('Eq.rec', code)
        self.assertIn('proof-irrelevant', code)

    def test_cannot_modify_existing_trusted_kernel_rule(self):
        # The delta packer must contain neither of these two authoritative
        # files as a modification. This is a static *guard*, not a proof.
        root = read('Syntax/Agda/Core/Rules/KernelSingletonContraction.mon')
        self.assertNotRegex(root, r'(?m)^\s*KIdentityElimination\s*:')


if __name__ == '__main__':
    unittest.main()
