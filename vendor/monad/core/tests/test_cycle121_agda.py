"""Actual Agda check of the positive description functors and bounds model, not Monad compilation."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest

CORE=Path(__file__).resolve().parents[1]
ROOT=CORE.parent

class PositiveDescriptionProof(unittest.TestCase):
    def test_safe_positive_functor_and_closed_order_laws(self):
        agda=shutil.which('agda')
        if not agda: self.skipTest('Agda is unavailable; no mechanical acceptance')
        data=subprocess.run([agda,'--print-agda-dir'],capture_output=True,text=True,check=True)
        primitives=Path(data.stdout.strip())/'lib/prim'
        if not primitives.is_dir(): self.skipTest('Agda primitive sources unavailable')
        outputs=ROOT/'build/test/cycle121'
        outputs.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='proof-',dir=outputs) as directory:
            work=Path(directory)
            primitive_copy=work/'agda-data/lib/prim'
            shutil.copytree(primitives,primitive_copy,ignore=shutil.ignore_patterns('_build'))
            proof=work/'proofs/Cycle121/PositiveDescriptions.agda'
            proof.parent.mkdir(parents=True)
            shutil.copy2(CORE/'proofs/Cycle121/PositiveDescriptions.agda',proof)
            environment=dict(os.environ,Agda_datadir=str(work/'agda-data'))
            result=subprocess.run([agda,'--no-libraries','--safe','--without-K',
                '-i',str(primitive_copy),'-i',str(work/'proofs'),str(proof)],
                cwd=work,env=environment,capture_output=True,text=True,timeout=120)
            (outputs/'agda.log').write_text(result.stdout+result.stderr)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)



class AgdaDeclarationAdversaries(unittest.TestCase):
    def test_six_negative_declarations_are_rejected_by_actual_agda(self):
        agda=shutil.which('agda')
        if not agda:self.skipTest('Agda unavailable; no declaration differential check')
        data=subprocess.run([agda,'--print-agda-dir'],capture_output=True,text=True,check=True)
        primitives=Path(data.stdout.strip())/'lib/prim'
        if not primitives.is_dir():self.skipTest('Agda primitive sources unavailable')
        outputs=ROOT/'build/test/cycle121';outputs.mkdir(parents=True,exist_ok=True)
        cases=(
            ('Negative','data Bad : Set where\n  bad : (Bad → Nat) → Bad','strictly positive'),
            ('DoubleNegative','data Bad : Set where\n  bad : ((Bad → Nat) → Nat) → Bad','strictly positive'),
            ('TypeField','data Bad : Set where\n  bad : Set → Bad','not less or equal'),
            ('LargeDomain','data Bad : Set where\n  bad : (Set → Bad) → Bad','not less or equal'),
            ('EarlierRecord','record R : Set₁ where\n  field Carrier : Set\ndata Bad : Set where\n  bad : R → Bad','not less or equal'),
            ('EarlierAlias','data Big : Set₁ where\n  big : Big\nAlias : Set₁\nAlias = Big\ndata Bad : Set where\n  bad : Alias → Bad','not less or equal'),
        )
        with tempfile.TemporaryDirectory(prefix='declarations-',dir=outputs) as directory:
            work=Path(directory);prim=work/'agda-data/lib/prim'
            shutil.copytree(primitives,prim,ignore=shutil.ignore_patterns('_build'))
            environment=dict(os.environ,Agda_datadir=str(work/'agda-data'))
            for name,body,reason in cases:
                with self.subTest(name=name):
                    source=work/(name+'.agda')
                    source.write_text('{-# OPTIONS --safe --without-K #-}\nmodule '+name+' where\nopen import Agda.Builtin.Nat using (Nat)\n'+body+'\n')
                    run=subprocess.run([agda,'--no-libraries','--safe','--without-K',
                        '-i',str(prim),'-i',str(work),str(source)],cwd=work,env=environment,
                        capture_output=True,text=True,timeout=60)
                    diagnostics=run.stdout+run.stderr
                    (outputs/('agda-'+name+'.log')).write_text(diagnostics)
                    self.assertNotEqual(run.returncode,0,'invalid declaration accepted')
                    self.assertIn(reason,diagnostics)


if __name__=='__main__':unittest.main()
