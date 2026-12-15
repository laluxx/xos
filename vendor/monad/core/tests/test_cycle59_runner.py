"""Cycle 59 runnable fixture and serialization tests."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import cycle59_agda_typed_hir_reference as h
import test_cycle57_agda_module_fusion as f
import cycle54_agda_scope_graph_reference as g

HERE=Path(__file__).parent
RUNNER=HERE/'cycle59_hir_runner.py'
GOOD=HERE/'fixtures/Cycle59-Good.agda'
BAD=HERE/'fixtures/Cycle59-Rejected.agda'

class IntegrationRunner(unittest.TestCase):
    def invoke(self,path,*args):
        result=subprocess.run([sys.executable,'-B',str(RUNNER),str(path),*map(str,args)],
                              text=True,capture_output=True,timeout=15)
        return result,json.loads(result.stdout)
    def test_01_good(self):
        proc,out=self.invoke(GOOD)
        self.assertEqual(proc.returncode,0)
        self.assertEqual(out['status'],'REFERENCE_RECHECKED_NOT_KERNEL_AUTHORITY')
    def test_02_good_not_trusted(self):
        _,out=self.invoke(GOOD);self.assertFalse(out['trusted'])
    def test_03_declarations(self):
        _,out=self.invoke(GOOD);self.assertEqual(out['checked_declarations'],4)
    def test_04_no_publication(self):
        _,out=self.invoke(GOOD);self.assertIn('NOT_AUTHORIZED',out['publication'])
    def test_05_bad(self):
        proc,out=self.invoke(BAD)
        self.assertEqual(proc.returncode,1)
        self.assertEqual(out['status'],'REJECTED')
    def test_06_bad_not_trusted(self):
        _,out=self.invoke(BAD);self.assertFalse(out['trusted'])
    def test_07_writes_wire(self):
        with tempfile.TemporaryDirectory() as td:
            path=Path(td)/'typed-hir.json'
            proc,out=self.invoke(GOOD,'--hir-out',path)
            self.assertEqual(proc.returncode,0)
            candidate=h.from_json(path.read_text(encoding='utf-8'))
            self.assertEqual(candidate.digest,out['hir_sha256'])
    def test_08_independent_replay_file(self):
        with tempfile.TemporaryDirectory() as td:
            path=Path(td)/'typed-hir.json';self.invoke(GOOD,'--hir-out',path)
            result=h.review_wire(path.read_text(encoding='utf-8'),GOOD.read_text(encoding='utf-8'),g.ScopeGraph(f.REG))
            self.assertEqual(result.checked_nodes,4)
    def test_09_same_wire(self):
        with tempfile.TemporaryDirectory() as td:
            paths=(Path(td)/'a.json',Path(td)/'b.json')
            for path in paths:self.invoke(GOOD,'--hir-out',path)
            self.assertEqual(paths[0].read_bytes(),paths[1].read_bytes())
    def test_10_failure_no_wire(self):
        with tempfile.TemporaryDirectory() as td:
            path=Path(td)/'rejected.json';p,_=self.invoke(BAD,'--hir-out',path)
            self.assertEqual(p.returncode,1);self.assertFalse(path.exists())

if __name__=='__main__':unittest.main()
