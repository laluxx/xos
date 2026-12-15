#!/usr/bin/env python3
"""Cycle 06 independent build-context, concurrency and transaction contracts."""
from __future__ import annotations
import pathlib
import subprocess
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
BIN = ROOT / 'build' / 'test_emit_hir_context'


def run(*args: str) -> str:
    p = subprocess.run(args, cwd=ROOT, text=True, capture_output=True,
                       timeout=180, check=False)
    if p.returncode:
        raise AssertionError(f'{args}: rc={p.returncode}\n{p.stdout}\n{p.stderr}')
    return p.stdout


class HIRContextContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        run('make', 'build/test_emit_hir_context')

    def test_thread_isolation_and_module_rollback(self) -> None:
        # Repeat, not just a single lucky concurrent scheduling decision.
        for _ in range(3):
            result = run(str(BIN))
            self.assertIn('4 parallel policies, 96 runs', result)
            self.assertIn('atomic modules OK', result)


if __name__ == '__main__':
    unittest.main()
