#!/usr/bin/env python3
"""Cycle 06 executable HIR Lisp contracts for standalone auto-runners.

Runs generated native C fixtures; no privileged access, external packages or
preexisting build files needed. Each assertion checks actual behavior.
"""
from __future__ import annotations
import pathlib
import subprocess
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
BIN = ROOT / 'build' / 'test_emit_hir_sexp'


def run(*args: str) -> str:
    p = subprocess.run(args, cwd=ROOT, text=True, capture_output=True,
                       timeout=180, check=False)
    if p.returncode:
        raise AssertionError(f'{args}: rc={p.returncode}\n{p.stdout}\n{p.stderr}')
    return p.stdout


class HIRLispContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        run('make', 'build/test_emit_hir_sexp')

    def test_canonical_lisp_roundtrip_and_o2_execution(self) -> None:
        run(str(BIN), '--matrix')

    def test_reader_failure_atomicity_and_negative_semantics(self) -> None:
        run(str(BIN), '--negative')


if __name__ == '__main__':
    unittest.main()
