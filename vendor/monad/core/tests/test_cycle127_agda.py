"""Optional *real* compiler invocations for Cycle 127 reference proofs."""
from __future__ import annotations
from pathlib import Path
import shutil
import subprocess
import unittest

CORE = Path(__file__).resolve().parents[1]

class ProofCompilerGates(unittest.TestCase):
    @unittest.skipUnless(shutil.which('agda'), 'Agda is not installed')
    def test_safe_without_K_agda_typecheck(self):
        proof = CORE / 'proofs/Cycle127/SingletonReplay.agda'
        p = subprocess.run(['agda', '--safe', '--without-K',
                            '-i', str(CORE / 'proofs'), str(proof)],
                           capture_output=True, text=True, timeout=120)
        self.assertEqual(p.returncode, 0, p.stdout + p.stderr)

    @unittest.skipUnless(shutil.which('lean'), 'Lean 4 is not installed')
    def test_lean_reference_typecheck(self):
        proof = CORE / 'proofs/Cycle127/SingletonReplay.lean'
        p = subprocess.run(['lean', str(proof)], capture_output=True,
                           text=True, timeout=120)
        self.assertEqual(p.returncode, 0, p.stdout + p.stderr)

if __name__ == '__main__':
    unittest.main()
