"""Cycle 18 mutation tests for the *source* trust and completeness gate."""
from __future__ import annotations

from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

from check_cycle18_foundations import inspect, SRC, DOC, RUN, POS, NEG, PYTEST, REF

CORE=Path(__file__).resolve().parents[1]

class Cycle18SourceContractTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory(prefix='monad-cycle18-contract-')
        self.addCleanup(self.tmp.cleanup)
        self.root=Path(self.tmp.name)/'core'
        items=(SRC,DOC,RUN,POS,NEG,PYTEST,REF,'tests/run_derivation_cycle14_native.sh')
        for name in items:
            target=self.root/name
            target.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(CORE/name,target)

    def mutate(self, name, old, new):
        file=self.root/name
        s=file.read_text()
        self.assertIn(old,s)
        file.write_text(s.replace(old,new,1))

    def test_clean_source_passes(self):
        self.assertEqual(inspect(self.root),[])

    def test_missing_paper_rejected(self):
        (self.root/DOC).unlink()
        self.assertIn('MISSING '+DOC,inspect(self.root))

    def test_missing_proof_constructor_rejected(self):
        self.mutate(SRC,'  OrElimination :','  DeletedElimination :')
        self.assertTrue(any('CONSTRUCTORS' in s for s in inspect(self.root)))

    def test_unsound_primitive_cut_rejected(self):
        self.mutate(SRC,'  Hypothesis :',
             '  Cut : NDProof gamma p -> NDProof (AssumeThis p gamma) q -> NDProof gamma q\n  Hypothesis :')
        self.assertTrue(any('AXIOM' in s for s in inspect(self.root)))

    def test_binder_omission_in_disjunction_rejected(self):
        self.mutate(SRC,'(lift-evidence env) right','env right')
        self.assertTrue(any('BINDER' in s for s in inspect(self.root)))

    def test_unicode_bars_are_not_optional(self):
        doc=self.root/DOC
        doc.write_text(doc.read_text().replace('⊢','|-'))
        self.assertTrue(any('UNICODE missing ⊢' in s for s in inspect(self.root)))

    def test_native_gate_absence_rejected(self):
        self.mutate(RUN,'run_derivation_cycle14_native.sh','disabled.sh')
        self.assertTrue(any('NATIVE missing run_derivation_cycle14_native.sh' in s
                            for s in inspect(self.root)))

    def test_native_gate_fails_closed(self):
        with tempfile.TemporaryDirectory(prefix='monad-cycle18-missing-') as td:
            import os
            env=os.environ.copy()
            env['MONAD_BIN']=td+'/monad-absent'
            env['CORE_MAKE']=td+'/make-absent'
            result=subprocess.run(['bash',str(CORE/RUN)],
                cwd=CORE.parent,env=env,capture_output=True,text=True,timeout=15)
        self.assertEqual(result.returncode,2,result.stdout+result.stderr)
        self.assertIn('BLOCKED',result.stderr)
        self.assertNotIn('PASS: Cycle 18 native',result.stdout)

if __name__=='__main__':
    unittest.main()
