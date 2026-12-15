#!/usr/bin/env python3
"""Cycle 08: executable shared C/Monad HIR, AArch64 PHIs, and target ABI.

Gates rely on built objects, linked calls, and architecture disassembly.
Cross-architecture runtime execution is attempted only with an installed
AArch64 emulator; a successful cross-link is not called an execution test.
"""
from __future__ import annotations

import hashlib
import pathlib
import platform
import shutil
import subprocess
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"


def run(*args: str, timeout: int = 180) -> str:
    task = subprocess.run(args, cwd=ROOT, text=True, capture_output=True,
                          check=False, timeout=timeout)
    if task.returncode:
        raise AssertionError(f"{args!r} returned {task.returncode}:\n"
                             f"{task.stdout}\n{task.stderr}")
    return task.stdout


def digest(path: pathlib.Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


class CAndMonadToHIR(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        run("make", "build/test_emit_hir_a64_phi")
        run("build/test_emit_hir_a64_phi")

    def test_01_same_hir_multitarget_elf(self) -> None:
        for name, arch in (("hir_a64_phi.o", 183),
                           ("hir_a64_phi_o2.o", 183),
                           ("hir_c_monad_shared.o", 62),
                           ("hir_c_monad_shared_o2.o", 62)):
            raw = (BUILD / name).read_bytes()
            self.assertEqual(raw[:4], b"\x7fELF")
            self.assertEqual(int.from_bytes(raw[18:20], "little"), arch)
        if shutil.which("readelf"):
            symbols = run("readelf", "-s", "build/hir_a64_phi.o")
            for name in ("c_pick", "mdfn_monad_pick", "mdfn_swap_iter",
                         "mdfn_safe_quotient", "mdfn_div_pair",
                         "mdfn_mod_pair"):
                self.assertIn(name, symbols)

    def test_02_deterministic_and_borrowed_ir(self) -> None:
        old = {name: digest(BUILD / name) for name in
               ("hir_a64_phi.o", "hir_a64_phi_o2.o",
                "hir_c_monad_shared.o", "hir_c_monad_shared_o2.o")}
        run("build/test_emit_hir_a64_phi")
        self.assertEqual(old, {name: digest(BUILD / name) for name in old})

    @unittest.skipUnless(platform.system() == "Linux" and
                         platform.machine() in ("x86_64", "AMD64"),
                         "native host must be Linux x86-64")
    def test_03_linked_C_and_Monad_same_machine_paths(self) -> None:
        for suffix in ("", "_o2"):
            exe = BUILD / ("hir_shared_oracle" + suffix)
            run("cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                "-no-pie", "tests/hir_c_monad_shared_caller.c",
                f"build/hir_c_monad_shared{suffix}.o", "-o", str(exe))
            self.assertIn("23030 differential cases OK", run(str(exe)))

    @unittest.skipUnless(shutil.which("llvm-objdump"),
                         "requires real AArch64 instruction disassembler")
    def test_04_phi_edges_parallel_swaps_and_guarded_division(self) -> None:
        disasm = run("llvm-objdump", "-d", "build/hir_a64_phi.o")
        self.assertIn("<mdfn_swap_iter>", disasm)
        self.assertIn("<mdfn_safe_quotient>", disasm)
        self.assertRegex(disasm, r"\bcbz\b")
        self.assertRegex(disasm, r"\bsdiv\b")
        self.assertRegex(disasm, r"\bbrk\b")
        self.assertRegex(disasm, r"\bmsub\b")
        self.assertRegex(disasm, r"\bb\b")
        # Disassembly proves encoding and structural branching, not behavior.

    @unittest.skipUnless(shutil.which("clang") and shutil.which("ld.lld"),
                         "cross compiler and LLD required")
    def test_05_AAPCS64_freestanding_cross_link(self) -> None:
        caller = BUILD / "hir_a64_phi_cross_caller.o"
        run("clang", "--target=aarch64-linux-gnu", "-std=c11", "-O2",
            "-Wall", "-Wextra", "-Werror", "-ffreestanding",
            "-fno-stack-protector", "-c", "tests/hir_a64_phi_cross_caller.c",
            "-o", str(caller))
        for suffix in ("", "_o2"):
            obj = BUILD / f"hir_a64_phi{suffix}.o"
            binary = BUILD / f"hir_a64_phi_exec{suffix}"
            run("ld.lld", "-m", "aarch64elf", "-static", "-e", "_start",
                str(obj), str(caller), "-o", str(binary))
            if shutil.which("readelf"):
                self.assertIn("AArch64", run("readelf", "-h", str(binary)))
            if shutil.which("qemu-aarch64"):
                run("qemu-aarch64", str(binary), timeout=60)
                for trap_case in range(1, 5):
                    trap_caller = BUILD / f"hir_a64_trap_{trap_case}_caller.o"
                    trap_binary = BUILD / f"hir_a64_trap_{trap_case}{suffix}"
                    run("clang", "--target=aarch64-linux-gnu", "-std=c11",
                        "-O2", "-Wall", "-Wextra", "-Werror", "-ffreestanding",
                        "-fno-stack-protector",
                        f"-DHIR_A64_TRAP_CASE={trap_case}", "-c",
                        "tests/hir_a64_phi_cross_caller.c",
                        "-o", str(trap_caller))
                    run("ld.lld", "-m", "aarch64elf", "-static", "-e",
                        "_start", str(obj), str(trap_caller), "-o",
                        str(trap_binary))
                    result = subprocess.run(
                        ["qemu-aarch64", str(trap_binary)], cwd=ROOT, text=True,
                        capture_output=True, check=False, timeout=60)
                    self.assertNotEqual(
                        result.returncode, 0,
                        f"Cycle 8 trap case {trap_case} returned normally")


if __name__ == "__main__":
    unittest.main()
