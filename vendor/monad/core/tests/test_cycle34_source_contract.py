"""Cycle 34 mutation tests: structural rules and trust boundaries."""
import tempfile
import unittest
from pathlib import Path
from shutil import copy2
from check_cycle34_structural_completeness import REQUIRED, inspect

ROOT=Path(__file__).resolve().parents[1]

class Cycle34SourceContract(unittest.TestCase):
    def test_unmodified_tree(self):
        self.assertEqual(inspect(ROOT),[])

    def change(self,path,old,new):
        with tempfile.TemporaryDirectory() as temp:
            base=Path(temp)
            for rel in REQUIRED:
                (base/rel).parent.mkdir(parents=True,exist_ok=True)
                copy2(ROOT/rel,base/rel)
            target=base/path; src=target.read_text('utf8')
            self.assertIn(old,src)
            target.write_text(src.replace(old,new,1),'utf8')
            self.assertNotEqual(inspect(base),[],f'failed to detect mutation in {path}')

    def test_missing_swap(self):
        self.change('prelude/Data/Injection.mon','SwapFinInjection : Fin n','FakeSwap : Fin n')

    def test_unsafe_swap_semantics(self):
        self.change('prelude/Data/Injection.mon','swap-index first second x','x')

    def test_unsafe_lift_semantics(self):
        self.change('prelude/Data/Injection.mon','FS (apply-injection injection i)','FS i')

    def test_swap_without_proper_ownership(self):
        self.change('prelude/Data/Embedding.mon','AsEmbedding (SwapFinInjection first second)','AsEmbedding IdentityInjection')

    def test_lift_without_proper_ownership(self):
        self.change('prelude/Data/Embedding.mon','AsEmbedding (LiftFinInjection injection)','AsEmbedding injection')

    def test_bypass_finite_distinctness(self):
        self.change('tests/finite_injection_synthesis_reference.py','len(set(images)) != len(images)', 'False')

    def test_bad_decomposition(self):
        self.change('tests/finite_injection_synthesis_reference.py','compose(lift(base), swap(codomain, 0, y0))', 'lift(base)')

    def test_unsafe_agda(self):
        self.change('proofs/Cycle34/StructuralFinite.agda', '{-# OPTIONS --safe --without-K #-}', '{-# OPTIONS --without-K #-}')

    def test_native_gate_cannot_claim_success(self):
        self.change('tests/run_derivation_cycle34_native.sh','\nexit 2\n','\nexit 0\n')

if __name__=='__main__':unittest.main()
