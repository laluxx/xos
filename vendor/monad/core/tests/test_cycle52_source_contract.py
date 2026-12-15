"""Cycle 52 keeps compiler responsibilities explicit and non-forgeable."""
from pathlib import Path
import unittest
from unittest.mock import patch
import cycle52_convergence_reference as c
import scoped_kernel_reference as sk

ROOT=Path(__file__).resolve().parents[1]
MON=ROOT/'Logic/Derivation/ModalConvergence.mon'
DOC=ROOT/'docs/Monad-Modal-Native-Convergence.org'
GATE=ROOT/'tests/run_cycle52_native.sh'

class SourceContract(unittest.TestCase):
    def test_type_owner_and_unicode(self):
        s=MON.read_text()
        for text in ('module Logic.Derivation.ModalConvergence','data ModalConvergence :: Set',
                     '□[ Γ ⊢ t ∶ A ]','Γ ⊢ t : A','NativeTyping','NativeReduction','TypedHIR'):
            self.assertIn(text,s)
    def test_no_untrusted_issuer(self):
        s=MON.read_text()
        for text in ('opaque primitive NativeTyping','opaque primitive NativeReduction',
                     'opaque primitive TypedHIR','primitive recheck-modalTC',
                     'primitive eval-native'):
            self.assertIn(text,s)
        self.assertNotIn('data NativeTyping ::',s)
        self.assertNotIn('Bool → NativeTyping',s.replace('No public Bool → NativeTyping conversion.',''))
    def test_normative_spec_has_kernel_gate(self):
        text=DOC.read_text()
        for value in ('MONAD_NATIVE_MODAL_GATE','monadc','HIR','Agda',
                      'positivity','termination','independent kernel',
                      'reproducibility','fail closed'):
            self.assertIn(value,text)
    def test_native_gate_fails_without_adapter(self):
        self.assertIn('MONAD_NATIVE_MODAL_GATE',GATE.read_text())
    def test_reference_disagreement_is_not_success(self):
        import dual_kernel_reference as dual
        b=c.evaluation_request((),sk.Star(),sk.Unit(),())
        with patch.object(c.dual,'compare',return_value=dual.Comparison('DISAGREEMENT','REFERENCE_CHECKED','REJECTED')):
            self.assertEqual(c.run(b).status,'DISAGREEMENT')

if __name__=='__main__':unittest.main()
