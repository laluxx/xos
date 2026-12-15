"""Mutation tests for Cycle 19 source completeness and trust-boundary policy."""
from __future__ import annotations
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from check_cycle19_dependent import inspect,SOURCES

ROOT=Path(__file__).resolve().parents[1]
SOURCE='Logic/Derivation/DependentCore.mon'
DOC='docs/Derivation-Dependent-Core.org'
RUN='tests/run_derivation_cycle19_native.sh'

class SourceContracts(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory(prefix='monad-cycle19-contract-')
        self.addCleanup(self.tmp.cleanup)
        self.core=Path(self.tmp.name)/'core'
        for name in SOURCES:
            f=self.core/name
            f.parent.mkdir(parents=True,exist_ok=True)
            shutil.copy2(ROOT/name,f)
    def mutate(self,name,old,new):
        f=self.core/name
        before=f.read_text()
        self.assertIn(old,before)
        f.write_text(before.replace(old,new,1))
    def test_clean_is_source_complete(self):
        self.assertEqual(inspect(self.core),[])
    def test_deleted_reference_checker_is_not_pass(self):
        (self.core/'tests/dependent_core_reference.py').unlink()
        self.assertIn('MISSING tests/dependent_core_reference.py',inspect(self.core))
    def test_missing_paper_is_not_pass(self):
        (self.core/DOC).unlink()
        self.assertIn('MISSING '+DOC,inspect(self.core))
    def test_missing_j_constructor_is_not_pass(self):
        self.mutate(SOURCE,'  | DCJ DCExpr','  | DISABLED_DCJ DCExpr')
        self.assertTrue(any('CONSTRUCTOR missing DCJ' in x for x in inspect(self.core)))
    def test_removed_universe_hierarchy_is_not_pass(self):
        self.mutate(SOURCE,'  = DCZero','  = ZERO_REMOVED')
        self.assertTrue(any('CONSTRUCTOR missing DCZero' in x for x in inspect(self.core)))
    def test_unsound_postulate_constructor_rejected(self):
        self.mutate(SOURCE,'  | DCAnnotation DCExpr DCExpr','  | DCAnnotation DCExpr DCExpr\n  | DCAdmit DCExpr')
        self.assertTrue(any('UNSOUND' in x for x in inspect(self.core)))
    def test_candidate_proof_coercion_rejected(self):
        self.mutate(SOURCE,';;; III. The distinction',
                    '  BadCast : DCExpr -> Proof x\n\n;;; III. The distinction')
        self.assertTrue(any('UNSOUND' in x for x in inspect(self.core)))
    def test_unicode_is_observable_contract(self):
        self.mutate(DOC,'─','-')
        text=(self.core/DOC).read_text().replace('─','-')
        (self.core/DOC).write_text(text)
        self.assertIn('UNICODE missing ─',inspect(self.core))
    def test_native_gate_requires_inherited_cycle(self):
        self.mutate(RUN,'run_derivation_cycle18_native.sh','skipped.sh')
        self.assertTrue(any('NATIVE missing run_derivation_cycle18_native.sh' in x for x in inspect(self.core)))
    def test_native_gate_fail_closed_without_compiler(self):
        import os
        env=os.environ.copy()
        env['MONAD_BIN']=self.tmp.name+'/absent_monad'
        env['CORE_MAKE']=self.tmp.name+'/absent_make'
        result=subprocess.run(['bash',str(ROOT/RUN)],cwd=ROOT.parent,env=env,
                              capture_output=True,text=True,timeout=30)
        self.assertEqual(result.returncode,2,result.stdout+result.stderr)
        self.assertIn('BLOCKED:',result.stderr)
        self.assertNotIn('native verified',result.stdout.casefold())

if __name__=='__main__':unittest.main()
