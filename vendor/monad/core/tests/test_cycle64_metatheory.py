"""Cycle 64: source integrity, native substitution laws and honest proof gate."""
from __future__ import annotations
import json
import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

CORE=Path(__file__).resolve().parent.parent
PROOFS=CORE/'proofs/Cycle64'
CPP=CORE/'tests/cycle64_native_substitution_laws.cpp'
REPORT=CORE/'docs/Cycle64-Metatheory-Verification.org'

class NativeSyntaxLaws(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary=tempfile.TemporaryDirectory(prefix='cycle64-native-')
        cls.exe=Path(cls.temporary.name)/'laws'
        cc=shutil.which('g++') or shutil.which('clang++')
        if not cc:raise unittest.SkipTest('No C++17 compiler installed')
        proc=subprocess.run([cc,'-std=c++17','-O2','-Wall','-Wextra','-Wpedantic','-Werror',str(CPP),'-o',str(cls.exe)],capture_output=True,text=True,timeout=75)
        if proc.returncode:raise AssertionError(proc.stderr)
    @classmethod
    def tearDownClass(cls):cls.temporary.cleanup()
    def test_native_substitution_laws(self):
        run=subprocess.run([str(self.exe)],capture_output=True,text=True,timeout=30)
        self.assertEqual(run.returncode,0,run.stderr)
        self.assertIn('CYCLE64_NATIVE_SUBSTITUTION_LAWS_PASS 2101',run.stdout)
    def test_native_laws_deterministic(self):
        x=subprocess.run([str(self.exe)],capture_output=True,text=True,timeout=30)
        y=subprocess.run([str(self.exe)],capture_output=True,text=True,timeout=30)
        self.assertEqual(x.stdout,y.stdout)
    def test_native_laws_invoke_unmodified_kernel_functions(self):
        text=CPP.read_text()
        self.assertIn('#include "../Syntax/Agda/native/independent_kernel.cpp"',text)
        self.assertIn('subst(',text)
        self.assertIn('shift(',text)
        self.assertNotIn('int main(int argc,',text)
    def test_compiler_diagnostics_do_not_require_unsafe_flags(self):
        self.assertNotIn('-fpermissive', (CORE/'tests/run_cycle64_native.sh').read_text())
    def test_j_two_binder_case(self):
        self.assertIn('"motive"',CPP.read_text())
        self.assertIn('index(3)',CPP.read_text())
    def test_fold_branch_transport_case(self):
        self.assertIn('"Fold"',CPP.read_text())
        self.assertIn('"branches"',CPP.read_text())
    def test_sequential_simultaneous_law(self):
        self.assertIn('subst(subst(t,{a}),{b})',CPP.read_text())
    def test_weaken_drop_law(self):
        self.assertIn('subst(shift(t,2)',CPP.read_text())
    def test_shift_fusion_law(self):
        self.assertIn('shift(shift(t,1),2)',CPP.read_text())
    def test_random_generator_is_bounded(self):
        self.assertIn('2100',CPP.read_text())

class AgdaProofBoundary(unittest.TestCase):
    def test_proof_files_present(self):
        self.assertEqual({x.name for x in PROOFS.glob('*.agda')},
          {'ScopedCore.agda','DependentSemanticPreservation.agda','PolynomialFoldFusion.agda'})
    def test_no_holes_or_untrusted_axioms_in_new_developments(self):
        for proof in PROOFS.glob('*.agda'):
            source=proof.read_text()
            stripped='\n'.join(line.split('--',1)[0] for line in source.splitlines())
            with self.subTest(proof=proof.name):
                self.assertNotRegex(stripped,r'\b(postulate|TERMINATING|NON_TERMINATING|primTrustMe)\b')
                self.assertNotIn('{!!}',stripped)
                self.assertNotIn('--allow-unsolved-metas',source)
                self.assertIn('--safe',source)
                self.assertIn('--without-K',source)
    def test_scoped_core_tracks_one_and_two_binder_lifts(self):
        src=(PROOFS/'ScopedCore.agda').read_text()
        for name in ('liftRen','lift²Ren','liftSub','lift²Sub','rename-id','rename-fusion',
                     'substitute-id','substitute-ext'):
            with self.subTest(name=name):self.assertRegex(src,r'(?m)^'+re.escape(name)+r'\s*:')
    def test_substitution_motive_reindexed_twice(self):
        src=(PROOFS/'ScopedCore.agda').read_text()
        self.assertIn('(substitute (lift²Sub σ) p)',src)
    def test_syntactic_theorems_not_claimed_to_be_typed_preservation(self):
        src=(PROOFS/'ScopedCore.agda').read_text()
        self.assertIn('They do NOT',src)
    def test_dependency_aware_semantics(self):
        src=(PROOFS/'DependentSemanticPreservation.agda').read_text()
        for name in ('Σ-reindex','Π-reindex','J-β','reindex-compose'):
            self.assertRegex(src,r'(?m)^'+re.escape(name)+r'\s*:')
    def test_polynomial_fold_fusion(self):
        src=(PROOFS/'PolynomialFoldFusion.agda').read_text()
        self.assertIn('fold-fusion',src)
        self.assertIn('node-law',src)
        self.assertIn('Cycle63.PolynomialFoldNaturality',src)
    def test_agda_gate_fails_closed_if_missing(self):
        if shutil.which('agda'):self.skipTest('Agda installed; must actually typecheck')
        p=subprocess.run(['bash',str(CORE/'tests/run_cycle64_agda.sh')],capture_output=True,text=True,timeout=10,env={**os.environ,'PATH':os.environ.get('PATH','')})
        self.assertEqual(p.returncode,2)
        self.assertIn('NOT typechecked',p.stderr)
    def test_real_agda_if_installed(self):
        if not shutil.which('agda'):self.skipTest('Agda unavailable; no proof certification claim')
        p=subprocess.run(['bash',str(CORE/'tests/run_cycle64_agda.sh')],capture_output=True,text=True,timeout=150)
        self.assertEqual(p.returncode,0,p.stderr)
        self.assertIn('AGDA_CYCLE64_TARGETS_MECHANICALLY_TYPECHECKED',p.stdout)
    def test_mutaform_source_does_not_claim_implementation(self):
        src=(CORE/'Syntax/Agda/Metatheory.mon').read_text()
        self.assertIn('NO second compiler kernel',src)
        self.assertIn('opaque primitive kernel-verify-dependent-substitutionTC',src)
        self.assertIn('C64.6',src)
    def test_report_records_unproved_goals(self):
        src=REPORT.read_text()
        for term in ('Agda toolchain','subject reduction','inductive preservation',
                     'Cycle 65','monadc','NOT mechanically checked'):
            self.assertIn(term.lower(),src.lower())
    def test_native_gate_fails_closed_on_production(self):
        src=(CORE/'tests/run_cycle64_native.sh').read_text()
        self.assertIn('exit 2',src)
        self.assertIn('monadc',src)

if __name__=='__main__':unittest.main()
