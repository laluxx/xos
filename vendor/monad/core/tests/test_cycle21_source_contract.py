"""Mutation checks: an artifact format must fail closed if authority is introduced."""
import tempfile
import unittest
from pathlib import Path
from check_cycle21_artifacts import inspect,REQUIRED

SOURCE=Path(__file__).resolve().parents[1]

class Cycle21SourceContract(unittest.TestCase):
    def sandbox(self,changes=None,missing=None):
        changes=changes or {};missing=set(missing or [])
        t=tempfile.TemporaryDirectory()
        root=Path(t.name)
        for name in REQUIRED:
            p=root/name
            if name in missing:continue
            p.parent.mkdir(parents=True,exist_ok=True)
            p.write_text(changes.get(name,(SOURCE/name).read_text(encoding='utf-8')),encoding='utf-8')
        return t,root
    def test_original_satisfies(self):
        self.assertEqual(inspect(SOURCE),[])
    def test_missing_transport_refused(self):
        for file in REQUIRED:
            with self.subTest(file=file):
                t,r=self.sandbox(missing=[file])
                try:self.assertTrue(inspect(r))
                finally:t.cleanup()
    def test_admit_constructor_refused(self):
        file=REQUIRED[0]
        mutated=(SOURCE/file).read_text()+'\n  KAAdmit : KACandidate -> Proof\n'
        t,r=self.sandbox({file:mutated})
        try:self.assertTrue(any('authority' in s for s in inspect(r)))
        finally:t.cleanup()
    def test_trust_path_refused(self):
        file=REQUIRED[2]
        original=(SOURCE/file).read_text()
        mutated=original.replace('sc.check_closed(request.term, request.goal)', '# proof accepted without checking')
        t,r=self.sandbox({file:mutated})
        try:self.assertTrue(any('REFERENCE' in s for s in inspect(r)))
        finally:t.cleanup()
    def test_no_native_pass_by_reference(self):
        file='tests/run_derivation_cycle21_native.sh'
        original=(SOURCE/file).read_text()
        mutated=original.replace('exit 2','exit 0')
        t,r=self.sandbox({file:mutated})
        try:self.assertTrue(any('NATIVE' in s for s in inspect(r)))
        finally:t.cleanup()

if __name__=='__main__':unittest.main()
