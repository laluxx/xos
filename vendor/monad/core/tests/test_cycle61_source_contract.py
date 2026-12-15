"""Cycle 61 structural guardrails: no invented production admission."""
from pathlib import Path
import unittest
ROOT=Path(__file__).resolve().parent.parent
MON=(ROOT/'Syntax/Agda/AuthoritativeSignature.mon').read_text(encoding='utf-8')
DOC=(ROOT/'docs/Cycle61-Agda-Session-Signature-Contract.org').read_text(encoding='utf-8')
CXX=(ROOT/'Syntax/Agda/native/session_signature_kernel.cpp').read_text(encoding='utf-8')
C60=(ROOT/'Syntax/Agda/native/independent_kernel.cpp').read_text(encoding='utf-8')

class Contract(unittest.TestCase):
    def test_01_core_reused(self):self.assertIn('Syntax.Agda.NativeKernelBoundary',MON)
    def test_02_same_context_morphism(self):self.assertIn('Logic.Derivation.ContextMorphisms',MON)
    def test_03_no_new_expr_language(self):self.assertIn('SCExpr n',MON)
    def test_04_no_certificate_constructor(self):self.assertNotIn('certificate :',MON)
    def test_05_explicitly_blocked(self):self.assertIn('UNIMPLEMENTED primitives',MON)
    def test_06_stale_revision(self):self.assertIn('expected_revision',CXX)
    def test_07_session_owned(self):self.assertIn('Session session(JSON(read_bounded(input)).parse())',CXX)
    def test_08_no_request_registry(self):self.assertIn('keys(command,{"schema","op","expected_revision","hir","declarations"})',CXX)
    def test_09_cow(self):self.assertIn('map<string,Module> staged=session.signature',CXX)
    def test_10_commit_after_check(self):self.assertLess(CXX.index('admit_into(staged,staged_globals,d);'),CXX.index('session.signature.swap(staged);'))
    def test_11_revision_after_commit(self):self.assertLess(CXX.index('session.signature.swap(staged);'),CXX.index('++session.revision;'))
    def test_12_shared_review(self):self.assertIn('ReviewCounts counts=review_hir',C60)
    def test_13_no_python(self):self.assertNotIn('#include <Python.h>',CXX)
    def test_14_no_fake_monadc(self):self.assertNotIn('MONADC_ACCEPTED',CXX)
    def test_15_independent_build(self):self.assertIn('-Werror',(ROOT/'Syntax/Agda/native/build_session.sh').read_text())
    def test_16_gate_blocked(self):self.assertIn('exit 2',(ROOT/'tests/run_cycle61_native.sh').read_text())
    def test_17_doc_handoff(self):self.assertIn('Cycle 62 hand-off',DOC)
    def test_18_research(self):self.assertIn('agda-core',DOC)
    def test_19_no_persistent_publication(self):self.assertIn('discarded at shutdown',DOC)
    def test_20_no_type_theory_claim(self):self.assertIn('No native kernel-soundness claim',DOC)
    def test_21_agda_candidate(self):self.assertTrue((ROOT/'proofs/Cycle61/AtomicSignature.agda').exists())
    def test_22_public_protocol(self):self.assertIn('monad.agda.session.cycle61.v1',CXX)
    def test_23_closed_term_policy(self):self.assertIn('No postulates',CXX)
    def test_24_globals_only_after_check(self):self.assertLess(CXX.index('check(m.ctx,body,ty);'),CXX.index('register_global(globals,m,m.members.at(origin),transparent);'))

if __name__=='__main__':unittest.main()
