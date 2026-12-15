"""Cycle 58's native declaration contract must remain explicit and honest."""
from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[1]
NATIVE=(ROOT/'Syntax/Agda/SourceElaboration.mon').read_text()
DOC=(ROOT/'docs/Monad-Agda-Source-Elaboration-Cycle58.org')

class Contracts(unittest.TestCase):
    def test_01_source_owned(self):self.assertIn('module Syntax.Agda.SourceElaboration where',NATIVE)
    def test_02_no_second_substitution(self):self.assertIn('Logic.Derivation.ContextMorphisms',NATIVE)
    def test_03_reuse_graph(self):self.assertIn('Syntax.Agda.ScopeGraph',NATIVE)
    def test_04_reuse_module_fusion(self):self.assertIn('Syntax.Agda.ModuleFusion',NATIVE)
    def test_05_origins(self):self.assertIn('AgdaResolvedOrigin',NATIVE)
    def test_06_indexed_signature(self):self.assertIn('AgdaCheckedSourceRequest :: Nat → Set',NATIVE)
    def test_07_distinct_app_index(self):self.assertIn('AgdaSourceInstanceRequest :: Nat → Nat → Set',NATIVE)
    def test_08_reindex_fusion(self):self.assertIn('substitute-expression σ',NATIVE)
    def test_09_transaction(self):self.assertIn('data AgdaSourceTransaction',NATIVE)
    def test_10_no_reader_as_kernel(self):self.assertIn('independent-kernel',NATIVE)
    def test_11_native_gate_explicit(self):self.assertIn('opaque primitive elaborate-agda-sourceTC',NATIVE)
    def test_12_independent_check(self):self.assertIn('opaque primitive independent-source-requestTC',NATIVE)
    def test_13_commit_gate(self):self.assertIn('publish-checked-source-transactionTC',NATIVE)
    def test_14_replay(self):self.assertIn('Replayed requests are re-elaborated',NATIVE)
    def test_15_docs(self):self.assertTrue(DOC.exists())
    def test_16_handoff(self):self.assertIn('Cycle 59',NATIVE)
    def test_17_not_verified(self):self.assertIn('NOT a formal proof',NATIVE)
    def test_18_reject_unfinished(self):self.assertIn('Unsupported syntax must not be silently dropped',NATIVE)
    def test_19_scoped_type(self):self.assertIn('SCExpr n',NATIVE)
    def test_20_unicode(self):self.assertIn('Unicode',NATIVE)

if __name__=='__main__':unittest.main()
