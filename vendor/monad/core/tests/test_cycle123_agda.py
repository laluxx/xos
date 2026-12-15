"""Actual Agda accessibility and nondecreasing-call checks, not Monad compilation."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest

CORE=Path(__file__).resolve().parents[1]
ROOT=CORE.parent

class StructuralDescentProof(unittest.TestCase):
    def test_safe_structural_accessibility(self):
        agda=shutil.which('agda')
        if not agda: self.skipTest('Agda is unavailable; no mechanical acceptance')
        data=subprocess.run([agda,'--print-agda-dir'],capture_output=True,text=True,check=True)
        primitives=Path(data.stdout.strip())/'lib/prim'
        if not primitives.is_dir(): self.skipTest('Agda primitive sources unavailable')
        outputs=ROOT/'build/test/cycle123'
        outputs.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='proof-',dir=outputs) as directory:
            work=Path(directory)
            primitive_copy=work/'agda-data/lib/prim'
            shutil.copytree(primitives,primitive_copy,ignore=shutil.ignore_patterns('_build'))
            proof=work/'proofs/Cycle123/StructuralDescent.agda'
            proof.parent.mkdir(parents=True)
            shutil.copy2(CORE/'proofs/Cycle123/StructuralDescent.agda',proof)
            environment=dict(os.environ,Agda_datadir=str(work/'agda-data'))
            result=subprocess.run([agda,'--no-libraries','--safe','--without-K',
                '-i',str(primitive_copy),'-i',str(work/'proofs'),str(proof)],
                cwd=work,env=environment,capture_output=True,text=True,timeout=120)
            (outputs/'agda.log').write_text(result.stdout+result.stderr)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)


class AgdaNondecreasingCalls(unittest.TestCase):
    def test_parent_and_foreign_self_cycles_reject_in_safe_agda(self):
        agda=shutil.which('agda')
        if not agda:self.skipTest('Agda unavailable')
        data=subprocess.run([agda,'--print-agda-dir'],capture_output=True,text=True,check=True)
        prim=Path(data.stdout.strip())/'lib/prim'
        output=ROOT/'build/test/cycle123';output.mkdir(parents=True,exist_ok=True)
        cases={
            'ParentLoop':'bad : Tree → Tree\nbad t = bad t\n',
            'ForeignLoop':'bad : Tree → Tree → Tree\nbad t foreign = bad foreign foreign\n',
            'RebuiltParent':'bad : Tree → Tree\nbad leaf = leaf\nbad (node children) = bad (node children)\n',
        }
        with tempfile.TemporaryDirectory(prefix='negative-',dir=output) as directory:
            work=Path(directory);copied=work/'agda-data/lib/prim'
            shutil.copytree(prim,copied,ignore=shutil.ignore_patterns('_build'))
            env=dict(os.environ,Agda_datadir=str(work/'agda-data'))
            for name,body in cases.items():
                source=work/(name+'.agda')
                source.write_text('{-# OPTIONS --safe --without-K #-}\nmodule '+name+' where\n'
                    'open import Agda.Builtin.Bool using (Bool)\n'
                    'data Tree : Set where\n  leaf : Tree\n  node : (Bool → Tree) → Tree\n'+body)
                run=subprocess.run([agda,'--no-libraries','--safe','--without-K','-i',str(copied),
                    '-i',str(work),str(source)],cwd=work,env=env,capture_output=True,text=True,timeout=60)
                diagnostic=run.stdout+run.stderr
                (output/('agda-'+name+'.log')).write_text(diagnostic)
                with self.subTest(case=name):
                    self.assertNotEqual(run.returncode,0)
                    self.assertIn('Termination checking failed',diagnostic)


if __name__=='__main__':unittest.main()
