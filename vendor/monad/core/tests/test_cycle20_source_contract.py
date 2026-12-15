"""Mutation checks: source contract must catch removal of critical invariants."""
from __future__ import annotations
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from check_cycle20_scoped import inspect,REQUIRED

ORIGINAL=Path(__file__).resolve().parents[1]

class ScopeSourceContract(unittest.TestCase):
    def _fixture(self):
        temp=TemporaryDirectory(prefix='monad-c20-contract-')
        root=Path(temp.name)
        for rel in REQUIRED:
            p=root/rel;p.parent.mkdir(parents=True,exist_ok=True)
            p.write_bytes((ORIGINAL/rel).read_bytes())
        return temp,root
    def test_valid_source(self):
        self.assertEqual(inspect(ORIGINAL),[])
    def test_absent_source_detected(self):
        tmp,root=self._fixture()
        with tmp:
            (root/REQUIRED[0]).unlink()
            self.assertTrue(inspect(root))
    def test_fin_scope_erasure_detected(self):
        tmp,root=self._fixture()
        with tmp:
            p=root/REQUIRED[0];p.write_text(p.read_text().replace('SCVariable    : Fin n','SCVariable    : Int'))
            self.assertIn('SCVariable must carry Fin n',inspect(root))
    def test_j_two_binders_required(self):
        tmp,root=self._fixture()
        with tmp:
            p=root/REQUIRED[0];p.write_text(p.read_text().replace('SCExpr (S (S n))','SCExpr (S n)',1))
            self.assertIn('J must bind y,p in motive only',inspect(root))
    def test_telescope_rejects_unscoped_entry(self):
        tmp,root=self._fixture()
        with tmp:
            p=root/REQUIRED[0];p.write_text(p.read_text().replace('SCBind  : SCTelescope n -> SCExpr n','SCBind  : SCTelescope n -> SCExpr (S n)'))
            self.assertIn('context prefix scope',inspect(root))
    def test_axiom_constructor_forbidden(self):
        tmp,root=self._fixture()
        with tmp:
            p=root/REQUIRED[0];p.write_text(p.read_text()+'\n  SCAdmit : SCExpr n\n')
            self.assertIn('unchecked authority constructor',inspect(root))
    def test_reference_missing_detected(self):
        tmp,root=self._fixture()
        with tmp:
            (root/REQUIRED[2]).unlink()
            self.assertTrue(inspect(root))
    def test_native_gate_fail_closed(self):
        tmp,root=self._fixture()
        with tmp:
            p=root/'tests/run_derivation_cycle20_native.sh'
            p.write_text(p.read_text().replace('exit 2','exit 0'))
            self.assertIn('NATIVE gate missing exit 2',inspect(root))

if __name__=='__main__':unittest.main()
