"""Real child processes prove log capture and failure propagation."""
import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

from xos.process import run_logged


class ProcessTests(unittest.TestCase):
    def test_success_is_logged(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "build.log"
            with contextlib.redirect_stdout(io.StringIO()) as output:
                result = run_logged([sys.executable, "-c", "print('real child')"], "TEST", path)
            self.assertEqual(result, 0)
            self.assertIn("real child", path.read_text())
            self.assertNotIn("\x1b", output.getvalue())

    def test_error_code_and_diagnostics_are_preserved(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "build.log"
            with contextlib.redirect_stdout(io.StringIO()) as output:
                result = run_logged([sys.executable, "-c", "print('diagnostic'); raise SystemExit(7)"], "TEST", path)
            self.assertEqual(result, 7)
            self.assertIn("diagnostic", output.getvalue())

    def test_existing_logs_are_never_truncated(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "build.log"
            path.write_text("earlier build")
            with contextlib.redirect_stdout(io.StringIO()):
                result = run_logged([sys.executable, "-c", "print('new build')"], "TEST", path)
            self.assertEqual(result, 0)
            self.assertEqual(path.read_text(), "earlier build")
            self.assertEqual(len(list(Path(directory).glob("*.log"))), 2)


if __name__ == "__main__":
    unittest.main()
