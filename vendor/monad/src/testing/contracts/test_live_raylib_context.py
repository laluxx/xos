"""A connected executable publishes its real module and FFI context."""

import os
import pty
import select
import shutil
import subprocess
import tempfile
import time
import unittest
from pathlib import Path

from src.testing.monad_binary import resolve_monad_binary, resolve_runtime_archive


ROOT = Path(__file__).resolve().parents[3]
MONAD = resolve_monad_binary()
RUNTIME = resolve_runtime_archive(MONAD)


class LiveRaylibContextContracts(unittest.TestCase):
    def test_connected_evaluator_publishes_new_typed_define_form(self):
        """The live manifest must expose `define name :: Type value` globals."""
        if not shutil.which("pkg-config"):
            self.skipTest("pkg-config unavailable")
        if subprocess.run(
            ["pkg-config", "--exists", "raylib"], check=False
        ).returncode:
            self.skipTest("raylib development package unavailable")
        if not os.environ.get("DISPLAY"):
            self.skipTest("a display is required for the real Raylib example")

        with tempfile.TemporaryDirectory(prefix="monadc-live-typed-global-") as td:
            work = Path(td)
            source = work / "TypedGlobal.mon"
            output = work / "TypedGlobal"
            runtime_dir = work / "runtime"
            runtime_dir.mkdir()
            runtime_dir.chmod(0o700)
            source.write_text(
                "include <raylib.h>\n\n"
                "define background :: Color (Color 18 20 26 255)\n\n"
                        "define restart-game :: IO ()\n"
                        "  ()\n"
                "define move-snake :: IO ()\n"
                "  ()\n\n"
                "InitWindow 128 128 \"typed live\"\n"
                "until (WindowShouldClose)\n"
                "  BeginDrawing\n"
                "    ClearBackground (Color 18 20 26 255)\n"
                "  EndDrawing\n"
                "CloseWindow\n",
                encoding="utf-8",
            )
            env = os.environ.copy()
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_RUNTIME_LIB"] = str(RUNTIME)
            env["MONAD_RUNTIME_DIR"] = str(runtime_dir)

            compiled = subprocess.run(
                [str(MONAD), str(source), "-o", str(output)],
                cwd=ROOT, env=env, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout[-5000:])

            program = subprocess.Popen(
                [str(output)], cwd=ROOT, env=env,
                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
            )
            connector = None
            try:
                record = runtime_dir / f"{program.pid}.ctl"
                for _ in range(100):
                    if record.exists():
                        break
                    if program.poll() is not None:
                        self.fail("typed global program exited before live state")
                    time.sleep(0.02)
                self.assertTrue(record.exists(), "live control record was not published")

                attached = subprocess.run(
                    [str(MONAD), "connect", str(program.pid)],
                    cwd=ROOT, env=env,
                    input=(
                        ":bindings\n"
                        ":type background\n"
                        "restart-game()\n"
                        "move-snake\n"
                        "background <- (Color 230 41 55 255)\n"
                        ":type background\n"
                        ":detach\n"
                    ),
                    text=True, stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT, timeout=20, check=False,
                )
                self.assertEqual(attached.returncode, 0, attached.stdout)
                self.assertIn("binding background var Color", attached.stdout)
                self.assertIn("binding restart-game function", attached.stdout)
                self.assertIn("binding move-snake function", attached.stdout)
                self.assertGreaterEqual(
                    attached.stdout.count("background :: Color"), 2,
                    attached.stdout,
                )
                self.assertNotIn("evaluation failed", attached.stdout)
                self.assertNotIn("unbound variable: background", attached.stdout)
            finally:
                if program.poll() is None:
                    program.terminate()
                    program.wait(timeout=5)

    def test_connect_lazily_reloads_only_changed_saved_declarations(self):
        """A live connection observes saved declarations without replaying code."""
        if not shutil.which("pkg-config"):
            self.skipTest("pkg-config unavailable")
        if subprocess.run(
            ["pkg-config", "--exists", "raylib"], check=False
        ).returncode:
            self.skipTest("raylib development package unavailable")
        if not os.environ.get("DISPLAY"):
            self.skipTest("a display is required for the real Raylib example")

        with tempfile.TemporaryDirectory(prefix="monadc-live-reload-") as td:
            work = Path(td)
            source = work / "Reload.mon"
            output = work / "Reload"
            runtime_dir = work / "runtime"
            runtime_dir.mkdir()
            runtime_dir.chmod(0o700)
            source.write_text(
                "include <raylib.h>\n\n"
                "define watched :: Int 1\n"
                "define untouched :: Int 7\n\n"
                "define head-color :: Color (Color 18 20 26 255)\n"
                "define read-red :: IO Int\n"
                "  head-color.r\n\n"
                "InitWindow 128 128 \"live reload\"\n"
                "until (WindowShouldClose)\n"
                "  BeginDrawing\n"
                "    ClearBackground (Color 18 20 26 255)\n"
                "  EndDrawing\n"
                "CloseWindow\n",
                encoding="utf-8",
            )
            env = os.environ.copy()
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_RUNTIME_LIB"] = str(RUNTIME)
            env["MONAD_RUNTIME_DIR"] = str(runtime_dir)
            compiled = subprocess.run(
                [str(MONAD), str(source), "-o", str(output)],
                cwd=ROOT, env=env, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout[-5000:])

            program = subprocess.Popen(
                [str(output)], cwd=ROOT, env=env,
                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
            )
            try:
                record = runtime_dir / f"{program.pid}.ctl"
                for _ in range(100):
                    if record.exists():
                        break
                    if program.poll() is not None:
                        self.fail("reload program exited before live state")
                    time.sleep(0.02)
                self.assertTrue(record.exists(), "live control record was not published")

                connector = subprocess.Popen(
                    [str(MONAD), "connect", str(program.pid)],
                    cwd=ROOT, env=env, stdin=subprocess.PIPE,
                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                    text=True,
                )
                connector_output = []
                deadline = time.monotonic() + 15
                while time.monotonic() < deadline:
                    ready, _, _ = select.select([connector.stdout], [], [], 0.1)
                    if not ready:
                        continue
                    line = connector.stdout.readline()
                    if not line:
                        break
                    connector_output.append(line)
                    if "state=paused" in line:
                        break
                self.assertTrue(
                    any("state=paused" in line for line in connector_output),
                    "connect did not finish its baseline: " + "".join(connector_output),
                )
                source.write_text(
                    source.read_text(encoding="utf-8").replace(
                        "define watched :: Int 1", "define watched :: Int 2"
                    ).replace(
                        "define head-color :: Color (Color 18 20 26 255)",
                        "define head-color :: Color (Color 230 41 55 255)",
                    ) + "\n"
                    "define saved-function :: IO ()\n"
                    "  show \"loaded\"\n",
                    encoding="utf-8",
                )
                time.sleep(0.3)
                connector.stdin.write("read-red\nwatched\n:detach\n")
                connector.stdin.close()
                reloaded_output = "".join(connector_output) + connector.stdout.read()
                connector.wait(timeout=20)
                self.assertEqual(connector.returncode, 0, reloaded_output)
                self.assertIn("[live reload]", reloaded_output)
                self.assertIn("\x1b[36m[live reload]\x1b[0m", reloaded_output)
                self.assertIn("\x1b[32m3 changed\x1b[0m", reloaded_output)
                self.assertIn("\x1b[90m6 unchanged\x1b[0m", reloaded_output)
                self.assertIn("3 changed", reloaded_output)
                self.assertIn("6 unchanged", reloaded_output)
                self.assertIn("(Color [r 230]", reloaded_output)
                self.assertIn("2\ndetached", reloaded_output)
                self.assertIn("loaded", reloaded_output)
                self.assertNotIn("evaluation failed", reloaded_output)
            finally:
                if connector is not None and connector.poll() is None:
                    connector.terminate()
                    connector.wait(timeout=5)
                if connector is not None and connector.stdout is not None:
                    connector.stdout.close()
                if program.poll() is None:
                    program.terminate()
                    program.wait(timeout=5)

    def test_optimized_release_path_omits_live_manifest_and_archive(self):
        with tempfile.TemporaryDirectory(prefix="monadc-live-release-") as td:
            work = Path(td)
            source = work / "Release.mon"
            output = work / "Release"
            source.write_text('show "release"\n', encoding="utf-8")
            env = os.environ.copy()
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_RUNTIME_LIB"] = str(RUNTIME)
            compiled = subprocess.run(
                [str(MONAD), "-O", str(source), "-o", str(output)],
                cwd=ROOT, env=env, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout[-4000:])
            symbols = subprocess.run(
                ["nm", str(output)], text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, check=False,
            ).stdout
            self.assertNotIn("__monad_live_", symbols)
            ran = subprocess.run(
                [str(output)], text=True, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, timeout=5, check=False,
            )
            self.assertEqual(ran.returncode, 0, ran.stdout)
            self.assertIn("release", ran.stdout)

    def test_connected_raylib_program_exposes_and_mutates_its_color(self):
        if not shutil.which("pkg-config"):
            self.skipTest("pkg-config unavailable")
        if subprocess.run(
            ["pkg-config", "--exists", "raylib"], check=False
        ).returncode:
            self.skipTest("raylib development package unavailable")
        if not os.environ.get("DISPLAY"):
            self.skipTest("a display is required for the real Raylib example")

        source = ROOT / "how_to/RaylibSpeedrun.mon"
        with tempfile.TemporaryDirectory(prefix="monadc-live-raylib-") as td:
            work = Path(td)
            output = work / "RaylibSpeedrun"
            runtime_dir = work / "runtime"
            runtime_dir.mkdir()
            runtime_dir.chmod(0o700)
            env = os.environ.copy()
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_RUNTIME_LIB"] = str(RUNTIME)
            env["MONAD_RUNTIME_DIR"] = str(runtime_dir)

            compiled = subprocess.run(
                [str(MONAD), str(source), "-o", str(output)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout[-4000:])

            program = subprocess.Popen(
                [str(output)], cwd=ROOT / "how_to", env=env,
                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
            )
            try:
                record = runtime_dir / f"{program.pid}.ctl"
                for _ in range(100):
                    if record.exists():
                        break
                    if program.poll() is not None:
                        self.fail("RaylibSpeedrun exited before publishing live state")
                    time.sleep(0.02)
                self.assertTrue(record.exists(), "live control record was not published")

                attached = subprocess.run(
                    [str(MONAD), "connect", str(program.pid)],
                    cwd=ROOT,
                    env=env,
                    input=(
                        ":bindings\n"
                        "*context*\n"
                        "bg <- (Color 230 41 55 255)\n"
                        "bg\n"
                        ":resume\n"
                        ":type bg\n"
                        "bg <- (Color 0 0 0 255)\n"
                        "*context*\n"
                        ":status\n"
                        ":detach\n"
                    ),
                    text=True,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT,
                    timeout=20,
                    check=False,
                )
                self.assertEqual(attached.returncode, 0, attached.stdout)
                self.assertIn("bg", attached.stdout)
                self.assertIn("bg : Color", attached.stdout)
                self.assertIn("bg :: Color", attached.stdout)
                self.assertIn("binding InitWindow function", attached.stdout)
                # Connected completion is populated by this same binding
                # snapshot.  Exercise local, FFI, constructor/type, and
                # prelude/builtin names so a truncated partial environment
                # cannot masquerade as complete tab completion.
                self.assertIn("binding bg var Color", attached.stdout)
                self.assertIn("binding WindowShouldClose function", attached.stdout)
                self.assertIn("binding Color type", attached.stdout)
                self.assertIn("binding show", attached.stdout)
                self.assertNotIn("bindings truncated", attached.stdout)
                self.assertGreaterEqual(attached.stdout.count("state=running"), 2)
                self.assertNotIn("expected one complete form", attached.stdout)
                self.assertNotIn("does not yet publish", attached.stdout)
                self.assertNotIn("undefined symbol", attached.stdout)
                self.assertNotIn("evaluation failed", attached.stdout)

                # Exercise Readline itself, not merely the backing inspection
                # command: both a late Raylib FFI name and a module global must
                # expand from partial input in the connected terminal.
                master, slave = pty.openpty()
                connector = subprocess.Popen(
                    [str(MONAD), "connect", str(program.pid)], cwd=ROOT,
                    env=env, stdin=slave, stdout=slave, stderr=slave,
                    close_fds=True,
                )
                os.close(slave)
                try:
                    time.sleep(0.3)
                    os.write(
                        master,
                        b":type ClearBack\t\n:type bg\t\n:detach\n",
                    )
                    connector.wait(timeout=10)
                    chunks = []
                    while True:
                        try:
                            chunk = os.read(master, 4096)
                        except OSError:
                            break
                        if not chunk:
                            break
                        chunks.append(chunk)
                    terminal = b"".join(chunks).decode(errors="replace")
                    self.assertEqual(connector.returncode, 0, terminal)
                    self.assertIn(":type ClearBackground", terminal)
                    self.assertIn(":type bg", terminal)
                    self.assertNotIn("bindings truncated", terminal)
                finally:
                    if connector.poll() is None:
                        connector.terminate()
                        connector.wait(timeout=3)
                    os.close(master)
            finally:
                if program.poll() is None:
                    program.terminate()
                    program.wait(timeout=5)


if __name__ == "__main__":
    unittest.main()
