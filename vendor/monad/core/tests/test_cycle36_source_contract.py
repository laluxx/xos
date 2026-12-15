"""Adversarial source mutations for the CanonicalInjection GADT boundary."""
import tempfile
import unittest
from pathlib import Path
from constructor_signature_contract import replace_constructor_name
from shutil import copy2
from check_cycle36_canonical import inspect, REQUIRED

ROOT = Path(__file__).resolve().parents[1]

class CanonicalSourceContract(unittest.TestCase):
    def test_unmodified(self):
        self.assertEqual(inspect(ROOT), [])

    def changed(self, file, old, new):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for rel in REQUIRED:
                (root/rel).parent.mkdir(parents=True, exist_ok=True)
                copy2(ROOT/rel, root/rel)
            path = root / file
            s = path.read_text('utf8')
            self.assertIn(old,s)
            path.write_text(s.replace(old,new,1),encoding='utf8')
            self.assertTrue(inspect(root), f'undetected mutation of {file}: {old}')

    def test_cannot_remove_gadt_constructor(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for rel in REQUIRED:
                (root / rel).parent.mkdir(parents=True, exist_ok=True)
                copy2(ROOT / rel, root / rel)
            source = root / 'prelude/Data/Injection.mon'
            source.write_text(replace_constructor_name(source.read_text(), 'ConsFinInjection', 'UncheckedInjection'))
            self.assertTrue(inspect(root), 'missing constructor mutation must be detected')

    def test_cannot_map_tail_without_skipping_head(self):
        self.changed('prelude/Data/Injection.mon','insert-index head (apply-injection tail i)', 'apply-injection tail i')

    def test_rejects_missing_collision_validation(self):
        self.changed('prelude/Data/Injection.mon','puncture-image-vector? hole xs','[]')

    def test_rejects_missing_denotation_check(self):
        self.changed('prelude/Data/Injection.mon','if images-agree? n injection xs', 'if True')

    def test_rejects_wrong_constructor_in_normal_form(self):
        self.changed('prelude/Data/Injection.mon','| injection -> ConsFinInjection head injection', '| injection -> IdentityInjection')

    def test_embedding_reuses_cons_evidence(self):
        self.changed('prelude/Data/Embedding.mon',
                     'AsEmbedding (ConsFinInjection head tail)',
                     'AsEmbedding IdentityInjection')

    def test_rejects_unchecked_authority(self):
        self.changed('proofs/Cycle36/CanonicalInjection.agda','-- OPEN: native Monad compiler acceptance','postulate fake : Set\n-- OPEN: native Monad compiler acceptance')

    def test_rejects_unsafe_agda_mode(self):
        self.changed('proofs/Cycle36/CanonicalInjection.agda','{-# OPTIONS --safe --without-K #-}', '{-# OPTIONS --without-K #-}')

    def test_gate_cannot_succeed(self):
        self.changed('tests/run_derivation_cycle36_native.sh','\nexit 2\n','\nexit 0\n')

if __name__ == '__main__': unittest.main()
