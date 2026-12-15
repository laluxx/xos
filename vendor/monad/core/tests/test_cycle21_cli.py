"""CLI entry-point integration tests (without process-launch variability)."""
import io
import json
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import patch
from review_kernel_artifact import main

HERE=Path(__file__).resolve().parent

class CLIIntegration(unittest.TestCase):
    def run_cli(self,p):
        output=io.StringIO()
        with patch('sys.argv',['review_kernel_artifact.py',str(p)]),redirect_stdout(output):
            status=main()
        return status,json.loads(output.getvalue())
    def test_closed_identity_fixture(self):
        status,verdict=self.run_cli(HERE/'fixtures/cycle21-identity.json')
        self.assertEqual(status,0)
        self.assertEqual(verdict['status'],'REFERENCE_CHECKED')
        self.assertEqual(len(verdict['sha256']),64)
    def test_forged_admission_fixture(self):
        status,verdict=self.run_cli(HERE/'fixtures/cycle21-forged.json')
        self.assertEqual(status,1)
        self.assertEqual(verdict['status'],'REJECTED')
    def test_missing_fixture(self):
        status,verdict=self.run_cli(HERE/'fixtures/missing.c21.json')
        self.assertEqual(status,2)
        self.assertEqual(verdict['status'],'UNKNOWN')
    def test_oversize_fixture(self):
        with tempfile.TemporaryDirectory() as td:
            p=Path(td)/'oversized.json';p.write_bytes(b'x'*65537)
            status,verdict=self.run_cli(p)
            self.assertEqual(status,1)
            self.assertEqual(verdict['status'],'REJECTED')

if __name__=='__main__':unittest.main()
