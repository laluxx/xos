"""End-to-end Cycle 58 reference fixture runner, not native monadc."""
from pathlib import Path
import json
import subprocess
import sys
import unittest

HERE=Path(__file__).parent
RUNNER=HERE/'cycle58_source_runner.py'
GOOD=HERE/'fixtures/Cycle58-Good.agda'
BAD=HERE/'fixtures/Cycle58-Rejected.agda'

class Runner(unittest.TestCase):
    def invoke(self,path):
        p=subprocess.run([sys.executable,'-B',str(RUNNER),str(path)],
                         text=True,capture_output=True,timeout=15)
        return p,json.loads(p.stdout)
    def test_good(self):
        p,out=self.invoke(GOOD)
        self.assertEqual(p.returncode,0)
        self.assertEqual(out['status'],'REFERENCE_ELABORATED')
        self.assertFalse(out['trusted'])
    def test_bad(self):
        p,out=self.invoke(BAD)
        self.assertEqual(p.returncode,1)
        self.assertEqual(out['status'],'REJECTED')
    def test_fixture_nested_scope(self):
        _,out=self.invoke(GOOD)
        self.assertIn('Algebra.Identity.Nested.witness',
                      [e['origin'] for e in out['requests']])
    def test_fixture_replay_no_proof(self):
        _,out=self.invoke(GOOD)
        self.assertEqual(out['admission'],'independent-kernel-required')
        self.assertTrue(all(e['admission']=='independent-kernel-required'
                            for e in out['requests']))

if __name__=='__main__':unittest.main()
