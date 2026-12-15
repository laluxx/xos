#!/usr/bin/env python3
"""Native HIR/SSA/module/object executable contracts (requires Linux x86-64)."""
from __future__ import annotations
import pathlib
import platform
import subprocess
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def run(*cmd: str, timeout: int = 180) -> str:
    result = subprocess.run(cmd, cwd=ROOT, text=True, capture_output=True,
                            timeout=timeout, check=False)
    if result.returncode:
        raise AssertionError(f'{cmd!r} returned {result.returncode}:\n'
                             f'{result.stdout}\n{result.stderr}')
    return result.stdout


class HIRNativeContracts(unittest.TestCase):
    @unittest.skipUnless(platform.system() == 'Linux' and
                         platform.machine() in ('x86_64', 'AMD64'),
                         'native ELF x86-64 contract requires Linux x86-64')
    def test_linked_machine_execution_across_704_calls(self) -> None:
        run('make', 'build/test_emit_hir_semantic')
        run('build/test_emit_hir_semantic', '--native-object')
        names = ('hir_sem_contract', 'hir_sem_safe_div', 'hir_sem_boolean_eq')
        for suffix in ('', '_opt'):
            objects = [ROOT / 'build' / f'{name}{suffix}.o' for name in names]
            for object_file in objects:
                self.assertEqual(object_file.read_bytes()[:4], b'\x7fELF')
            run('cc', '-no-pie', 'tests/hir_sem_native_caller.c',
                *(str(object_file) for object_file in objects),
                '-o', f'build/hir_sem_native_caller{suffix}')
            run(f'build/hir_sem_native_caller{suffix}')


if __name__ == '__main__':
    unittest.main()
