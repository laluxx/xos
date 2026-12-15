#!/usr/bin/env python3
"""Cycle 03 compatibility contracts accompanying the Cycle 04 HIR port."""
from __future__ import annotations
import pathlib
import platform
import subprocess
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def invoke(*argv: str) -> str:
    result = subprocess.run(argv, cwd=ROOT, check=False, capture_output=True,
                            text=True, timeout=180)
    if result.returncode:
        raise AssertionError(f'{argv!r} exited {result.returncode}:\n'
                             f'{result.stdout}\n{result.stderr}')
    return result.stdout


class HIRModuleRegressionContracts(unittest.TestCase):
    def test_canonical_mhir_and_artifact_cache_remain_compatible(self) -> None:
        invoke('make', 'build/test_emit_hir')
        invoke('build/test_emit_hir')

    @unittest.skipUnless(platform.system() == 'Linux' and
                         platform.machine() in ('x86_64', 'AMD64'),
                         'existing native acceptance expects x86-64 ELF')
    def test_existing_cycle03_native_link_contract(self) -> None:
        invoke('make', 'hir-native-acceptance')


if __name__ == '__main__':
    unittest.main()
