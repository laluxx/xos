"""Cycle 26 source mutation checks: reject proof/trust shortcut regressions."""
import tempfile
import shutil
import unittest
from pathlib import Path
import check_cycle26_induction as gate

CORE=Path(__file__).resolve().parents[1]

class SourceGate(unittest.TestCase):
    def test_current_source_passes_scan(self):
        self.assertEqual([],gate.inspect(CORE))

    def _mutate(self,file,old,new):
        with tempfile.TemporaryDirectory() as d:
            tmp=Path(d)
            for name in gate.REQUIRED:
                (tmp/name).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(CORE/name,tmp/name)
            p=tmp/file
            original=p.read_text()
            assert old in original,old
            p.write_text(original.replace(old,new,1))
            self.assertTrue(gate.inspect(tmp))

    def test_missing_proof_is_detected(self):
        self._mutate('proofs/Cycle26/Structural.agda',
                     'rename-comp-general :', 'renamed-comp-general :')

    def test_missing_j_double_renaming_detected(self):
        self._mutate('proofs/Cycle26/Structural.agda',
                     '(rename (lift-ren (lift-ren ρ)) P)',
                     '(rename (lift-ren ρ) P)')

    def test_missing_j_double_substitution_detected(self):
        self._mutate('proofs/Cycle26/Structural.agda',
                     '(subst (lift-sub (lift-sub σ)) P)',
                     '(subst (lift-sub σ) P)')

    def test_j_motive_scope_detected(self):
        self._mutate('proofs/Cycle26/Structural.agda',
                     'Term (suc (suc n)) →','Term (suc n) →')

    def test_unsafe_postulate_detected(self):
        self._mutate('proofs/Cycle26/Structural.agda',
                     'Ren : Nat → Nat → Set',
                     'postulate accepted : ∀ {n} → Term n\nRen : Nat → Nat → Set')

    def test_new_theorem_authority_detected(self):
        self._mutate('Logic/Derivation/StructuralInduction.mon',
                     ';;; III. Exact verification boundary',
                     'CMTrusted : CMInductionObservation\n;;; III. Exact verification boundary')

    def test_gate_must_fail_closed(self):
        self._mutate('tests/run_derivation_cycle26_native.sh',
                     '\nexit 2\n', '\nexit 0\n')

if __name__=='__main__':unittest.main()
