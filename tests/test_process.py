"""Real child processes prove log capture and failure propagation."""
import contextlib
import io
import sys
import tempfile
import unittest
import os
import signal
import subprocess
import time
from pathlib import Path

from xos.process import run_logged


class ProcessTests(unittest.TestCase):
    def test_make_cancellation_reaps_owned_builder(self):
        from xos.config import ROOT
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            pidfile = root / "builder.pid"
            binary = root / "nix"
            binary.write_text(f"#!{sys.executable}\nimport os,time\nfrom pathlib import Path\nPath({str(pidfile)!r}).write_text(str(os.getpid())+':'+str(os.getppid()))\ntime.sleep(30)\n")
            binary.chmod(0o755)
            environment = dict(os.environ, PATH=str(root) + os.pathsep + os.environ["PATH"], XDG_STATE_HOME=str(root / "state"))
            make = subprocess.Popen(["make", "--no-print-directory", "iso", "ARGS=", "BUILDER=native", "PROFILE=pixel", "JOBS=1", "CORES=1", "NIX_JOBS=1", "VERBOSE=0"], cwd=ROOT, env=environment, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
            builder = None
            try:
                deadline = time.monotonic() + 5
                while not pidfile.exists() and time.monotonic() < deadline:
                    time.sleep(.02)
                self.assertTrue(pidfile.exists())
                builder, supervisor = map(int, pidfile.read_text().split(':'))
                os.kill(supervisor, signal.SIGTERM)
                make.wait(timeout=5)
                deadline = time.monotonic() + 2
                while Path(f"/proc/{builder}/stat").exists() and time.monotonic() < deadline:
                    if Path(f"/proc/{builder}/stat").read_text().split()[2] == "Z":
                        break
                    time.sleep(.02)
                self.assertFalse(Path(f"/proc/{builder}/stat").exists() and Path(f"/proc/{builder}/stat").read_text().split()[2] != "Z", "builder survived termination of its CLI supervisor")
            finally:
                if builder:
                    try: os.killpg(builder, signal.SIGKILL)
                    except ProcessLookupError: pass
                if make.poll() is None:
                    os.killpg(make.pid, signal.SIGKILL); make.wait()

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
