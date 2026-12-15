"""Mutation checks for explicit partiality, coverage and trust boundaries."""
import tempfile
import unittest
from pathlib import Path
from constructor_signature_contract import replace_constructor_name
from shutil import copy2
from check_cycle37_agda_style import inspect, FILES

ROOT = Path(__file__).resolve().parents[1]

class SourceContract(unittest.TestCase):
    def test_actual_source(self):
        self.assertEqual(inspect(ROOT), [])

    def mutate(self, file, old, new):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            for rel in FILES:
                dest = root/rel
                dest.parent.mkdir(parents=True, exist_ok=True)
                copy2(ROOT/rel,dest)
            p=root/file; s=p.read_text('utf8')
            self.assertIn(old,s)
            p.write_text(s.replace(old,new,1),'utf8')
            self.assertTrue(inspect(root),f'unnoticed mutation: {file}')

    def test_cannot_replace_optional_puncture(self):
        self.mutate('prelude/Data/Injection.mon', 'remove-index? hole x', 'FZ')

    def test_cannot_erase_cons_constructor(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            for rel in FILES:
                dest = root / rel
                dest.parent.mkdir(parents=True, exist_ok=True)
                copy2(ROOT / rel, dest)
            target = root / 'prelude/Data/Injection.mon'
            target.write_text(replace_constructor_name(target.read_text(), 'ConsFinInjection', 'UncheckedInjection'))
            self.assertTrue(inspect(root), 'missing constructor mutation must be detected')

    def test_cannot_recheck_effectful_input(self):
        self.mutate('prelude/Data/Injection.mon', 'def xs (tabulate-vector n f)',
                    'def xs (tabulate-vector n f)\n    not? (finite-map-injective? n f)')

    def test_no_impossible_vec_runtime_error(self):
        self.mutate('prelude/Data/Vec.mon',
                    'vector-entry :',
                    '[] _ -> error "vector-entry: impossible"\nvector-entry :')

    def test_cannot_remove_denotation_guard(self):
        self.mutate('prelude/Data/Injection.mon',
                    'if images-agree? n injection xs','if True')

    def test_cannot_remove_agda_invertibility_law(self):
        self.mutate('proofs/Cycle37/Puncture.agda', 'remove-skip :','fake-remove-skip :')

    def test_cannot_introduce_agda_axiom(self):
        self.mutate('proofs/Cycle37/Puncture.agda', 'module Cycle37.Puncture where',
                    'module Cycle37.Puncture where\npostulate fake : Set')

    def test_native_gate_must_fail_closed(self):
        self.mutate('tests/run_derivation_cycle37_native.sh', '\nexit 2\n','\nexit 0\n')

if __name__ == '__main__':unittest.main()
