"""Adversarial mutations of the Cycle 24 textual integration gate."""
from __future__ import annotations
from pathlib import Path
from unittest.mock import patch
import unittest
import check_cycle24_metatheory as gate

CORE=Path(__file__).resolve().parents[1]


def inject(name, edited):
    original=Path.read_text
    def read(self, *args, **kwargs):
        if self == CORE/name:return edited
        return original(self,*args,**kwargs)
    return read


class SourceGate(unittest.TestCase):
    def test_baseline(self):self.assertEqual(gate.inspect(CORE),[])

    def test_missing_file(self):
        with patch.object(Path,'is_file',autospec=True,
                          side_effect=lambda p:False if p==CORE/'tests/typed_reduction_reference.py' else Path.exists(p)):
            self.assertTrue(any('missing' in x for x in gate.inspect(CORE)))

    def test_missing_double_j_lift(self):
        name='tests/structural_laws_reference.py'
        bad=(CORE/name).read_text().replace('(e.motive, 2)','(e.motive, 1)')
        with patch.object(Path,'read_text',autospec=True,side_effect=inject(name,bad)):
            self.assertTrue(any('two-binder J' in x for x in gate.inspect(CORE)))

    def test_missing_trust_boundary(self):
        name='Logic/Derivation/Metatheory.mon'
        bad=(CORE/name).read_text().replace('NO mechanized universal proof','nonmechanized research')
        with patch.object(Path,'read_text',autospec=True,side_effect=inject(name,bad)):
            self.assertTrue(any('trust-boundary' in x for x in gate.inspect(CORE)))

    def test_missing_beta_rule(self):
        name='tests/typed_reduction_reference.py'
        bad=(CORE/name).read_text().replace("'J-β'", "'unknown'")
        with patch.object(Path,'read_text',autospec=True,side_effect=inject(name,bad)):
            self.assertTrue(any('reduction contract' in x for x in gate.inspect(CORE)))

    def test_missing_check_after_step(self):
        name='tests/typed_reduction_reference.py'
        bad=(CORE/name).read_text().replace('sk.check(ctx, after, ty)','pass  # removed type check')
        with patch.object(Path,'read_text',autospec=True,side_effect=inject(name,bad)):
            self.assertTrue(any('reduction contract' in x for x in gate.inspect(CORE)))

    def test_native_gate_removal(self):
        name='tests/run_derivation_cycle24_native.sh'
        bad=(CORE/name).read_text().replace('exit 2','exit 0')
        with patch.object(Path,'read_text',autospec=True,side_effect=inject(name,bad)):
            self.assertTrue(any('native gate' in x for x in gate.inspect(CORE)))

    def test_missing_constructor(self):
        name='tests/structural_laws_reference.py'
        bad=(CORE/name).read_text().replace('sk.Fst, sk.Snd','sk.Fst')
        with patch.object(Path,'read_text',autospec=True,side_effect=inject(name,bad)):
            self.assertTrue(any('constructor' in x for x in gate.inspect(CORE)))


if __name__=='__main__':unittest.main()
