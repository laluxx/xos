"""Diskless ISO failures retain a real framebuffer through a private QMP socket."""
import json
import socket
import tempfile
import threading
import os
import signal
import subprocess
import sys
import time
import unittest
from pathlib import Path
from unittest.mock import patch

from xos.iso_boot import qemu_command


class IsoDiagnosticsTests(unittest.TestCase):
    def test_termination_reaps_the_owned_guest(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "pid"
            # Force the publication window that exposed the hosted Python 3.11
            # race: existence alone does not mean the PID record is complete.
            child_code = f"import os,time; from pathlib import Path; p=Path({str(path)!r}); p.touch(); time.sleep(.2); p.write_text(str(os.getpid())+'\\n'); time.sleep(60)"
            wrapper = f"from xos.iso_boot import probe_command; probe_command([{sys.executable!r}, '-c', {child_code!r}], 60)"
            process = subprocess.Popen([sys.executable, "-B", "-c", wrapper], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
            child = None
            try:
                deadline = time.monotonic() + 5
                while time.monotonic() < deadline:
                    try: record = path.read_text()
                    except FileNotFoundError: record = ""
                    if record.endswith("\n") and record[:-1].isdecimal():
                        child = int(record[:-1])
                        break
                    time.sleep(.02)
                self.assertIsNotNone(child, "guest did not publish a complete PID record")
                process.terminate()
                process.wait(timeout=5)
                deadline = time.monotonic() + 2
                while Path(f"/proc/{child}/stat").exists() and time.monotonic() < deadline:
                    if Path(f"/proc/{child}/stat").read_text().split()[2] == "Z":
                        break
                    time.sleep(.02)
                self.assertFalse(Path(f"/proc/{child}/stat").exists() and Path(f"/proc/{child}/stat").read_text().split()[2] != "Z", "guest survived termination of its supervisor")
            finally:
                if child:
                    try: os.kill(child, signal.SIGKILL)
                    except ProcessLookupError: pass
                if process.poll() is None:
                    # Even a failed readiness assertion must let the supervisor
                    # reap its guest before falling back to a forced kill.
                    process.terminate()
                    try: process.wait(timeout=5)
                    except subprocess.TimeoutExpired: process.kill(); process.wait()

    def test_monitor_is_a_private_socket_and_keeps_diskless_policy(self):
        with patch("xos.iso_boot.shutil.which", return_value="qemu"):
            command = qemu_command("image.iso", monitor="/tmp/private/qmp.sock")
        self.assertIn("unix:/tmp/private/qmp.sock,server=on,wait=off", command)
        self.assertNotIn("-drive", command)
        self.assertEqual(command[command.index("-nic") + 1], "none")

    def test_qmp_framebuffer_capture(self):
        from xos.iso_boot import capture_screen
        with tempfile.TemporaryDirectory(prefix="xos-qmp-") as temporary:
            root = Path(temporary)
            commands = []
            with socket.socket(socket.AF_UNIX) as listener:
                listener.bind(str(root / "qmp"))
                listener.listen(1)
                def peer():
                    with listener.accept()[0] as client:
                        stream = client.makefile("rwb")
                        stream.write(b'{"QMP":{}}\n'); stream.flush()
                        for _ in range(2):
                            command = json.loads(stream.readline())
                            commands.append(command["execute"])
                            if command["execute"] == "screendump":
                                Path(command["arguments"]["filename"]).write_bytes(b"framebuffer")
                            stream.write(b'{"return":{}}\n'); stream.flush()
                thread = threading.Thread(target=peer, daemon=True)
                thread.start()
                self.assertTrue(capture_screen(root / "qmp", root / "screen.png"))
                thread.join(timeout=3)
            self.assertEqual(commands, ["qmp_capabilities", "screendump"])
            self.assertEqual((root / "screen.png").read_bytes(), b"framebuffer")
