"""Conservative source contracts, not a native type checker."""
import unittest
from pathlib import Path

CORE=Path(__file__).resolve().parents[1]
SRC=(CORE/'Syntax/Agda/TypedHIR.mon').read_text(encoding='utf-8')
PROOF=(CORE/'proofs/Cycle59/ScopedRenaming.agda').read_text(encoding='utf-8')
REF=(CORE/'tests/cycle59_agda_typed_hir_reference.py').read_text(encoding='utf-8')

class Contract(unittest.TestCase):
    def test_01_module_name(self):self.assertIn('module Syntax.Agda.TypedHIR where',SRC)
    def test_02_old_context_morphisms(self):self.assertIn('import Logic.Derivation.ContextMorphisms',SRC)
    def test_03_existing_scoped_kernel(self):self.assertIn('import Logic.Derivation.ScopedKernel',SRC)
    def test_04_source_bridge(self):self.assertIn('import Syntax.Agda.SourceElaboration',SRC)
    def test_05_origin(self):self.assertIn('AgdaResolvedOrigin',SRC)
    def test_06_no_fake_cert(self):self.assertIn('native-check-blocked',SRC)
    def test_07_native_gate(self):self.assertIn('opaque primitive independent-agda-hir-checkTC',SRC)
    def test_08_publication_gate(self):self.assertIn('opaque primitive publish-kernel-reviewed-hirTC',SRC)
    def test_09_explicit_nonauthority(self):self.assertIn('NOT Agda proofs',SRC)
    def test_10_substitution_fusion(self):self.assertIn('(t[σ])[τ]',SRC)
    def test_11_agda_candidate_module(self):self.assertIn('module Cycle59.ScopedRenaming where',PROOF)
    def test_12_agda_candidate_lift(self):self.assertIn('lift-compose',PROOF)
    def test_13_agda_candidate_compose(self):self.assertIn('rename-compose',PROOF)
    def test_14_reference_not_trusted(self):self.assertIn('NOT native monadc',REF)
    def test_15_version(self):self.assertIn('monad.agda.typed-hir.cycle59.v1',REF)
    def test_16_strict_decoder(self):self.assertIn('duplicate JSON field',REF)
    def test_17_explicit_recheck(self):self.assertIn('k.check(ctx,node.term,entry.typ)',REF)
    def test_18_replay_not_digest(self):self.assertIn('s.elaborate(source,graph)',REF)
    def test_19_module_application(self):self.assertIn('d.ContextMorphism(node.source_context,node.target_context,node.arguments)',REF)
    def test_20_j_two_binders(self):self.assertIn('This may include J\'s two-binder motive',REF)

if __name__=='__main__':unittest.main()
