"""Actual Agda check of the finite-scope universe action model, not Monad compilation."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest

CORE=Path(__file__).resolve().parents[1]
ROOT=CORE.parent

class ScopedLevelActionProof(unittest.TestCase):
    def test_safe_scoped_level_action_soundness(self):
        agda=shutil.which('agda')
        if not agda: self.skipTest('Agda is unavailable; no mechanical acceptance')
        data=subprocess.run([agda,'--print-agda-dir'],capture_output=True,text=True,check=True)
        primitives=Path(data.stdout.strip())/'lib/prim'
        if not primitives.is_dir(): self.skipTest('Agda primitive sources unavailable')
        outputs=ROOT/'build/test/cycle119'
        outputs.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='proof-',dir=outputs) as directory:
            work=Path(directory)
            primitive_copy=work/'agda-data/lib/prim'
            shutil.copytree(primitives,primitive_copy,ignore=shutil.ignore_patterns('_build'))
            proof=work/'proofs/Cycle119/ScopedLevelAction.agda'
            proof.parent.mkdir(parents=True)
            shutil.copy2(CORE/'proofs/Cycle119/ScopedLevelAction.agda',proof)
            environment=dict(os.environ,Agda_datadir=str(work/'agda-data'))
            result=subprocess.run([agda,'--no-libraries','--safe','--without-K',
                '-i',str(primitive_copy),'-i',str(work/'proofs'),str(proof)],
                cwd=work,env=environment,capture_output=True,text=True,timeout=120)
            (outputs/'agda.log').write_text(result.stdout+result.stderr)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)

if __name__=='__main__':unittest.main()
