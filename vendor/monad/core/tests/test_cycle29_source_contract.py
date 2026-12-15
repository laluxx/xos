"""Adversarial contract tests: fail-closed and retain mathematical meaning."""
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from shutil import copy2
import check_cycle29_injections as checker

ROOT = Path(__file__).resolve().parents[1]


class InjectionContract(unittest.TestCase):
    def test_source_ready(self):
        self.assertEqual(checker.inspect(ROOT), [])

    def corrupt(self, rel, old, new):
        with TemporaryDirectory() as dirname:
            fake = Path(dirname)
            for path in checker.REQUIRED:
                (fake / path).parent.mkdir(parents=True, exist_ok=True)
                copy2(ROOT / path, fake / path)
            file = fake / rel
            content = file.read_text(encoding='utf-8')
            self.assertIn(old, content)
            file.write_text(content.replace(old, new, 1), encoding='utf-8')
            self.assertNotEqual(checker.inspect(fake), [])

    def test_broken_image_inverse(self):
        self.corrupt('prelude/Data/FiniteMap.mon',
                     'first-satisfying-from n Z',
                     'unbounded-enumeration n Z')

    def test_agda_unsafe_option(self):
        self.corrupt('proofs/Cycle29/Injections.agda',
                     '{-# OPTIONS --safe --without-K #-}',
                     '{-# OPTIONS --without-K #-}')

    def test_agda_postulate(self):
        self.corrupt('proofs/Cycle29/Injections.agda',
                     'module Cycle29.Injections where',
                     'module Cycle29.Injections where\npostulate false-theorem : Set')

    def test_agda_termination_bypass(self):
        self.corrupt('proofs/Cycle29/Injections.agda',
                     'module Cycle29.Injections where',
                     'module Cycle29.Injections where\n{-# TERMINATING #-}')

    def test_agda_forged_totality(self):
        self.corrupt('proofs/Cycle29/Injections.agda',
                     'PartialInjection.injective-when-defined',
                     'unsafeCast')

    def test_monad_forged_proof(self):
        self.corrupt('Logic/Derivation/Injections.mon',
                     ';;; II. No trusted constructors',
                     'InjectionProof : InjectionObservation\n;;; II. No trusted constructors')

    def test_navigation_indent(self):
        self.corrupt('prelude/Data/Injection.mon',
                     '  ├─ partial injection',
                     '   ├─ partial injection')

    def test_missing_reference_independence(self):
        self.corrupt('tests/finite_injections_reference.py',
                     'def independent_injective(',
                     'def reuses_same_algorithm(')

    def test_runner_fail_closed(self):
        self.corrupt('tests/run_derivation_cycle29_native.sh',
                     '\nexit 2\n', '\nexit 0\n')

    def test_missing_image_distinction_in_paper(self):
        self.corrupt('docs/Derivation-Injections.org',
                     'inverse-on-image', 'inverse-on-codomain')


if __name__ == '__main__':
    unittest.main()
