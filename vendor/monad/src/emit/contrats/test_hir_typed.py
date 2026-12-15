#!/usr/bin/env python3
"""Cycle 10 self-contained HIR typed-wire and independent bitvector contracts."""
from __future__ import annotations

import hashlib
import pathlib
import platform
import shutil
import subprocess
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"


def run(*args: str) -> str:
    process = subprocess.run(args, cwd=ROOT, text=True, capture_output=True,
                             check=False, timeout=180)
    if process.returncode:
        raise AssertionError(f"{args}: {process.stdout}\n{process.stderr}")
    return process.stdout


def signed(bits: int, width: int) -> int:
    value = bits & ((1 << width) - 1)
    return value - (1 << width) if value & (1 << (width - 1)) else value


def independent_semantics(width: int, is_signed: int, operation: int,
                          a_raw: int, b_raw: int) -> tuple[int, int]:
    mask = (1 << width) - 1
    a, b = a_raw & mask, b_raw & mask
    x = signed(a, width) if is_signed else a
    y = signed(b, width) if is_signed else b
    minimum, maximum = -(1 << (width - 1)), (1 << (width - 1)) - 1
    if operation == 1:
        result = x + y
    elif operation == 2:
        result = x - y
    elif operation == 3:
        result = x * y
    elif operation in (4, 5):
        if b == 0 or (is_signed and x == minimum and y == -1):
            return 1, 0
        quotient = abs(x) // abs(y)
        if (x < 0) != (y < 0):
            quotient = -quotient
        result = quotient if operation == 4 else x - quotient * y
    elif operation == 6:
        if b >= width or (is_signed and x < 0):
            return 1, 0
        result = x * (1 << b)
    elif operation == 7:
        if b >= width:
            return 1, 0
        result = x >> b if is_signed else a >> b
        if is_signed and x < 0:
            return 2, result & mask
    elif operation == 8:
        result = a & b
    elif operation == 9:
        result = a | b
    elif operation == 10:
        result = a ^ b
    elif operation == 11:
        result = int(a == b)
    elif operation == 12:
        result = int(x < y)
    elif operation == 13:
        result = int(x <= y)
    else:
        raise AssertionError(f"unknown operation {operation}")
    if is_signed and operation in (1, 2, 3, 6) and not minimum <= result <= maximum:
        return 1, 0
    return 0, result & mask


class TypedHIRContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        run("make", "-j4", "build/test_emit_hir_typed",
            "build/test_emit_hir_bitvector")
        run("build/test_emit_hir_typed")

    def test_01_typed_envelope_and_payload_hash(self) -> None:
        raw = (BUILD / "hir_typed_cycle10.mhty").read_bytes()
        self.assertEqual(raw[:8], b"MHTY\x01\r\n\x00")
        self.assertEqual(int.from_bytes(raw[8:12], "little"), 1)
        self.assertEqual(int.from_bytes(raw[12:16], "little"), 1)
        self.assertEqual(int.from_bytes(raw[16:20], "little"), 2)
        meta = int.from_bytes(raw[20:24], "little")
        inner = int.from_bytes(raw[24:28], "little")
        self.assertEqual(len(raw), 80 + meta + inner)
        self.assertEqual(raw[80 + meta:84 + meta], b"MHIR")
        self.assertEqual(raw[32:64], hashlib.sha256(raw[:32] + raw[80:]).digest())
        self.assertEqual(raw[64:80], b"\x00" * 16)

    def test_02_repeatable_canonical_wire_output(self) -> None:
        old = hashlib.sha256(
            (BUILD / "hir_typed_cycle10.mhty").read_bytes()).digest()
        run("build/test_emit_hir_typed")
        new = hashlib.sha256(
            (BUILD / "hir_typed_cycle10.mhty").read_bytes()).digest()
        self.assertEqual(old, new)

    def test_03_bitvector_independent_python_oracle(self) -> None:
        vectors = run("build/test_emit_hir_bitvector", "--vectors").splitlines()
        self.assertEqual(len(vectors), 10000)
        for line in vectors:
            width, sign, op, lhs, rhs, status, bits = map(int, line.split())
            expected = independent_semantics(width, sign, op, lhs, rhs)
            self.assertEqual((status, bits), expected, line)

    def test_04_integer_conversions_oracle(self) -> None:
        lines = run("build/test_emit_hir_bitvector", "--conversions").splitlines()
        expected_cases = {
            (source_width, dest_width, signedness)
            for source_width in range(1, 65, 3)
            for dest_width in range(1, 65, 5)
            for signedness in range(4)
        }
        actual_cases: set[tuple[int, int, int]] = set()
        for line in lines:
            source, dest, sign, raw, status, bits = map(int, line.split())
            actual_cases.add((source, dest, sign))
            original = (signed(raw, source) if sign & 1 else
                        raw & ((1 << source) - 1))
            if sign & 2 and not -(1 << (dest - 1)) <= original <= (1 << (dest - 1)) - 1:
                self.assertEqual(status, 2)
            else:
                self.assertEqual(status, 0)
            self.assertEqual(bits, original & ((1 << dest) - 1))
        self.assertEqual(actual_cases, expected_cases)

    @unittest.skipUnless(platform.system() == "Linux" and
                         platform.machine() in ("x86_64", "AMD64") and
                         shutil.which("cc"), "requires Linux x86-64 C linker")
    def test_05_typed_envelope_native_pre_and_post_o2(self) -> None:
        for suffix in ("", "_o2"):
            object_name = f"build/hir_typed_native{suffix}.o"
            self.assertEqual((ROOT / object_name).read_bytes()[:4], b"\x7fELF")
            executable = BUILD / f"hir_typed_external{suffix}"
            run("cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                "-no-pie", "tests/hir_typed_native_caller.c", object_name,
                "-o", str(executable))
            self.assertIn("65537 typed-envelope/native SSA calls OK",
                          run(str(executable)))

    def test_06_boundary_c_contract(self) -> None:
        self.assertIn("boundary cases OK", run("build/test_emit_hir_bitvector"))


if __name__ == "__main__":
    unittest.main()
