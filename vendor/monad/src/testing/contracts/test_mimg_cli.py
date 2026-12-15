"""Public CLI contracts for cooperative attachment to a live Monad REPL."""

import os
from pathlib import Path
import pty
import socket
import subprocess
import tempfile
import time
import unittest

from src.testing.monad_binary import resolve_monad_binary, resolve_runtime_archive


MONAD = resolve_monad_binary()
ROOT = Path(__file__).resolve().parents[3]
RUNTIME = resolve_runtime_archive(MONAD)


class MonadAttachCliContracts(unittest.TestCase):
    def test_connect_streams_compiled_program_stdout_indented_in_gray(self):
        with tempfile.TemporaryDirectory(prefix="monad-live-stdout-") as td:
            work = Path(td)
            runtime = work / "runtime"
            source = work / "Output.mon"
            output = work / "Output"
            source.write_text(
                'show "from-target"\nwhile True\n  ()\n', encoding="utf-8"
            )
            env = os.environ.copy()
            env["MONAD_RUNTIME_DIR"] = str(runtime)
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_RUNTIME_LIB"] = str(RUNTIME)
            compiled = subprocess.run(
                [str(MONAD), str(source), "-o", str(output)], env=env,
                text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                timeout=20,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            target = subprocess.Popen(
                [str(output)], env=env, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
            )
            try:
                record = runtime / f"{target.pid}.ctl"
                deadline = time.monotonic() + 8
                while not record.exists() and target.poll() is None:
                    if time.monotonic() >= deadline:
                        self.fail("target did not publish its endpoint")
                    time.sleep(0.02)
                attached = subprocess.run(
                    [str(MONAD), "connect", str(target.pid)], env=env,
                    input=":detach\n", text=True, stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT, timeout=10,
                )
                self.assertEqual(attached.returncode, 0, attached.stdout)
                self.assertIn(
                    "\x1b[90m  │ from-target\n\x1b[0m",
                    attached.stdout,
                )
            finally:
                target.terminate()
                target.wait(timeout=5)
                if target.stdout:
                    target.stdout.close()

    def test_idle_connect_exits_when_target_process_closes(self):
        with tempfile.TemporaryDirectory(prefix="monad-live-exit-") as td:
            runtime = Path(td) / "runtime"
            env = os.environ.copy()
            env["MONAD_RUNTIME_DIR"] = str(runtime)
            env["MONAD_NO_PROMPT"] = "1"
            target = subprocess.Popen(
                [str(MONAD), "repl"], env=env, stdin=subprocess.PIPE,
                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
            )
            connector = None
            master = None
            try:
                record = runtime / f"{target.pid}.ctl"
                deadline = time.monotonic() + 8
                while not record.exists() and target.poll() is None:
                    if time.monotonic() >= deadline:
                        self.fail("target did not publish its endpoint")
                    time.sleep(0.02)
                master, slave = pty.openpty()
                connector = subprocess.Popen(
                    [str(MONAD), "connect", str(target.pid)], env=env,
                    stdin=slave, stdout=slave, stderr=slave, close_fds=True,
                )
                os.close(slave)
                time.sleep(0.3)
                target.terminate()
                target.wait(timeout=5)
                connector.wait(timeout=5)
                chunks = []
                while True:
                    try:
                        chunk = os.read(master, 4096)
                    except OSError:
                        break
                    if not chunk: break
                    chunks.append(chunk)
                output = b"".join(chunks).decode(errors="replace")
                self.assertEqual(connector.returncode, 0, output)
                self.assertIn("warning[MON-02018]", output)
                self.assertIn("[-Wprocess-control]", output)
                self.assertIn("target process exited; detached", output)
            finally:
                if target.poll() is None:
                    target.terminate(); target.wait(timeout=3)
                if target.stdin: target.stdin.close()
                if connector is not None and connector.poll() is None:
                    connector.terminate(); connector.wait(timeout=3)
                if master is not None: os.close(master)

    def test_connect_help_advertises_pid_and_process_name(self):
        result = subprocess.run(
            [str(MONAD), "connect", "help"], text=True,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=5,
        )
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("monad connect <PID|ProcessName>", result.stdout)

    def test_attach_requires_a_numeric_positive_pid(self):
        for value in ("not-a-pid", "0", "-1", "+1", " 1", "1x"):
            with self.subTest(value=value):
                result = subprocess.run(
                    [str(MONAD), "repl", "--attach", value],
                    text=True,
                    input="",
                    stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT,
                    timeout=5,
                )
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("--attach requires a positive PID", result.stdout)

    def test_repl_can_pause_inspect_resume_and_detach_from_live_repl(self):
        with tempfile.TemporaryDirectory(prefix="monad-live-repl-") as td:
            runtime = Path(td) / "runtime"
            env = os.environ.copy()
            env["MONAD_RUNTIME_DIR"] = str(runtime)
            env["MONAD_NO_PROMPT"] = "1"
            target = subprocess.Popen(
                [str(MONAD), "repl"],
                env=env,
                text=True,
                stdin=subprocess.PIPE,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
            )
            try:
                record = runtime / f"{target.pid}.ctl"
                deadline = time.monotonic() + 8
                while not record.exists() and target.poll() is None:
                    if time.monotonic() >= deadline:
                        self.fail("live REPL did not publish its discovery record")
                    time.sleep(0.02)

                assert target.stdin and target.stdout
                target.stdin.write("liveAnswer = 42\nshow liveAnswer\n")
                target.stdin.flush()
                time.sleep(1)

                attached = subprocess.run(
                    [str(MONAD), "connect", str(target.pid)],
                    env=env,
                    input=("remoteAnswer = 41\n"
                           "show (remoteAnswer + 1)\n"
                           ":status\n:threads\n:bindings\n"
                           ":resume\n:pause\n:detach\n"),
                    text=True,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT,
                    timeout=10,
                )
                self.assertEqual(attached.returncode, 0, attached.stdout)
                self.assertIn(f"attached pid={target.pid}", attached.stdout)
                self.assertIn("state=paused", attached.stdout)
                self.assertIn("state=running", attached.stdout)
                self.assertRegex(attached.stdout, r"thread\s+1\s+paused")
                self.assertRegex(attached.stdout, r"binding\s+liveAnswer\s+var")
                self.assertRegex(attached.stdout, r"binding\s+remoteAnswer\s+var")
                self.assertRegex(attached.stdout, r"(?m)^42$")
                self.assertIn("detached", attached.stdout)
            finally:
                if target.stdin:
                    target.stdin.close()
                try:
                    target.wait(timeout=8)
                except subprocess.TimeoutExpired:
                    target.terminate()
                    target.wait(timeout=3)
                if target.stdout:
                    target.stdout.close()
            self.assertFalse(record.exists())
            self.assertFalse((runtime / f"{target.pid}.sock").exists())

    def test_readline_repl_reaches_attach_checkpoint_while_idle(self):
        with tempfile.TemporaryDirectory(prefix="monad-live-pty-") as td:
            runtime = Path(td) / "runtime"
            env = os.environ.copy()
            env["MONAD_RUNTIME_DIR"] = str(runtime)
            env["TERM"] = "xterm-256color"
            env.pop("MONAD_NO_PROMPT", None)
            master, slave = pty.openpty()
            target = subprocess.Popen(
                [str(MONAD), "repl"], env=env, stdin=slave, stdout=slave,
                stderr=slave, close_fds=True,
            )
            os.close(slave)
            record = runtime / f"{target.pid}.ctl"
            try:
                deadline = time.monotonic() + 8
                while not record.exists() and target.poll() is None:
                    if time.monotonic() >= deadline:
                        self.fail("readline REPL did not publish its endpoint")
                    time.sleep(0.02)
                attached = subprocess.run(
                    [str(MONAD), "repl", "--attach", str(target.pid)],
                    env=env, input=":threads\n:detach\n", text=True,
                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=10,
                )
                self.assertEqual(attached.returncode, 0, attached.stdout)
                self.assertRegex(attached.stdout, r"thread\s+1\s+paused")
            finally:
                try:
                    os.write(master, b"\x04")
                except OSError:
                    pass
                try:
                    target.wait(timeout=8)
                except subprocess.TimeoutExpired:
                    target.terminate(); target.wait(timeout=3)
                os.close(master)
            self.assertFalse(record.exists())

    def test_compiled_program_publishes_and_services_loop_safepoints(self):
        with tempfile.TemporaryDirectory(prefix="monad-live-program-") as td:
            work = Path(td)
            runtime = work / "runtime"
            source = work / "LiveLoop.mon"
            binary = work / "LiveLoop"
            source.write_text(
                "(module Main)\n"
                "(define i 0)\n"
                "(while (< i 200000000) (set! i (+ i 1)))\n",
                encoding="utf-8",
            )
            built = subprocess.run(
                [str(MONAD), str(source), "-o", str(binary)], text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30,
            )
            self.assertEqual(built.returncode, 0, built.stdout)
            env = os.environ.copy()
            env["MONAD_RUNTIME_DIR"] = str(runtime)
            target = subprocess.Popen([str(binary)], env=env)
            record = runtime / f"{target.pid}.ctl"
            try:
                deadline = time.monotonic() + 8
                while not record.exists() and target.poll() is None:
                    if time.monotonic() >= deadline:
                        self.fail("compiled program did not publish its endpoint")
                    time.sleep(0.01)
                self.assertIsNone(target.poll(), "compiled loop exited before attachment")
                attached = subprocess.run(
                    [str(MONAD), "connect", binary.name], env=env,
                    input=":status\n:threads\n:resume\n:detach\n", text=True,
                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=10,
                )
                self.assertEqual(attached.returncode, 0, attached.stdout)
                self.assertIn(f"attached pid={target.pid}", attached.stdout)
                self.assertIn("state=paused", attached.stdout)
                self.assertRegex(attached.stdout, r"thread\s+1\s+paused\s+program-main")
            finally:
                try:
                    target.wait(timeout=15)
                except subprocess.TimeoutExpired:
                    target.terminate(); target.wait(timeout=3)
            self.assertFalse(record.exists())

    def test_tcp_server_can_pause_while_blocked_in_accept(self):
        with tempfile.TemporaryDirectory(prefix="monad-live-tcp-") as td:
            work = Path(td)
            runtime = work / "runtime"
            source = work / "TcpServerAttach.mon"
            binary = work / "Chip8"
            with socket.socket() as reservation:
                reservation.bind(("127.0.0.1", 0))
                port = reservation.getsockname()[1]
            original = (Path(__file__).resolve().parents[3] / "how_to/TcpServer.mon").read_text()
            source.write_text(original.replace("39127", str(port)), encoding="utf-8")
            built = subprocess.run(
                [str(MONAD), str(source), "-o", str(binary)], text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30,
            )
            self.assertEqual(built.returncode, 0, built.stdout)
            env = os.environ.copy(); env["MONAD_RUNTIME_DIR"] = str(runtime)
            target = subprocess.Popen([str(binary)], env=env)
            record = runtime / f"{target.pid}.ctl"
            try:
                deadline = time.monotonic() + 8
                while not record.exists() and target.poll() is None:
                    if time.monotonic() >= deadline:
                        self.fail("TCP server did not publish its endpoint")
                    time.sleep(0.01)
                self.assertIsNone(target.poll(), built.stdout)
                attached = subprocess.run(
                    [str(MONAD), "connect", "CHIP-8"], env=env,
                    input=("\n+ 3 3\nx = 3\n+ x 4\n:bindings\n"
                           ":status\n:pause\n:threads\n"
                           ":resume\n:detach\n"), text=True,
                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=10,
                )
                self.assertEqual(attached.returncode, 0,
                                 f"{attached.stdout}\ntarget_returncode={target.poll()}")
                self.assertIn("state=paused", attached.stdout)
                self.assertRegex(attached.stdout, r"(?m)^6$")
                self.assertRegex(attached.stdout, r"(?m)^7$")
                self.assertRegex(attached.stdout, r"binding\s+x\s+var\s+Int")
                self.assertRegex(attached.stdout, r"thread\s+1\s+paused\s+program-main")
                reattached = subprocess.run(
                    [str(MONAD), "connect", "chip8"], env=env,
                    input="+ x 5\n:detach\n", text=True,
                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=10,
                )
                self.assertEqual(reattached.returncode, 0, reattached.stdout)
                self.assertRegex(reattached.stdout, r"(?m)^8$")
            finally:
                target.terminate()
                target.wait(timeout=5)


if __name__ == "__main__":
    unittest.main()
