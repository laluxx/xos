"""Cycle 31: adversarial source mutation checks for the new ownership model."""
import unittest
from pathlib import Path
from shutil import copy2
from tempfile import TemporaryDirectory

from check_cycle31_refactor import REQUIRED, inspect

ROOT = Path(__file__).resolve().parents[1]


class RefactorContractTests(unittest.TestCase):
    def test_unmodified_tree_passes(self):
        self.assertEqual(inspect(ROOT), [])

    def corrupt(self, rel: str, old: str, new: str) -> None:
        with TemporaryDirectory() as temp:
            shadow = Path(temp)
            for name in REQUIRED:
                target = shadow / name
                target.parent.mkdir(parents=True, exist_ok=True)
                copy2(ROOT / name, target)
            source = shadow / rel
            data = source.read_text('utf-8')
            self.assertIn(old, data)
            source.write_text(data.replace(old, new, 1), encoding='utf-8')
            self.assertNotEqual(inspect(shadow), [], rel)

    def test_no_unbounded_lookup(self):
        self.corrupt('prelude/Data/FiniteMap.mon',
                     'first-satisfying-from n Z', 'unbounded-search n Z')

    def test_total_map_collision_check_cannot_be_dropped(self):
        self.corrupt('prelude/Data/FiniteMap.mon',
                     'if eq? (f x) (f y) then eq? x y else True', 'True')

    def test_surjectivity_still_quantifies_over_codomain(self):
        self.corrupt('prelude/Data/FiniteMap.mon',
                     'all-fin m (target -> finite-map-image-member? n f target)', 'True')

    def test_total_inverse_gate_cannot_be_removed(self):
        self.corrupt('prelude/Data/FiniteMap.mon',
                     'if finite-map-bijective? n m f', 'if True')

    def test_injection_facade_import_required(self):
        self.corrupt('prelude/Data/Injection.mon',
                     'import Data.FiniteMap', 'import Data.Random')

    def test_embedding_compatibility_method_retained(self):
        self.corrupt('prelude/Data/Embedding.mon',
                     'method skip-embedding-fin ::', 'method removed-skip ::')

    def test_composition_must_be_from_single_module(self):
        self.corrupt('prelude/Data/FiniteMap.mon',
                     'second (first x)', 'first (second x)')

    def test_reject_cyclic_ownership(self):
        self.corrupt('prelude/Data/FiniteMap.mon',
                     'import Data.Fin', 'import Data.Embedding')

    def test_runner_never_claims_native_success(self):
        self.corrupt('tests/run_derivation_cycle31_native.sh',
                     '\nexit 2\n', '\nexit 0\n')


if __name__ == '__main__':
    unittest.main()
