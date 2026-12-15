#!/usr/bin/env python3
"""Autonomous HIR Cycle 04 executable contracts; stdlib only.

Drop `contrats/` into an Emit checkout, run:
    python3 -m unittest discover -s contrats -p 'test_*.py' -v
Each contract tests semantic behavior, not merely the presence of an API.
"""
from __future__ import annotations
import pathlib
import subprocess
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
TEST = ROOT / 'build' / 'test_emit_hir_semantic'


def run(*cmd: str, timeout: int = 180) -> str:
    result = subprocess.run(cmd, cwd=ROOT, text=True, capture_output=True,
                            timeout=timeout, check=False)
    if result.returncode:
        raise AssertionError(f'{cmd!r} returned {result.returncode}:\n'
                             f'{result.stdout}\n{result.stderr}')
    return result.stdout


class HIRSemanticContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        run('make', 'build/test_emit_hir_semantic')

    def test_scope_type_and_atomicity(self) -> None:
        run(str(TEST), '--negative')

    def test_nested_branches_and_traps_with_o2(self) -> None:
        run(str(TEST), '--matrix')

    def test_semantic_projection_is_deterministic(self) -> None:
        first = run(str(TEST), '--projection')
        self.assertEqual(first, run(str(TEST), '--projection'))
        for token in ('◇ difference?', 'equation (x: Int, y: Int): Int',
                      'def delta : Int', 'guard (delta >= 0) : Int',
                      'otherwise', '◇ bool-equal?',
                      'equation (a: Bool, b: Bool): Int'):
            self.assertIn(token, first)

    def test_projection_at_maximum_verified_depth(self) -> None:
        run(str(TEST), '--projection-depth')


if __name__ == '__main__':
    unittest.main()
