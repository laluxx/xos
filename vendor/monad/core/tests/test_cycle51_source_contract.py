"""Cycle 51 — compiler-facing contract and mutation regressions."""
from pathlib import Path
import re
import unittest

ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'Logic'/'Derivation'/'TransactionalElaboration.mon'
DOC=ROOT/'docs'/'Monad-Transactional-Dependent-Elaboration.org'
MODEL=ROOT/'tests'/'cycle51_transactional_reference.py'
AGDA=ROOT/'proofs'/'Cycle51'/'Transactional.agda'
NATIVE=ROOT/'tests'/'run_cycle51_transactional_native.sh'


def definitions(src: str):
    return '\n'.join(line for line in src.splitlines()
        if not line.lstrip().startswith(('|',';;;')))


class Cycle51SourceContract(unittest.TestCase):
    def test_source_files_exist(self):
        for path in (SOURCE,DOC,MODEL,AGDA,NATIVE):
            self.assertTrue(path.is_file(),path)

    def test_compiler_owns_transaction_primitive(self):
        source=definitions(SOURCE.read_text())
        for name in ('transactionTC','stageDeclarationTC','verifyStagedTC',
                     'publishStagedTC','newScopeMarkTC'):
            self.assertRegex(source,rf'\b(?:opaque\s+)?primitive\s+{name}\s*:')

    def test_no_unsafe_tc_to_proof_coercion(self):
        text=definitions(SOURCE.read_text())
        for pattern in (r'\brunTC\s*:',r'\bunsafeCoerce\s*:',r'\bmkProof\s*:',
                        r'\bKernelAdmission\s*=',r'\bBool\s*→\s*DMTyping'):
            self.assertNotRegex(text,pattern)
        self.assertRegex(text,r'opaque primitive KernelAdmission\s*:')

    def test_gadt_constructor_types_align(self):
        lines=SOURCE.read_text().splitlines()
        blocks=[]
        for i,line in enumerate(lines):
            if line.startswith('data ') and '::' in line:
                cols=[]
                for item in lines[i+1:]:
                    if not item.startswith('  ') or item.startswith('    '):break
                    if re.match(r'^  [\w\u0080-\uffff,ᴴε]+\s+:',item):
                        cols.append(item.index(':'))
                if len(cols)>1:blocks.append(cols)
        self.assertTrue(blocks)
        self.assertTrue(all(len(set(cols))==1 for cols in blocks))

    def test_quoted_code_rechecks_dependent_type(self):
        s=definitions(SOURCE.read_text())
        self.assertIn('check-dependent-judgment Γ t A',s)
        self.assertIn('boxᴰ checked',s)
        self.assertIn('substitute-expression σ A',s)
        self.assertIn('spliceᴰ q Γ σ',s)

    def test_speculation_false_discard(self):
        s=definitions(SOURCE.read_text())
        self.assertIn('runSpeculative',s)
        self.assertIn('returnTC (result , False)',s)
        self.assertIn('returnTC (result , True)',s)

    def test_no_unchecked_publish(self):
        s=definitions(SOURCE.read_text())
        self.assertIn('stage-all drafts',s)
        self.assertIn('verifyStagedTC',s)
        self.assertIn('publishStagedTC',s)
        self.assertIn('transactionTC',s)

    def test_scope_is_opaque_not_string_identity(self):
        s=definitions(SOURCE.read_text())
        self.assertIn('opaque primitive ScopeMark : Set',s)
        self.assertIn('ScopeMark → String → Arg ReflectedType',s)
        self.assertNotRegex(s,r'\bScopeMark\s*=\s*String')

    def test_reference_rechecks_two_existing_checkers(self):
        src=MODEL.read_text()
        self.assertIn('dm.review((),',src)
        self.assertIn('dm.quote(',src)
        self.assertIn('uc.judge_all(',src)
        self.assertIn('UNKNOWN',src)
        self.assertIn('DISAGREEMENT',src)

    def test_rollback_invalidates_scopes(self):
        s=MODEL.read_text()
        self.assertIn('self.state.scopes = snapshot.scopes',s)
        self.assertIn('identity not in self.state.scopes',s)
        self.assertIn('self._next += 1',s)

    def test_native_gate_fails_closed(self):
        s=NATIVE.read_text()
        self.assertIn('exit 2',s)
        self.assertIn('MONAD_NATIVE_TRANSACTION_GATE',s)
        self.assertIn('monadc',s)

    def test_upstream_and_compiler_contract(self):
        s=DOC.read_text()
        for item in ('runSpeculative','catchTC','commitTC','transactionTC',
                     'kernel','positivity','termination','rollback','binder',
                     'Lean','Agda', 'Set'):
            self.assertIn(item.lower(),s.lower())

    def test_agda_no_holes_or_postulates(self):
        s=AGDA.read_text()
        self.assertIn('rollback-discard',s)
        self.assertIn('rollback-on-reject',s)
        for x in ('{!!}','postulate','TERMINATING','--type-in-type'):
            self.assertNotIn(x,s)

    def test_source_style_and_math_comments(self):
        s=SOURCE.read_text()
        self.assertIn(';;; I.',s)
        self.assertIn(';;; VI.',s)
        self.assertIn('Set',s)
        self.assertIn('□[ Γ ⊢ t ∶ A ]',s)
        self.assertNotIn('method quote-contextᴰ',s)

    def test_existing_tc_interface_not_modified(self):
        src=(ROOT/'Builtin'/'Reflection.mon').read_text()
        for marker in ('primitive TC : Set ℓ → Set ℓ','primitive runSpeculative','primitive catchTC','primitive commitTC'):
            self.assertIn(marker,src)


if __name__=='__main__':unittest.main()
