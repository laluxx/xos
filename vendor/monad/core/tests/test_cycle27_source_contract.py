"""Source mutation guards: no fake proof admission or one-binder J."""
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from shutil import copy2
import check_cycle27_fusion as gate
CORE=Path(__file__).resolve().parents[1]
class Submission(unittest.TestCase):
    def test_current_submitted_source(self):
        self.assertEqual(gate.inspect(CORE),[])
    def mutate(self,file,old,new):
        with TemporaryDirectory() as td:
            tmp=Path(td)
            for name in gate.REQUIRED:
                (tmp/name).parent.mkdir(parents=True,exist_ok=True)
                copy2(CORE/name,tmp/name)
            p=tmp/file
            s=p.read_text()
            self.assertIn(old,s)
            p.write_text(s.replace(old,new,1))
            self.assertNotEqual([],gate.inspect(tmp))
    def test_missing_constructor_case(self):
        self.mutate('proofs/Cycle27/Fusion.agda',
                    'post-sub-general σ τ υ p (pair x y S)',
                    'post-sub-general σ τ υ p (maybe x y S)')
    def test_missing_j_double_lift(self):
        self.mutate('proofs/Cycle27/Fusion.agda',
                    '(post-sub-lift (post-sub-lift p)) P',
                    '(post-sub-lift p) P')
    def test_unsafe_postulate(self):
        self.mutate('proofs/Cycle27/Fusion.agda',
                    'module Cycle27.Fusion where',
                    'module Cycle27.Fusion where\npostulate magical : Set')
    def test_missing_safe_flag(self):
        self.mutate('proofs/Cycle27/Fusion.agda',
                    '{-# OPTIONS --safe --without-K #-}',
                    '{-# OPTIONS --without-K #-}')
    def test_cannot_admit_unchecked(self):
        self.mutate('Logic/Derivation/SubstitutionFusion.mon',
                    ';;; III. Trusted boundary',
                    'CMTrusted : CMFusionObservation\n;;; III. Trusted boundary')
    def test_gate_fails_closed(self):
        self.mutate('tests/run_derivation_cycle27_native.sh',
                    '\nexit 2\n','\nexit 0\n')
    def test_missing_one_of_three_fusions(self):
        self.mutate('proofs/Cycle27/Fusion.agda',
                    'post-ren-general :', 'post-ren-altered :')
if __name__=='__main__':unittest.main()
