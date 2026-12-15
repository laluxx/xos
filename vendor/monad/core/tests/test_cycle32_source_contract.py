"""Cycle 32 adversarial mutations; structural scans are not typechecking."""
import unittest
from pathlib import Path
from shutil import copy2
from tempfile import TemporaryDirectory
from check_cycle32_setoids import REQUIRED, inspect

ROOT = Path(__file__).resolve().parents[1]


class SetoidSourceContract(unittest.TestCase):
    def test_unmodified_source_passes(self):
        self.assertEqual(inspect(ROOT), [])

    def mutation(self, name, old, new):
        with TemporaryDirectory() as d:
            root = Path(d)
            for file in REQUIRED:
                dst = root / file
                dst.parent.mkdir(parents=True, exist_ok=True)
                copy2(ROOT / file, dst)
            path = root / name
            body = path.read_text('utf8')
            self.assertIn(old, body)
            path.write_text(body.replace(old, new, 1), encoding='utf8')
            self.assertNotEqual(inspect(root), [], f'allowed mutation {name}: {old!r}')

    def test_drop_transitivity(self):
        self.mutation('prelude/Data/DecidableSetoid.mon',
                      'finite-setoid-transitive? n related', 'True')

    def test_drop_respectful_check(self):
        self.mutation('prelude/Data/DecidableSetoid.mon',
                      'finite-map-respects-related? n f source-related target-related', 'True')

    def test_drop_reflection(self):
        self.mutation('prelude/Data/DecidableSetoid.mon',
                      'finite-map-reflects-related? n f source-related target-related', 'True')

    def test_drop_onto(self):
        self.mutation('prelude/Data/DecidableSetoid.mon',
                      'finite-map-surjective-related? n m f target-related', 'True')

    def test_invert_respect_direction(self):
        self.mutation('prelude/Data/FiniteMap.mon',
                      'then target-related (f x) (f y)', 'then source-related x y')

    def test_remove_agda_composition_proof(self):
        self.mutation('proofs/Cycle32/Setoids.agda',
                      'respect g (respect f p)', 'respect f p')

    def test_no_kernel_authority(self):
        self.mutation('Logic/Derivation/SetoidHierarchy.mon',
                      'data SetoidObservation', 'axiom Checked : Type')

    def test_native_gate_cannot_claim_success(self):
        self.mutation('tests/run_derivation_cycle32_native.sh',
                      '\nexit 2\n', '\nexit 0\n')


if __name__ == '__main__':
    unittest.main()
