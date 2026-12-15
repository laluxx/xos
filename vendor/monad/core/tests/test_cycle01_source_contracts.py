#!/usr/bin/env python3
"""Conservative source contract checks for Cycle 01.

These are static checks, NOT a substitute for parsing/compiling .mon files or
executing Monad's test declarations. Run from anywhere with Python 3.
"""
from pathlib import Path
import re
import unittest

CORE = Path(__file__).resolve().parents[1]


def text(rel):
    return (CORE / rel).read_text(encoding="utf-8")


def definition(source, name):
    pattern = rf"(?m)^define {re.escape(name)}(?:\s|$)"
    result = re.search(pattern, source)
    if not result:
        raise AssertionError(f"missing definition: {name}")
    next_start = re.search(r"(?m)^(?:define |method |instance |tests\s*$)", source[result.end():])
    return source[result.start():result.end()+next_start.start()] if next_start else source[result.start():]


class ContractTests(unittest.TestCase):
    def test_copy_identity_before_truncation(self):
        io = text("IO/File.mon")
        self.assertNotIn("O_TRUNC", definition(io, "open-copy-target"))
        self.assertIn("O_WRONLY O_CREAT", definition(io, "open-copy-target"))
        self.assertIn("open-copy-target target-path", definition(io, "copy-after-source-open"))
        self.assertIn("stat-open-file source", definition(io, "copy-after-source-open"))
        self.assertIn("stat-open-file target", definition(io, "copy-after-source-stat"))
        self.assertIn("same-open-file? source-stat target-stat", definition(io, "copy-after-target-stat"))
        self.assertIn("Left IOSameFile", definition(io, "copy-after-target-stat"))
        self.assertIn("sys-ftruncate target.descriptor 0", definition(io, "copy-checked-handles"))
        self.assertIn("copy-checked-handles source target", definition(io, "copy-after-target-stat"))
        self.assertIn("sys-fstat handle.descriptor", definition(io, "stat-open-file"))
        self.assertIn("sys-fstat", text("System/Posix/FileDescriptor.mon"))
        self.assertIn("IOSameFile", text("IO.mon"))

    def test_vulkan_fixed_array_bounds(self):
        v = text("Graphics/Vulkan.mon")
        d = definition(v, "enumerate-immediate-devices")
        self.assertLess(d.index("count > (U32 8)"), d.index("vkEnumeratePhysicalDevices"))
        self.assertIn("immediate-device-count-safe? count", d)
        q = definition(v, "select-immediate-queue")
        self.assertRegex(q.split("vkGetPhysicalDeviceQueueFamilyProperties", 1)[0],
                         r"queue-count\s*\|\s*>\s*\(U32\s+32\)\s*->\s*-1")
        f = definition(v, "choose-immediate-surface-format")
        self.assertLess(f.index("count > (U32 64)"), f.index("vkGetPhysicalDeviceSurfaceFormatsKHR"))
        images = definition(v, "create-immediate-image-views")
        self.assertIn("graphics-image-count > (U32 8)", images)
        self.assertIn("populate-immediate-image-views", images)

    def test_float_total_order_integrated_into_instances(self):
        eq = text("prelude/Data/Eq.mon")
        order = text("prelude/Data/Ord.mon")
        # A free-standing x=x helper is not valid with the current compiler's
        # instance-resolution behavior. Raw IEEE guards must stay within the
        # primitive instances, where existing Core lowered them to LLVM fcmp.
        self.assertNotIn("define float-is-nan-for-eq?", eq)
        self.assertRegex(eq, r"(?s)instance Eq Float\s+\(eq\? x y\)\s+=>\s+\(or\? \(= x y\).*\(not\? \(= x x\)\).*\(not\? \(= y y\)\)")
        self.assertNotIn("define float-nan-for-order?", order)
        self.assertRegex(order, r"(?s)instance Ord Float\s+lt\? x y ->\s+if not\? \(<= x x\) then False")
        self.assertRegex(order, r"(?s)instance Ord Float.*lte\? x y ->\s+if not\? \(<= x x\) then \(not\? \(<= y y\)\)")


if __name__ == "__main__":
    unittest.main(verbosity=2)
