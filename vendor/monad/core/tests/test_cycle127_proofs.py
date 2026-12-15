"""Attempt actual Agda / Lean4 checking if binaries are available.

A skip is not a proof check. Source-contract tests live separately.
"""
from __future__ import annotations

import pathlib
import shutil
import subprocess
import unittest

CORE = pathlib.Path(__file__).resolve().parents[1]


class ProofCompilers(unittest.TestCase):
    @unittest.skipUnless(shutil.which('agda'), 'agda not installed')
    def test_agda_safe_without_k(self):
        result = subprocess.run(
            ['agda', '-i', str(CORE / 'proofs'),
             str(CORE / 'proofs/Cycle127/SingletonReplay.agda')],
            capture_output=True, text=True, timeout=180,
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    @unittest.skipUnless(shutil.which('lean'), 'Lean4 not installed')
    def test_lean4_eq_rec_reference(self):
        result = subprocess.run(
            ['lean', str(CORE / 'proofs/Cycle127/SingletonReplay.lean')],
            capture_output=True, text=True, timeout=180,
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == '__main__':
    unittest.main()
