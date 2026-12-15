"""Actual Agda check of the dependent recursor and explicit finite unfolding model, not Monad compilation."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest

CORE=Path(__file__).resolve().parents[1]
ROOT=CORE.parent

class FiniteRecursorProof(unittest.TestCase):
    def test_safe_dependent_induction_and_covered_approximants(self):
        agda=shutil.which('agda')
        if not agda: self.skipTest('Agda is unavailable; no mechanical acceptance')
        data=subprocess.run([agda,'--print-agda-dir'],capture_output=True,text=True,check=True)
        primitives=Path(data.stdout.strip())/'lib/prim'
        if not primitives.is_dir(): self.skipTest('Agda primitive sources unavailable')
        outputs=ROOT/'build/test/cycle122'
        outputs.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='proof-',dir=outputs) as directory:
            work=Path(directory)
            primitive_copy=work/'agda-data/lib/prim'
            shutil.copytree(primitives,primitive_copy,ignore=shutil.ignore_patterns('_build'))
            proof=work/'proofs/Cycle122/FiniteRecursor.agda'
            proof.parent.mkdir(parents=True)
            shutil.copy2(CORE/'proofs/Cycle122/FiniteRecursor.agda',proof)
            environment=dict(os.environ,Agda_datadir=str(work/'agda-data'))
            result=subprocess.run([agda,'--no-libraries','--safe','--without-K',
                '-i',str(primitive_copy),'-i',str(work/'proofs'),str(proof)],
                cwd=work,env=environment,capture_output=True,text=True,timeout=120)
            (outputs/'agda.log').write_text(result.stdout+result.stderr)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)



class AgdaMethodAdversaries(unittest.TestCase):
    def test_four_invalid_induction_method_shapes_reject_in_actual_agda(self):
        agda=shutil.which('agda')
        if not agda:self.skipTest('Agda unavailable; no method differential acceptance')
        data=subprocess.run([agda,'--print-agda-dir'],capture_output=True,text=True,check=True)
        primitives=Path(data.stdout.strip())/'lib/prim'
        if not primitives.is_dir():self.skipTest('Agda primitive sources unavailable')
        outputs=ROOT/'build/test/cycle122';outputs.mkdir(parents=True,exist_ok=True)
        header=('open import Agda.Builtin.Bool using (Bool; true; false)\n'
                'open import Agda.Builtin.Equality using (_≡_; refl)\n'
                'data Tree : Set where\n  leaf : Tree\n  node : (Bool → Tree) → Tree\n'
                'P : Tree → Set\nP _ = Bool\n')
        cases=(
            ('ScalarHypothesis','consume : (f : Bool → Tree) → ((b : Bool) → P (f b)) → Bool\nconsume f ih = ih true\nbad : (f : Bool → Tree) → Bool\nbad f = consume f true\n'),
            ('MotiveOnFunction','bad : (f : Bool → Tree) → P f\nbad f = true\n'),
            ('CapturedDomain','bad : (A : Set) → (children : A → Tree) → Set\nbad A children = (x : children) → Bool\n'),
            ('WrongFibre','bad : (x : Tree) → x ≡ x → node (λ _ → x) ≡ node (λ _ → x)\nbad x ih = ih\n'),
        )
        with tempfile.TemporaryDirectory(prefix='methods-',dir=outputs) as directory:
            work=Path(directory);prim=work/'agda-data/lib/prim'
            shutil.copytree(primitives,prim,ignore=shutil.ignore_patterns('_build'))
            environment=dict(os.environ,Agda_datadir=str(work/'agda-data'))
            for name,body in cases:
                with self.subTest(name=name):
                    source=work/(name+'.agda')
                    source.write_text('{-# OPTIONS --safe --without-K #-}\nmodule '+name+' where\n'+header+body)
                    run=subprocess.run([agda,'--no-libraries','--safe','--without-K',
                        '-i',str(prim),'-i',str(work),str(source)],cwd=work,env=environment,
                        capture_output=True,text=True,timeout=60)
                    diagnostics=run.stdout+run.stderr
                    (outputs/('agda-'+name+'.log')).write_text(diagnostics)
                    self.assertNotEqual(run.returncode,0,'invalid induction method accepted')
                    self.assertRegex(diagnostics,r'!=|not less or equal|should be a sort')
                    self.assertNotIn('[ParseError]',diagnostics)


if __name__=='__main__':unittest.main()
