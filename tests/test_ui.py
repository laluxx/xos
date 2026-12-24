"""Pixel animation is deterministic; non-terminal output stays readable."""
import io
import unittest
from unittest.mock import patch

from xos.ui import LOGO, animation_frames, capabilities, dashboard, terminal_session


class Terminal(io.StringIO):
    def isatty(self):
        return True


class UITests(unittest.TestCase):
    def test_logo_is_rectangular(self):
        self.assertEqual(len({len(row) for row in LOGO}), 1)

    def test_animation_reveals_every_pixel(self):
        frames = list(animation_frames())
        self.assertEqual(frames[-1], tuple(LOGO))
        self.assertGreater(len(frames), 2)
        previous = 0
        for frame in frames:
            pixels = sum(row.count("#") for row in frame)
            self.assertGreaterEqual(pixels, previous)
            previous = pixels

    def test_animation_is_deterministic(self):
        self.assertEqual(list(animation_frames()), list(animation_frames()))

    def test_non_tty_disables_escape_sequences(self):
        self.assertFalse(capabilities(io.StringIO(), {"TERM": "xterm-256color"}).color)

    def test_no_color_even_if_empty(self):
        self.assertFalse(capabilities(Terminal(), {"TERM": "xterm", "NO_COLOR": ""}).color)

    def test_dumb_terminal_disables_animation(self):
        caps = capabilities(Terminal(), {"TERM": "dumb"})
        self.assertFalse(caps.animation)
        self.assertFalse(caps.color)

    def test_reduced_motion_preserves_color(self):
        caps = capabilities(Terminal(), {"TERM": "xterm", "XOS_NO_ANIMATION": "1"})
        self.assertTrue(caps.color)
        self.assertFalse(caps.animation)

    def test_emacs_compilation_gets_color_but_never_cursor_movement(self):
        env = {"TERM": "xterm-256color", "INSIDE_EMACS": "32.0.50,compile"}
        caps = capabilities(Terminal(), env)
        self.assertTrue(caps.color)
        self.assertFalse(caps.animation)
        self.assertTrue(capabilities(Terminal(), env | {"TERM": "dumb"}).color)
        self.assertTrue(capabilities(Terminal(), {"TERM": "xterm", "INSIDE_EMACS": "vterm"}).animation)
        with patch.dict("os.environ", env):
            stream = Terminal()
            with terminal_session(stream):
                pass
            self.assertEqual(stream.getvalue(), "")

    def test_logo_uses_solid_shapes_even_without_color(self):
        output = dashboard(width=80, color=False)
        self.assertTrue(set("█▀▄") & set(output))
        self.assertNotIn("##", output)

    def test_make_in_compilation_mode_reports_and_never_waits_for_input(self):
        import os
        import pty
        import select
        import subprocess
        from xos.config import ROOT
        leader, follower = pty.openpty()
        env = dict(os.environ, TERM="xterm-256color", INSIDE_EMACS="32.0.50,compile")
        for inherited in ("NO_COLOR", "ARGS", "MAKEFLAGS", "MFLAGS", "MAKEOVERRIDES", "MAKELEVEL"):
            env.pop(inherited, None)
        child = subprocess.Popen(["make", "--no-print-directory"], cwd=ROOT, env=env,
                                 stdin=follower, stdout=follower, stderr=follower, start_new_session=True)
        os.close(follower)
        output = b""
        try:
            while True:
                if not select.select([leader], [], [], 20)[0]:
                    self.fail("make waits for input in compilation mode")
                try: data = os.read(leader, 65536)
                except OSError: break
                if not data: break
                output += data
            child.wait(timeout=60)
        finally:
            if child.poll() is None: child.kill(); child.wait()
            os.close(leader)
        text = output.decode()
        self.assertEqual(text.count("YOUR SYSTEM. EVERY PIXEL."), 1)
        self.assertNotIn("xos > ", text)
        self.assertNotIn("\x1b[H", text)
        self.assertNotIn("\x1b[?25l", text)
        for command in ("make iso", "make doctor", "make test"):
            self.assertIn(command, text)

    def test_plain_dashboard(self):
        output = dashboard(width=80, color=False)
        self.assertIn("XOS", output)
        self.assertIn("make doctor", output)
        self.assertNotIn("\x1b", output)

    def test_small_widths_never_overflow(self):
        for width in [12, 20, 32, 40, 60, 80, 120]:
            with self.subTest(width=width):
                self.assertTrue(all(len(line) <= width for line in
                                    dashboard(width=width, color=False).splitlines()))

    def test_cursor_restored_after_exception(self):
        stream = Terminal()
        with self.assertRaises(RuntimeError):
            with terminal_session(stream):
                raise RuntimeError("interrupted")
        self.assertTrue(stream.getvalue().endswith("\x1b[0m\x1b[?25h"))

    def test_non_tty_session_has_no_ansi(self):
        stream = io.StringIO()
        with terminal_session(stream):
            pass
        self.assertEqual(stream.getvalue(), "")


if __name__ == "__main__":
    unittest.main()
