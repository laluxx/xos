"""Mutation tests for Cycle 28's untrusted, safe-mode boundaries."""
import unittest
from pathlib import Path
from shutil import copy2
from tempfile import TemporaryDirectory
import check_cycle28_typed_contexts as checker

ROOT=Path(__file__).resolve().parents[1]

class Cycle28Contract(unittest.TestCase):
    def test_current_source(self):
        self.assertEqual(checker.inspect(ROOT), [])

    def corrupt(self, rel, old, new):
        with TemporaryDirectory() as tmp:
            fake=Path(tmp)
            for path in checker.REQUIRED:
                (fake/path).parent.mkdir(parents=True, exist_ok=True)
                copy2(ROOT/path,fake/path)
            p=fake/rel
            body=p.read_text(encoding='utf-8')
            self.assertIn(old,body)
            p.write_text(body.replace(old,new,1),encoding='utf-8')
            self.assertNotEqual(checker.inspect(fake),[])

    def test_missing_safe_option(self):
        self.corrupt('proofs/Cycle28/TypedContexts.agda',
                     '{-# OPTIONS --safe --without-K #-}',
                     '{-# OPTIONS --without-K #-}')

    def test_prohibits_postulates(self):
        self.corrupt('proofs/Cycle28/TypedContexts.agda',
                     'module Cycle28.TypedContexts where',
                     'module Cycle28.TypedContexts where\npostulate x : Set')

    def test_requires_intrinsic_term_index(self):
        self.corrupt('proofs/Cycle28/TypedContexts.agda',
                     'data Tm : Ctx → Ty → Set',
                     'data Tm : Ctx → Set')

    def test_requires_substitution_identity(self):
        self.corrupt('proofs/Cycle28/TypedContexts.agda',
                     'subst-id :', 'not-subst-id :')

    def test_requires_two_binder_question(self):
        self.corrupt('Logic/Derivation/TypedContextMorphisms.mon',
                     'data TCMDoubleLiftQuestion ::', 'data TCMOneLiftQuestion ::')

    def test_cannot_add_trusted_constructor(self):
        self.corrupt('Logic/Derivation/TypedContextMorphisms.mon',
                     ';;; II. Untrusted research observations only',
                     'TCMProof : TCMObservation\n;;; II. Untrusted research observations only')

    def test_missing_independent_judgment(self):
        self.corrupt('tests/typed_telescope_reference.py',
                     'def _independent_spine(', 'def _unsafe_spine(')

    def test_native_runner_must_fail_closed(self):
        self.corrupt('tests/run_derivation_cycle28_native.sh',
                     '\nexit 2\n', '\nexit 0\n')

    def test_missing_paper_obligation(self):
        self.corrupt('docs/Derivation-Typed-Context-Morphisms.org',
                     'UNCHECKED','UNSUBMITTED')

if __name__=='__main__': unittest.main()
