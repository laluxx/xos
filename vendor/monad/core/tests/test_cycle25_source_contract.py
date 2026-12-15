"""Mutation tests for Cycle 25 source-integrity and trust boundary."""
from __future__ import annotations
import tempfile
from pathlib import Path
import unittest
import check_cycle25_preservation as contract

ROOT=Path(__file__).resolve().parents[1]

class Contract(unittest.TestCase):
    def test_original(self):
        self.assertEqual(contract.inspect(ROOT),[])

    def fixture(self):
        temp=tempfile.TemporaryDirectory()
        root=Path(temp.name)
        for item in contract.REQUIRED:
            dest=root/item
            dest.parent.mkdir(parents=True,exist_ok=True)
            dest.write_text((ROOT/item).read_text())
        return temp,root

    def test_missing_module(self):
        temp,root=self.fixture()
        try:
            (root/contract.REQUIRED[0]).unlink()
            self.assertTrue(contract.inspect(root))
        finally:temp.cleanup()

    def test_missing_paper(self):
        temp,root=self.fixture()
        try:
            (root/contract.REQUIRED[1]).unlink()
            self.assertTrue(contract.inspect(root))
        finally:temp.cleanup()

    def test_missing_second_implementation(self):
        temp,root=self.fixture()
        try:
            f=root/contract.REQUIRED[2]
            f.write_text(f.read_text().replace('def _second_substitute(', 'def forge_substitution('))
            self.assertTrue(contract.inspect(root))
        finally:temp.cleanup()

    def test_missing_unknown_gate(self):
        temp,root=self.fixture()
        try:
            f=root/contract.REQUIRED[2]
            f.write_text(f.read_text().replace("'UNKNOWN'", "'CERTIFIED'"))
            self.assertTrue(contract.inspect(root))
        finally:temp.cleanup()

    def test_unchecked_authority(self):
        temp,root=self.fixture()
        try:
            f=root/contract.REQUIRED[0]
            f.write_text(f.read_text()+"\n  CMAdmit : CMPreservationObservation\n")
            self.assertTrue(contract.inspect(root))
        finally:temp.cleanup()

    def test_missing_native_block(self):
        temp,root=self.fixture()
        try:
            f=root/contract.REQUIRED[-1]
            f.write_text(f.read_text().replace('exit 2','exit 0'))
            self.assertTrue(contract.inspect(root))
        finally:temp.cleanup()

    def test_lost_j_motive(self):
        temp,root=self.fixture()
        try:
            f=root/contract.REQUIRED[1]
            f.write_text(f.read_text().replace('↑↑',''))
            self.assertTrue(contract.inspect(root))
        finally:temp.cleanup()

    def test_misaligned_navigation(self):
        temp,root=self.fixture()
        try:
            f=root/contract.REQUIRED[0]
            f.write_text(f.read_text().replace('  ├─ Γ ⊢ t', '   ├─ Γ ⊢ t'))
            self.assertTrue(contract.inspect(root))
        finally:temp.cleanup()


if __name__=='__main__':unittest.main()
