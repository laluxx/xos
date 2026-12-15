"""Configuration generation can coexist with immutable builds; cleanup cannot."""
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from xos.runtime import workspace_guard


class RuntimeTests(unittest.TestCase):
    def test_public_clean_requests_cleanup_exclusion(self):
        from xos.cli import main
        with patch("xos.runtime.workspace_guard") as guard, patch("xos.cli.dispatch", return_value=0):
            self.assertEqual(main(["clean"]), 0)
        guard.assert_called_once_with(cleanup=True)

    def test_writer_can_coexist_with_a_snapshot_reader(self):
        with tempfile.TemporaryDirectory() as directory:
            state = Path(directory) / "workspace"
            with patch("xos.runtime.state_dir", return_value=state):
                with workspace_guard():
                    with workspace_guard(exclusive=True):
                        pass

    def test_cleanup_refuses_an_active_reader(self):
        with tempfile.TemporaryDirectory() as directory:
            state = Path(directory) / "workspace"
            with patch("xos.runtime.state_dir", return_value=state):
                with workspace_guard():
                    with self.assertRaises(ValueError):
                        with workspace_guard(cleanup=True):
                            pass

    def test_mutations_are_serialized(self):
        with tempfile.TemporaryDirectory() as directory:
            state = Path(directory) / "workspace"
            with patch("xos.runtime.state_dir", return_value=state):
                with workspace_guard(exclusive=True):
                    with self.assertRaises(ValueError):
                        with workspace_guard(exclusive=True):
                            pass
