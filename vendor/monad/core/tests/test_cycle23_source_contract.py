"""Adversarial mutation tests for Cycle 23's source and formatting gate."""
from __future__ import annotations
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
import check_cycle23_context_morphisms as gate

CORE=Path(__file__).resolve().parents[1]
ORIGINAL_READ=Path.read_text

def injected_text(name: str, contents: str):
    target=CORE/name
    def read(path: Path, *args, **kwargs):
        return contents if path==target else ORIGINAL_READ(path,*args,**kwargs)
    return read

class Contract(unittest.TestCase):
    def test_live_contract(self):
        self.assertEqual(gate.inspect(CORE), [])
    def test_no_missing_entry_point(self):
        with tempfile.TemporaryDirectory() as t:
            self.assertTrue(gate.inspect(Path(t)))
    def test_single_lift_of_j_fails(self):
        name='Logic/Derivation/ContextMorphisms.mon'
        text=(CORE/name).read_text()
        bad=text.replace('(lift-substitution (lift-substitution sigma)) motive',
                         '(lift-substitution sigma) motive')
        with patch.object(Path,'read_text',autospec=True,side_effect=injected_text(name,bad)):
            self.assertTrue(any('binder lifting' in x for x in gate.inspect(CORE)))
    def test_renaming_j_single_lift_fails(self):
        name='Logic/Derivation/ContextMorphisms.mon'
        text=(CORE/name).read_text()
        bad=text.replace('(lift-renaming (lift-renaming rho)) motive','(lift-renaming rho) motive')
        with patch.object(Path,'read_text',autospec=True,side_effect=injected_text(name,bad)):
            self.assertTrue(any('binder lifting' in x for x in gate.inspect(CORE)))
    def test_unchecked_authority_fails(self):
        name='Logic/Derivation/ContextMorphisms.mon'
        bad=(CORE/name).read_text()+'\n  CMAdmit : SCExpr n -> Proof goal\n'
        with patch.object(Path,'read_text',autospec=True,side_effect=injected_text(name,bad)):
            self.assertIn('unchecked authority', gate.inspect(CORE))
    def test_tree_indentation_fails(self):
        name='Logic/Derivation/KernelArtifact.mon'
        bad=(CORE/name).read_text().replace('  KernelArtifact ·','   KernelArtifact ·')
        with patch.object(Path,'read_text',autospec=True,side_effect=injected_text(name,bad)):
            self.assertTrue(any('navigation indentation' in x for x in gate.inspect(CORE)))
    def test_old_inline_and_fails(self):
        name='Logic/Derivation/Unification.mon'
        bad=(CORE/name).read_text().replace('next >= 0\n      and distinct-declarations?',
                                            'next >= 0 and distinct-declarations?')
        with patch.object(Path,'read_text',autospec=True,side_effect=injected_text(name,bad)):
            self.assertIn('stale inline conjunction', gate.inspect(CORE))

if __name__=='__main__':unittest.main()
