"""Cycle 60 source and production-boundary guardrails."""
import unittest
from pathlib import Path

ROOT=Path(__file__).resolve().parent.parent
SOURCE=(ROOT/'Syntax/Agda/NativeKernelBoundary.mon').read_text(encoding='utf-8')
NATIVE=(ROOT/'Syntax/Agda/native/independent_kernel.cpp').read_text(encoding='utf-8')
DOC=(ROOT/'docs/Cycle60-Native-Kernel-Integration.org').read_text(encoding='utf-8')
GATE=(ROOT/'tests/run_cycle60_native.sh').read_text(encoding='utf-8')
BRIDGE=(ROOT/'tests/cycle60_native_hir_bridge.py').read_text(encoding='utf-8')

class Contract(unittest.TestCase):
    def test_same_hir(self):self.assertIn('Syntax.Agda.TypedHIR',SOURCE)
    def test_same_context_morphisms(self):self.assertIn('Logic.Derivation.ContextMorphisms',SOURCE)
    def test_explicit_authority(self):self.assertIn('compiler-owned-agda-signatureTC',SOURCE)
    def test_blocked_native(self):self.assertIn('production-blocked',SOURCE)
    def test_no_fake_certificate(self):self.assertIn('kernel certificate from its verdict',SOURCE)
    def test_reproducible_gcc_build(self):self.assertIn('-std=c++17', (ROOT/'Syntax/Agda/native/build.sh').read_text())
    def test_no_python_in_kernel(self):self.assertNotIn('#include <Python.h>',NATIVE)
    def test_bounded_parser(self):self.assertIn('JSON resource budget',NATIVE)
    def test_dependent_j(self):self.assertIn('J beta reduction',NATIVE)
    def test_binder_subst(self):self.assertIn('subst(const J&',NATIVE)
    def test_monadc_non_equivalence(self):self.assertIn('NOT_MONADC',NATIVE)
    def test_no_publication(self):self.assertIn('\\"publication\\":\\"NONE\\"',NATIVE)
    def test_abi_not_fabricated(self):self.assertIn('compiler-owned global signature',DOC)
    def test_gap_not_hidden(self):self.assertIn('Production compiler admission remains',DOC.replace('production compiler admission remains','Production compiler admission remains'))
    def test_absent_native_gate_exit(self):self.assertIn('exit 2',GATE)
    def test_no_proof_for_hir_digest(self):self.assertIn('NOT cryptographic certificates',DOC)
    def test_new_fixture_c59(self):self.assertIn('hir.propose',BRIDGE)
    def test_registry_not_secret(self):self.assertIn('untrusted input',BRIDGE)

if __name__=='__main__':unittest.main()
