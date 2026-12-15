"""Optional real typechecking of the Cycle 126 without-K proof."""
from __future__ import annotations
import pathlib
import shutil
import subprocess
import unittest

CORE = pathlib.Path(__file__).resolve().parents[1]


class AgdaSingletonProof(unittest.TestCase):
    @unittest.skipUnless(shutil.which('agda'), 'Agda compiler not installed in this environment')
    def test_agda_safe_without_k(self):
        result = subprocess.run(
            ['agda', '-i', str(CORE / 'proofs'),
             str(CORE / 'proofs/Cycle126/SingletonContraction.agda')],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            text=True, timeout=120,
        )
        self.assertEqual(result.returncode, 0, result.stdout)


if __name__ == '__main__':
    unittest.main()
