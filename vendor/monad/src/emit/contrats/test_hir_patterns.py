#!/usr/bin/env python3
"""Cycle 05 semantic and native contracts for tagged Option/Result HIR.

No third-party Python dependencies. Each test exercises compiled C code;
symbol presence, comments and source-pattern matching are never accepted as
proof of functionality.
"""
from __future__ import annotations

import pathlib
import platform
import subprocess
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def run(*cmd: str, timeout: int = 180) -> str:
    done = subprocess.run(cmd, cwd=ROOT, text=True, capture_output=True,
                          timeout=timeout, check=False)
    if done.returncode:
        raise AssertionError(f"{cmd!r} exited with {done.returncode}:\n"
                             f"stdout:\n{done.stdout}\nstderr:\n{done.stderr}")
    return done.stdout


class HIRPatternContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        run('make', 'build/test_emit_hir_patterns')

    def test_01_exhaustiveness_type_and_scope_fail_closed(self) -> None:
        run('build/test_emit_hir_patterns', '--negative')

    def test_02_interpreter_and_O2_differential_semantics(self) -> None:
        run('build/test_emit_hir_patterns', '--matrix')

    @unittest.skipUnless(platform.system() == 'Linux' and
                         platform.machine() in ('x86_64', 'AMD64'),
                         'requires x86-64 Linux SysV ELF')
    def test_03_linked_native_objects_O0_and_O2(self) -> None:
        run('build/test_emit_hir_patterns', '--objects')
        for suffix in ('', '_opt'):
            objs = [ROOT / 'build' / f'{name}{suffix}.o' for name in (
                'hir_option_case', 'hir_result_case',
                'hir_option_safe_div', 'hir_extreme_payload',
                'hir_nested_tags_case')]
            for obj in objs:
                self.assertEqual(obj.read_bytes()[:4], b'\x7fELF')
            executable = f'build/hir_patterns_contract{suffix}'
            run('cc', '-no-pie', 'tests/hir_patterns_native_caller.c',
                *(str(obj) for obj in objs), '-o', executable)
            run(executable)


if __name__ == '__main__':
    unittest.main()
