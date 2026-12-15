#!/usr/bin/env python3
"""Cycle 07: real AArch64 object emission, ABI and relocation contracts.

Requires only stdlib Python, a host C compiler, and binutils readelf. A cross
link/execute test is enabled when clang/LLD (and optionally qemu) exist. No
source-level grep is counted as evidence of working code generation.
"""
from __future__ import annotations

import hashlib
import pathlib
import shutil
import subprocess
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
BUILD = ROOT / 'build'


def run(*args: str, timeout: int = 180) -> str:
    result = subprocess.run(args, cwd=ROOT, capture_output=True, text=True,
                            timeout=timeout, check=False)
    if result.returncode:
        raise AssertionError(f'{args!r} returned {result.returncode}:\n'
                             f'{result.stdout}\n{result.stderr}')
    return result.stdout


def digest(path: pathlib.Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


class HIRAArch64Contracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        run('make', 'build/test_emit_hir_a64')
        run('build/test_emit_hir_a64')

    def test_01_real_elf_relocatable_and_symbols(self) -> None:
        if not shutil.which('readelf'):
            self.skipTest('readelf is required for structural ELF checks')
        obj = BUILD / 'hir_a64_scalar.o'
        data = obj.read_bytes()
        self.assertEqual(data[:4], b'\x7fELF')
        self.assertEqual(data[4], 2)  # ELFCLASS64
        self.assertEqual(data[5], 1)  # little endian
        self.assertEqual(int.from_bytes(data[18:20], 'little'), 183)  # EM_AARCH64
        hdr = run('readelf', '-h', str(obj))
        self.assertIn('Relocatable file', hdr)
        symbols = run('readelf', '-s', str(obj))
        for symbol in ('arm_entry', 'mdfn_worker',
                       'mdfn_external_bridge', 'mdfn_eight_fold',
                       'mdfn_zero_local', 'external_adjust'):
            self.assertIn(symbol, symbols)
        relocs = run('readelf', '-r', str(obj))
        self.assertEqual(relocs.count('R_AARCH64_CALL26'), 2)
        self.assertIn('mdfn_worker', relocs)
        self.assertIn('external_adjust', relocs)

    def test_02_reproducibility_and_atomic_rejection(self) -> None:
        original = digest(BUILD / 'hir_a64_scalar.o')
        run('build/test_emit_hir_a64')
        self.assertEqual(digest(BUILD / 'hir_a64_scalar.o'), original)
        run('build/test_emit_hir_a64', '--negative')
        self.assertEqual(digest(BUILD / 'hir_a64_scalar.o'), original)

    @unittest.skipUnless(shutil.which('llvm-objdump'),
                         'llvm-objdump is required to inspect instructions')
    def test_03_real_instructions_and_branches(self) -> None:
        output = run('llvm-objdump', '-d', str(BUILD / 'hir_a64_scalar.o'))
        for op in ('stp', 'ldp', 'str', 'ldr', 'mul', 'add', 'sub',
                   'cmp', 'cbz', 'ret', 'bl'):
            self.assertRegex(output, rf'\b{op}\b')
        self.assertIn('mdfn_worker', output)

    @unittest.skipUnless(shutil.which('clang') and shutil.which('ld.lld'),
                         'AArch64 cross compiler/linker not present')
    def test_04_cross_link_AAPCS64_and_relax_calls(self) -> None:
        source = 'tests/hir_a64_cross_caller.c'
        caller = BUILD / 'hir_a64_cross_caller.o'
        run('clang', '--target=aarch64-linux-gnu', '-std=c11', '-O2',
            '-Wall', '-Wextra', '-Werror', '-ffreestanding',
            '-fno-stack-protector', '-c', source, '-o', str(caller))
        for suffix in ('', '_o2'):
            native = BUILD / f'hir_a64_scalar{suffix}.o'
            target = BUILD / f'hir_a64_executable{suffix}'
            run('ld.lld', '-m', 'aarch64elf', '-static', '-e', '_start',
                str(native), str(caller), '-o', str(target))
            if shutil.which('readelf'):
                hdr = run('readelf', '-h', str(target))
                self.assertIn('AArch64', hdr)
                self.assertIn('EXEC (Executable file)', hdr)
                self.assertIn('There are no relocations',
                              run('readelf', '-r', str(target)))
            if shutil.which('qemu-aarch64'):
                run('qemu-aarch64', str(target), timeout=60)


if __name__ == '__main__':
    unittest.main()
