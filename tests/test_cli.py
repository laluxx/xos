"""Exercise the same four entry points users invoke, without a display."""
import json
import os
import subprocess
import sys
import unittest
from unittest.mock import patch

from xos.cli import main
from xos.config import ROOT


class CLITests(unittest.TestCase):
    def command(self, *args):
        return subprocess.run([sys.executable, "-B", "-m", "xos", *args],
                              cwd=ROOT, capture_output=True, text=True, timeout=30)

    def test_noninteractive_run(self):
        result = self.command("run")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("XOS", result.stdout)
        self.assertNotIn("\x1b", result.stdout)

    def test_plan_json(self):
        result = self.command("run", "--plan", "--json")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout)["host_changes"], [])

    def test_conflicting_actions_rejected(self):
        self.assertEqual(self.command("run", "--iso", "--vm").returncode, 2)

    def test_unknown_action_rejected(self):
        self.assertEqual(self.command("run", "--install").returncode, 2)

    def test_json_requires_plan(self):
        self.assertEqual(self.command("run", "--json", "--vm").returncode, 2)

    def test_local_requires_playground(self):
        self.assertEqual(self.command("run", "--local").returncode, 2)

    def test_help_for_each_entrypoint(self):
        for command in ["doctor", "run", "check", "test"]:
            with self.subTest(command=command):
                result = self.command(command, "--help")
                self.assertEqual(result.returncode, 0)
                self.assertIn("usage:", result.stdout)

    def test_offline_checks(self):
        result = self.command("check", "--offline")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_make_run_is_public_entrypoint(self):
        result = subprocess.run(["make", "--no-print-directory", "run", "ARGS=--plan --json"],
                                cwd=ROOT, capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout)["name"], "XOS")

    def test_make_iso_dispatches_to_the_emitter(self):
        result = subprocess.run(["make", "--dry-run", "iso"], cwd=ROOT, capture_output=True, text=True, timeout=5)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("--iso", result.stdout)


if __name__ == "__main__":
    unittest.main()
