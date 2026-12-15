"""End-to-end contract for exclusive frontend timing scopes."""

import os
import subprocess
import tempfile
import unittest
from pathlib import Path

from src.testing.monad_binary import find_test_asset


ROOT = Path(__file__).resolve().parents[3]
BINARY = ROOT / "build" / "bin" / "monad"
WORKLOAD = find_test_asset("core_data_list_algorithms.mon")


class CompilerPhaseAccountingTests(unittest.TestCase):
    def test_dependency_scan_is_separate_from_wisp_parse(self):
        if not BINARY.is_file():
            self.skipTest("compiler binary is not built")
        with tempfile.TemporaryDirectory(prefix="monad-phase-contract-") as scratch:
            output = Path(scratch) / "program"
            env = os.environ.copy()
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_CORE_CACHE"] = str(Path(scratch) / "core-cache")
            result = subprocess.run(
                [str(BINARY), str(WORKLOAD), "-q", "--timings", "-o", str(output)],
                cwd=ROOT, env=env, capture_output=True, text=True, timeout=120,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            phases = {}
            for line in result.stdout.splitlines():
                fields = line.split("\t")
                if len(fields) == 4 and fields[0] == "[timing]" and fields[1] == str(WORKLOAD):
                    phases[fields[2]] = int(fields[3])
            self.assertGreater(phases.get("frontend setup + dependencies", 0), 0)
            self.assertGreater(phases.get("wisp+parse", 0), 0)
            self.assertLess(phases["wisp+parse"], phases["frontend setup + dependencies"])


if __name__ == "__main__":
    unittest.main()
