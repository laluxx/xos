"""Cycle 30 adversarial tests for source and authority boundaries."""
from pathlib import Path
from shutil import copy2
from tempfile import TemporaryDirectory
import unittest

import check_cycle30_embeddings as checks

ROOT = Path(__file__).resolve().parents[1]


class Cycle30Contract(unittest.TestCase):
    def test_source_contract(self):
        self.assertEqual(checks.inspect(ROOT), [])

    def corrupt(self, rel, old, new):
        with TemporaryDirectory() as dirname:
            fake = Path(dirname)
            for item in checks.REQUIRED:
                (fake / item).parent.mkdir(parents=True, exist_ok=True)
                copy2(ROOT / item, fake / item)
            file = fake / rel
            content = file.read_text(encoding='utf-8')
            self.assertIn(old, content)
            file.write_text(content.replace(old, new, 1), encoding='utf-8')
            self.assertTrue(checks.inspect(fake))

    def test_missing_injectivity_rejected(self):
        self.corrupt('prelude/Data/Embedding.mon', 'injective-fin? n f', 'True')

    def test_missing_surjectivity_rejected(self):
        self.corrupt('prelude/Data/Embedding.mon',
                     'and surjective-fin? n m f', 'and True')

    def test_skipping_insertion_cannot_be_replaced(self):
        self.corrupt('prelude/Data/Embedding.mon',
                     'AsEmbedding (SkipFinInjection hole)', 'AsEmbedding ShiftFinInjection')

    def test_invalid_image_inversion_gate(self):
        self.corrupt('prelude/Data/Embedding.mon',
                     'if bijective-fin? n m f', 'if True')

    def test_agda_unsafe_mode_rejected(self):
        self.corrupt('proofs/Cycle30/Embeddings.agda',
                     '{-# OPTIONS --safe --without-K #-}',
                     '{-# OPTIONS --without-K #-}')

    def test_agda_postulate_rejected(self):
        self.corrupt('proofs/Cycle30/Embeddings.agda',
                     'module Cycle30.Embeddings where',
                     'module Cycle30.Embeddings where\npostulate anything : Set')

    def test_agda_skip_absurd_obligation_kept(self):
        self.corrupt('proofs/Cycle30/Embeddings.agda',
                     'skip-omits :', 'skip-omits-not-proven :')

    def test_bridge_must_not_expose_trusted_result(self):
        self.corrupt('Logic/Derivation/EmbeddingHierarchy.mon',
                     ';;; I. Untrusted queries',
                     'EmbeddingProof : EmbeddingObservation\n;;; I. Untrusted queries')

    def test_unicode_margin(self):
        self.corrupt('prelude/Data/Embedding.mon',
                     '  ├─ identity / weakening',
                     '   ├─ identity / weakening')

    def test_reference_independent_oracle(self):
        self.corrupt('tests/finite_embeddings_reference.py',
                     'def independent_surjective(',
                     'def copied_surjective(')

    def test_runner_blocked_remains_blocked(self):
        self.corrupt('tests/run_derivation_cycle30_native.sh',
                     '\nexit 2\n', '\nexit 0\n')

    def test_paper_does_not_lose_choice_warning(self):
        self.corrupt('docs/Derivation-Embedding-Hierarchy.org',
                     'The former does not invoke choice.', 'The former invokes choice.')


if __name__ == '__main__':
    unittest.main()
