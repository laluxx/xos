"""The playground must never reuse the user's home, runtime socket or session bus."""
import os
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from xos.wayland import Desktop, isolated_environment, missing_tools, png_size, prepare_config


class WaylandTests(unittest.TestCase):
    def test_isolated_paths_and_bus(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            original = {"HOME": "/home/real", "XDG_RUNTIME_DIR": "/run/user/1000",
                        "HYPRLAND_INSTANCE_SIGNATURE": "host", "WAYLAND_DISPLAY": "wayland-1",
                        "DISPLAY": ":0", "DBUS_SESSION_BUS_ADDRESS": "host-bus"}
            with patch.dict(os.environ, original):
                env = isolated_environment(path)
            for variable in ["HOME", "XDG_CONFIG_HOME", "XDG_STATE_HOME", "XDG_CACHE_HOME", "XDG_RUNTIME_DIR"]:
                self.assertTrue(Path(env[variable]).is_relative_to(path))
            self.assertNotIn("HYPRLAND_INSTANCE_SIGNATURE", env)
            self.assertNotIn("WAYLAND_DISPLAY", env)
            self.assertNotIn("DISPLAY", env)
            self.assertIn(str(path), env["DBUS_SESSION_BUS_ADDRESS"])

    def test_runtime_directory_is_private(self):
        with tempfile.TemporaryDirectory() as directory:
            env = isolated_environment(Path(directory))
            self.assertEqual(Path(env["XDG_RUNTIME_DIR"]).stat().st_mode & 0o777, 0o700)

    def test_missing_tools_are_explicit(self):
        with patch("xos.wayland.shutil.which", return_value=None):
            self.assertIn("weston", missing_tools())
            self.assertIn("Hyprland", missing_tools())

    def test_configuration_renders_without_host_paths(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            prepare_config(path)
            for file in path.rglob("*"):
                if file.is_file():
                    text = file.read_text()
                    self.assertNotIn("/home/l/", text)
                    self.assertNotIn("@accent", text)

    def test_invalid_screenshot_rejected(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "bad.png"
            path.write_bytes(b"not a png")
            with self.assertRaises(ValueError):
                png_size(path)

    def test_deep_artifact_path_does_not_make_long_unix_sockets(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / ("a" * 80) / "artifacts"
            with Desktop(path) as desktop:
                runtime = Path(desktop.env["XDG_RUNTIME_DIR"])
                self.assertLess(len(str(runtime)), 30)
                self.assertFalse(runtime.is_relative_to(path))
            self.assertFalse(runtime.exists())

    def test_isolated_session_disables_host_systemd_environment_updates(self):
        with tempfile.TemporaryDirectory() as directory:
            env = isolated_environment(Path(directory))
            self.assertEqual(env["HYPRLAND_NO_SD_VARS"], "1")
            self.assertEqual(env["DBUS_SYSTEM_BUS_ADDRESS"], "unix:path=/nonexistent/xos-system-bus")


if __name__ == "__main__":
    unittest.main()
