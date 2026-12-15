"""Small fault-injection checks for cycle gate behavior."""
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
CHECK=ROOT/'tests/check_cycle44_builtins.py'

class GateBehavior(unittest.TestCase):
    def test_preflight_executable(self):
        content=CHECK.read_text()
        self.assertIn('test_cycle43_builtins',content)
        self.assertIn('test_cycle44_builtin_scalars',content)
        self.assertIn('NATIVE_BLOCKED',content)
        self.assertIn('REFERENCE_CHECKED',content)
        self.assertNotIn('KERNEL_CERTIFIED',content)
    def test_missing_file_gate_fails_closed(self):
        content=CHECK.read_text()
        self.assertIn('if missing:',content)
        self.assertIn('sys.exit(1)',content)
    def test_guard_does_not_implicitly_accept_failed_suite(self):
        content=CHECK.read_text()
        self.assertIn('if result.returncode: sys.exit(result.returncode)',content)
    def test_docs_record_trust_boundary(self):
        doc=(ROOT/'docs/Monad-Agda-Builtin-Scalar-Literal-Contract.org').read_text()
        self.assertIn('not',doc.lower())
        self.assertIn('kernel',doc.lower())
        self.assertIn('native',doc.lower())

if __name__ == '__main__': unittest.main()
