#!/usr/bin/env python3
"""Build and execute every real embedding driver against independent checksums."""
import json
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest


HERE = Path(__file__).resolve().parent
EMBED = HERE.parents[1]
CASES = (
    "integer-roundtrip", "symbol-intern", "binding-read",
    "protected-call", "native-call", "pair-read", "list-walk", "list-walk-256",
)


def expected(case, iterations):
    if case == "integer-roundtrip":
        return sum(i % 1024 for i in range(iterations))
    if case == "symbol-intern":
        return iterations
    if case == "binding-read":
        return sum((i * 4051) % 8192 for i in range(iterations))
    if case == "list-walk":
        return 496 * iterations
    if case == "list-walk-256":
        return 32640 * iterations
    if case == "native-call":
        return sum(i % 1024 + 1 for i in range(iterations))
    return 41 * iterations


class DriverSmoke(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory(prefix="monad-compare-smoke-")
        cls.build = Path(cls.tmp.name)
        flags = ["cc", "-std=c11", "-O3", "-Wall", "-Wextra", "-Wpedantic", "-Werror"]
        subprocess.run(["make", "-C", str(EMBED), "all"], check=True, capture_output=True)
        subprocess.run(flags + ["-I" + str(EMBED / "include"), str(HERE / "monad.c"),
                       str(EMBED / "build/libmonad-surface.a"), "-pthread", "-o", str(cls.build / "monad")],
                       check=True, capture_output=True)
        guile = shlex.split(subprocess.check_output(
            ["pkg-config", "--cflags", "--libs", "guile-3.0"], text=True))
        subprocess.run(flags + [str(HERE / "guile.c"), *guile, "-o", str(cls.build / "guile")],
                       check=True, capture_output=True)
        subprocess.run(flags + ["-shared", "-fPIC", str(HERE / "emacs.c"),
                       "-o", str(cls.build / "emacs.so")], check=True, capture_output=True)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def invoke(self, runtime, case, iterations):
        if runtime == "emacs":
            expression = '(progn (module-load %s) (princ (monad-compare-run %s %d)))' % (
                json.dumps(str(self.build / "emacs.so")), json.dumps(case), int(iterations))
            args = ["emacs", "--batch", "-Q", "--eval", expression]
        else:
            args = [str(self.build / runtime), case, str(iterations)]
        return subprocess.run(args, capture_output=True, text=True, timeout=60)

    def test_eight_workloads_all_three_runtimes(self):
        for iterations in (257, 8193):
            for case in CASES:
                for runtime in ("monad", "guile", "emacs"):
                    with self.subTest(runtime=runtime, case=case, iterations=iterations):
                        result = self.invoke(runtime, case, iterations)
                        self.assertEqual(result.returncode, 0, result.stderr)
                        fields = result.stdout.strip().split()
                        self.assertEqual(len(result.stdout.splitlines()), 1)
                        self.assertEqual(len(fields), 5, result.stdout)
                        self.assertEqual(fields[:3], ["BENCH", case, str(iterations)])
                        self.assertGreater(int(fields[3]), 0)
                        self.assertEqual(int(fields[4]), expected(case, iterations))

    def test_invalid_requests_fail(self):
        checksum_overflow = str((2**64 - 1) // 32640 + 1)
        for runtime in ("monad", "guile", "emacs"):
            for case, iterations in (("unknown", 1), ("pair-read", 0),
                                     ("pair-read", -1),
                                     ("list-walk-256", checksum_overflow)):
                with self.subTest(runtime=runtime, case=case, iterations=iterations):
                    self.assertNotEqual(self.invoke(runtime, case, iterations).returncode, 0)


if __name__ == "__main__":
    unittest.main()
