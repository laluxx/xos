"""Actual Agda accessibility and nondecreasing-call checks, not Monad compilation."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest

CORE=Path(__file__).resolve().parents[1]
ROOT=CORE.parent

class IndexedFormationProof(unittest.TestCase):
    def test_safe_parameter_index_and_bound_laws(self):
        agda=shutil.which('agda')
        if not agda: self.skipTest('Agda is unavailable; no mechanical acceptance')
        data=subprocess.run([agda,'--print-agda-dir'],capture_output=True,text=True,check=True)
        primitives=Path(data.stdout.strip())/'lib/prim'
        if not primitives.is_dir(): self.skipTest('Agda primitive sources unavailable')
        outputs=ROOT/'build/test/cycle124'
        outputs.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='proof-',dir=outputs) as directory:
            work=Path(directory)
            primitive_copy=work/'agda-data/lib/prim'
            shutil.copytree(primitives,primitive_copy,ignore=shutil.ignore_patterns('_build'))
            proof=work/'proofs/Cycle124/IndexedFormation.agda'
            proof.parent.mkdir(parents=True)
            shutil.copy2(CORE/'proofs/Cycle124/IndexedFormation.agda',proof)
            environment=dict(os.environ,Agda_datadir=str(work/'agda-data'))
            result=subprocess.run([agda,'--no-libraries','--safe','--without-K',
                '-i',str(primitive_copy),'-i',str(work/'proofs'),str(proof)],
                cwd=work,env=environment,capture_output=True,text=True,timeout=120)
            (outputs/'agda.log').write_text(result.stdout+result.stderr)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)


class AgdaIndexedAdversaries(unittest.TestCase):
    def test_large_forced_field_and_bad_dependent_indices_reject(self):
        agda=shutil.which('agda')
        if not agda:self.skipTest('Agda unavailable')
        data=subprocess.run([agda,'--print-agda-dir'],capture_output=True,text=True,check=True)
        prim=Path(data.stdout.strip())/'lib/prim'
        output=ROOT/'build/test/cycle124';output.mkdir(parents=True,exist_ok=True)
        cases={
            'LargeForced':'data Bad : Set → Set where\n  pack : (A : Set) → Bad A\n',
            'WrongIndex':'data Tag : ⊤ → Set where\n  tag : Tag ⊤\n',
            'WrongDependentIndex':'data Dep : (A : Set) → A → Set₁ where\n  bad : (A : Set) (a : A) → Dep a A\n',
            'WrongParameterActual':'data Tag (A : Set) : A → Set where\n  tag : (a : A) → Tag A a\nbad : Tag ⊤ tt\nbad = tag ⊤\n',
        }
        with tempfile.TemporaryDirectory(prefix='negative-',dir=output) as directory:
            work=Path(directory);copied=work/'agda-data/lib/prim'
            shutil.copytree(prim,copied,ignore=shutil.ignore_patterns('_build'))
            env=dict(os.environ,Agda_datadir=str(work/'agda-data'))
            for name,body in cases.items():
                source=work/(name+'.agda')
                source.write_text('{-# OPTIONS --safe --without-K --no-large-indices #-}\nmodule '+name+' where\n'
                    'open import Agda.Builtin.Unit using (⊤; tt)\n'+body)
                run=subprocess.run([agda,'--no-libraries','--safe','--without-K','-i',str(copied),
                    '-i',str(work),str(source)],cwd=work,env=env,capture_output=True,text=True,timeout=60)
                diagnostic=run.stdout+run.stderr
                (output/('agda-'+name+'.log')).write_text(diagnostic)
                with self.subTest(case=name):
                    self.assertNotEqual(run.returncode,0)
                    self.assertNotIn('[ParseError]',diagnostic)
                    self.assertRegex(diagnostic,r'not less or equal|!=|should be a sort|does not fit')


if __name__=='__main__':unittest.main()
