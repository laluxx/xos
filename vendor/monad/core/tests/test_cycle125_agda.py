"""Actual Agda semantic dependent map and selected-instance checks, not Monad compilation."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest

CORE=Path(__file__).resolve().parents[1]
ROOT=CORE.parent

class DependentInstanceProof(unittest.TestCase):
    def test_safe_dependent_maps_and_selected_proof_instance(self):
        agda=shutil.which('agda')
        if not agda: self.skipTest('Agda is unavailable; no mechanical acceptance')
        data=subprocess.run([agda,'--print-agda-dir'],capture_output=True,text=True,check=True)
        primitives=Path(data.stdout.strip())/'lib/prim'
        if not primitives.is_dir(): self.skipTest('Agda primitive sources unavailable')
        outputs=ROOT/'build/test/cycle125'
        outputs.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='proof-',dir=outputs) as directory:
            work=Path(directory)
            primitive_copy=work/'agda-data/lib/prim'
            shutil.copytree(primitives,primitive_copy,ignore=shutil.ignore_patterns('_build'))
            proof=work/'proofs/Cycle125/DependentInstances.agda'
            proof.parent.mkdir(parents=True)
            shutil.copy2(CORE/'proofs/Cycle125/DependentInstances.agda',proof)
            environment=dict(os.environ,Agda_datadir=str(work/'agda-data'))
            result=subprocess.run([agda,'--no-libraries','--safe','--without-K',
                '-i',str(primitive_copy),'-i',str(work/'proofs'),str(proof)],
                cwd=work,env=environment,capture_output=True,text=True,timeout=120)
            (outputs/'agda.log').write_text(result.stdout+result.stderr)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)


class NoKRegression(unittest.TestCase):
    def test_arbitrary_identity_loop_cannot_be_erased_by_refl_matching(self):
        agda=shutil.which('agda')
        if not agda:self.skipTest('Agda unavailable')
        data=subprocess.run([agda,'--print-agda-dir'],capture_output=True,text=True,check=True)
        output=ROOT/'build/test/cycle125';output.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='without-k-',dir=output) as directory:
            work=Path(directory);prim=work/'agda-data/lib/prim'
            shutil.copytree(Path(data.stdout.strip())/'lib/prim',prim,ignore=shutil.ignore_patterns('_build'))
            source=work/'EraseLoop.agda'
            source.write_text('{-# OPTIONS --safe --without-K #-}\nmodule EraseLoop where\n'
                'open import Agda.Builtin.Equality using (_≡_; refl)\n'
                'erase : (A : Set) (x : A) (p : x ≡ x) → p ≡ refl\n'
                'erase A x refl = refl\n')
            run=subprocess.run([agda,'--no-libraries','--safe','--without-K','-i',str(prim),
                '-i',str(work),str(source)],cwd=work,env=dict(os.environ,Agda_datadir=str(work/'agda-data')),
                capture_output=True,text=True,timeout=60)
            diagnostic=run.stdout+run.stderr;(output/'agda-no-k.log').write_text(diagnostic)
            self.assertNotEqual(run.returncode,0)
            self.assertNotIn('[ParseError]',diagnostic)
            self.assertRegex(diagnostic,r'without-K|without K|reflexive equation')


if __name__=='__main__':unittest.main()
