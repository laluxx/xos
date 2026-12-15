"""Nix operations use locked inputs, argument arrays, and external state."""
import os
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from xos.backend import build_command, nix_command, state_dir, system_plan
from xos.config import ROOT


class BackendTests(unittest.TestCase):
    def setUp(self):
        self.environment = patch.dict(os.environ, {"XOS_BUILDER": "native"})
        self.environment.start()
        self.addCleanup(self.environment.stop)
    def test_nix_features_are_explicit(self):
        self.assertEqual(nix_command()[:3],
                         ["nix", "--extra-experimental-features", "nix-command flakes"])

    def test_build_targets_are_locked(self):
        for output in ["vm", "iso", "playground"]:
            with self.subTest(output=output):
                cmd = build_command(output, Path("/tmp/xos-state"))
                self.assertIn("--no-update-lock-file", cmd)
                self.assertIn(f"path:{ROOT}#{output}", cmd)
                self.assertNotIn("sudo", cmd)

    def test_arbitrary_build_target_rejected(self):
        with self.assertRaises(ValueError):
            build_command("../../evil", Path("/tmp/state"))

    def test_state_outside_source(self):
        self.assertFalse(state_dir().is_relative_to(ROOT))

    def test_state_obeys_xdg(self):
        with patch.dict(os.environ, {"XDG_STATE_HOME": "/tmp/xos-custom"}, clear=True):
            self.assertTrue(state_dir().is_relative_to("/tmp/xos-custom/xos"))

    def test_plan_is_declarative(self):
        plan = system_plan()
        self.assertEqual(plan["engine"], "nix")
        self.assertEqual(plan["host_changes"], [])
        self.assertEqual(set(plan["outputs"]), {"iso", "vm", "playground"})


if __name__ == "__main__":
    unittest.main()
