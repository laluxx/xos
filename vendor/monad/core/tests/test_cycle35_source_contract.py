"""Adversarial mutation checks for the Cycle 35 trust boundary."""
import unittest
import tempfile
from pathlib import Path
from shutil import copy2
from check_cycle35_synthesis import inspect, REQUIRED

ROOT = Path(__file__).resolve().parents[1]


class Cycle35SourceContract(unittest.TestCase):
    def test_current_snapshot(self):
        self.assertEqual(inspect(ROOT), [])

    def assert_mutation_rejected(self, rel: str, old: str, new: str):
        with tempfile.TemporaryDirectory() as temp:
            base = Path(temp)
            for path in REQUIRED:
                (base / path).parent.mkdir(parents=True, exist_ok=True)
                copy2(ROOT / path, base / path)
            target = base / rel
            source = target.read_text(encoding='utf8')
            self.assertIn(old, source)
            target.write_text(source.replace(old, new, 1), encoding='utf8')
            self.assertTrue(inspect(base), f'unsafe mutation was not rejected: {rel}')

    def test_cannot_remove_injective_guard(self):
        self.assert_mutation_rejected('prelude/Data/Injection.mon',
            'puncture-image-vector? hole xs', '[]')

    def test_cannot_remove_cardinality_guard(self):
        self.assert_mutation_rejected('prelude/Data/Injection.mon',
            'if nat-less? m n then nil', 'if False then nil')

    def test_cannot_swap_wrong_endpoints(self):
        self.assert_mutation_rejected('prelude/Data/Injection.mon',
            'ConsFinInjection head injection', 'ConsFinInjection FZ injection')

    def test_cannot_remove_lifting(self):
        self.assert_mutation_rejected('prelude/Data/Injection.mon',
            'insert-index head (apply-injection tail i)', 'apply-injection tail i')

    def test_embedding_must_preserve_witness(self):
        self.assert_mutation_rejected('prelude/Data/Embedding.mon',
            '| injection -> AsEmbedding injection', '| injection -> AsEmbedding IdentityInjection')

    def test_cannot_remove_preimage_boundary(self):
        self.assert_mutation_rejected('prelude/Data/Injection.mon',
            'finite-map-preimage? n (apply-injection injection) target', 'nil')

    def test_agda_safe_mode(self):
        self.assert_mutation_rejected('proofs/Cycle35/FiniteSearch.agda',
            '{-# OPTIONS --safe --without-K #-}', '{-# OPTIONS --without-K #-}')

    def test_native_gate_must_not_certify(self):
        self.assert_mutation_rejected('tests/run_derivation_cycle35_native.sh',
            '\nexit 2\n', '\nexit 0\n')


if __name__ == '__main__':
    unittest.main()
