import os
import pty
import re
import select
import signal
import subprocess
import tempfile
import time
import unittest
import unicodedata

from src.testing.monad_binary import resolve_monad_binary


MONAD = resolve_monad_binary()
ANSI_RE = re.compile(rb"\x1b\[[0-9;?]*[ -/]*[@-~]")
REPL_STARTUP_BANNER = (
    "                            ████████████\n"
    "                            ██  ██       █▀▄▀▄ ▄▀▀▄ █▀▄\n"
    "                            ██  ██       █ █ █ ▀▄▄▀ █ █\n"
    "                            ▒▒  ██\n"
    "                                ██       v18.13.3\n"
    "\n"
    "      Tip: With default keybindings, Ctrl+D deletes the character under the\n"
    "      cursor instead of quitting your draft — see /hotkeys for your exit key\n"
    "\n"
).encode("utf-8")
TUI_STATUS_MARKER = " 1".encode("utf-8")
TUI_SPINNER_FRAMES = ("⠋", "⠙", "⠹", "⠸", "⠼", "⠴", "⠦", "⠧", "⠇", "⠏")
TUI_RGB_RE = re.compile(rb"(?:38|48);2;(\d+);(\d+);(\d+)")
TUI_THEME_RGB = {
    tuple(int(color[index:index + 2], 16) for index in (0, 2, 4))
    for color in (
        "9587DD",
        "615B75",
        "1A191E",
        "5E5C70",
        "1D1C21",
        "41B0F3",
        "709688",
        "CEA2CA",
        "F5C791",
        "65E6A7",
        "EF6787",
        "BEBEC4",
        "2A2931",
        "2B2638",
        "191A1B",
        "31303A",
        "6DD797",
        "30453D",
        "E84C58",
        "45282F",
        "E6E6E8",
        "3D3B46",
    )
}


def terminal_text(value: bytes) -> bytes:
    return (
        ANSI_RE.sub(b"", value)
        .replace(b"\x01", b"")
        .replace(b"\x02", b"")
        .replace(b"\r", b"")
    )


def terminal_screen(value: bytes, rows: int = 24, columns: int = 80) -> str:
    screen = [[" " for _ in range(columns)] for _ in range(rows)]
    row = 0
    column = 0
    offset = 0
    while offset < len(value):
        byte = value[offset]
        if byte == 0x1B:
            if offset + 1 < len(value) and value[offset + 1] == ord("["):
                end = offset + 2
                while end < len(value) and not 0x40 <= value[end] <= 0x7E:
                    end += 1
                if end >= len(value):
                    break
                parameters = value[offset + 2:end].decode("ascii", "ignore")
                final = chr(value[end])
                if final in {"H", "f"}:
                    parts = parameters.split(";")
                    target_row = int(parts[0]) if parts and parts[0].isdigit() else 1
                    target_column = (
                        int(parts[1])
                        if len(parts) > 1 and parts[1].isdigit()
                        else 1
                    )
                    row = min(rows - 1, max(0, target_row - 1))
                    column = min(columns - 1, max(0, target_column - 1))
                elif final == "J" and parameters in {"2", "3"}:
                    screen = [[" " for _ in range(columns)] for _ in range(rows)]
                elif final == "K" and 0 <= row < rows:
                    for cell in range(max(0, column), columns):
                        screen[row][cell] = " "
                offset = end + 1
                continue
            if offset + 1 < len(value) and value[offset + 1] == ord("]"):
                end = offset + 2
                while end < len(value):
                    if value[end] == 0x07:
                        end += 1
                        break
                    if value[end:end + 2] == b"\x1b\\":
                        end += 2
                        break
                    end += 1
                offset = end
                continue
            offset += 2
            continue
        if byte == 0x0D:
            column = 0
            offset += 1
            continue
        if byte == 0x0A:
            row += 1
            if row >= rows:
                screen.pop(0)
                screen.append([" " for _ in range(columns)])
                row = rows - 1
            offset += 1
            continue
        if byte < 0x20 or byte == 0x7F:
            offset += 1
            continue
        if byte < 0x80:
            character = chr(byte)
            consumed = 1
        else:
            consumed = (
                2 if byte < 0xE0 else 3 if byte < 0xF0 else 4
            )
            character = value[offset:offset + consumed].decode("utf-8", "replace")
        if unicodedata.combining(character):
            if 0 <= row < rows and 0 < column <= columns:
                screen[row][column - 1] += character
            offset += consumed
            continue
        width = 2 if unicodedata.east_asian_width(character) in {"W", "F"} else 1
        if row >= 0 and row < rows and column >= 0 and column < columns:
            screen[row][column] = character
            if width == 2 and column + 1 < columns:
                screen[row][column + 1] = ""
        column += width
        offset += consumed
    return "\n".join("".join(line) for line in screen)


class PtyRepl:
    def __init__(self, mode="readline", extra_env=None):
        self.home = tempfile.TemporaryDirectory(prefix="monadc-repl-pty-")
        self.pid, self.fd = pty.fork()
        if self.pid == 0:
            env = os.environ.copy()
            env["HOME"] = self.home.name
            env["TERM"] = "xterm-256color"
            env["MONAD_TUI_NERD_ICONS"] = "1"
            if extra_env:
                env.update(extra_env)
            env.pop("MONAD_NO_PROMPT", None)
            command = [str(MONAD), "repl" if mode != "tui" else "tui"]
            if mode == "readline":
                command.append("--readline")
            os.execve(str(MONAD), command, env)
        self.output = b""

    def send(self, value: bytes):
        os.write(self.fd, value)

    def read_until(self, pattern: bytes, timeout: float = 20.0) -> bytes:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            clean = terminal_text(self.output[-65536:])
            if pattern in clean:
                return clean
            readable, _, _ = select.select([self.fd], [], [], 0.1)
            if readable:
                try:
                    chunk = os.read(self.fd, 65536)
                except OSError:
                    break
                if not chunk:
                    break
                self.output += chunk
        self.close()
        preview = terminal_text(self.output[-4096:])
        found_earlier = pattern in terminal_text(self.output)
        raise AssertionError(
            f"timed out waiting for {pattern!r}; found earlier={found_earlier}; "
            f"output tail={preview!r}"
        )

    def read_screen_until(self, pattern: bytes, timeout: float = 20.0) -> bytes:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            screen = terminal_screen(self.output).encode("utf-8")
            if pattern in screen:
                return screen
            readable, _, _ = select.select([self.fd], [], [], 0.1)
            if readable:
                try:
                    chunk = os.read(self.fd, 65536)
                except OSError:
                    break
                if not chunk:
                    break
                self.output += chunk
        self.close()
        preview = terminal_screen(self.output).encode("utf-8")[-4096:]
        raise AssertionError(
            f"timed out waiting for screen text {pattern!r}; "
            f"screen tail={preview!r}"
        )

    def read_screen_until_idle(self, timeout: float = 20.0) -> bytes:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            screen = terminal_screen(self.output)
            status = screen.rsplit("\n", 1)[-1]
            if not any(frame in status for frame in TUI_SPINNER_FRAMES):
                return screen.encode("utf-8")
            readable, _, _ = select.select([self.fd], [], [], 0.1)
            if readable:
                try:
                    chunk = os.read(self.fd, 65536)
                except OSError:
                    break
                if not chunk:
                    break
                self.output += chunk
        self.close()
        preview = terminal_screen(self.output).encode("utf-8")[-4096:]
        raise AssertionError(
            f"timed out waiting for an idle TUI; screen tail={preview!r}"
        )

    def wait(self, timeout: float = 10.0) -> int:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            pid, status = os.waitpid(self.pid, os.WNOHANG)
            if pid == self.pid:
                self.pid = 0
                return os.waitstatus_to_exitcode(status)
            time.sleep(0.05)
        self.close()
        raise AssertionError("REPL did not exit after terminal EOF")

    def close(self):
        if self.pid:
            try:
                os.kill(self.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            try:
                os.waitpid(self.pid, 0)
            except ChildProcessError:
                pass
            self.pid = 0
        try:
            os.close(self.fd)
        except OSError:
            pass
        self.home.cleanup()


class ReplPtyTests(unittest.TestCase):
    def setUp(self):
        self.repl = PtyRepl()

    def tearDown(self):
        self.repl.close()

    def test_readline_starts_without_the_advanced_dashboard(self):
        output = self.repl.read_until("Monad λ ".encode())
        self.assertNotIn(REPL_STARTUP_BANNER, output)

    def test_readline_tui_command_switches_to_tui_and_back(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b":tui\n")
        self.repl.read_until(TUI_STATUS_MARKER)
        self.repl.read_screen_until_idle()
        self.repl.send(b"\x1b[<0;80;24M")
        self.repl.read_until(b"Switch to Readline")
        self.repl.output = b""
        self.repl.send(b"\x1b[<0;45;22M")
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"id 314\n")
        output = self.repl.read_until(b"\n314\n")
        self.assertNotIn(b"error:", output.lower())
        self.repl.read_until("Monad λ ".encode())
        self.repl.send(b"\x04")
        self.assertEqual(self.repl.wait(), 0)
        self.repl.pid = 0

    def test_pasted_glyph_definition_is_one_multiline_form(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send('''define numsign :: Num a => a -> String
  n ├─ < 0 -> "negative"
    ╰─╮
      ├─ = 0 -> "zero"
      ╰───▶ "positive"
'''.encode())
        definition = self.repl.read_until("Monad λ ".encode())
        self.assertNotIn(b"expected one complete form", definition)
        self.repl.output = b""
        self.repl.send(b"numsign 0\n")
        result = self.repl.read_until(b'\n"zero"\n')
        self.assertNotIn(b"error:", result.lower())

    def test_readline_prompt_and_core_function_match_the_user_experience(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"id 3\n")
        output = self.repl.read_until(b"\n3\n")
        self.assertNotIn(b"error:", output.lower())

    def test_indented_multiline_wisp_runs_after_blank_line(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"show\n")
        self.repl.send(b"  id 42\n")
        self.repl.send(b"\n")
        output = self.repl.read_until(b"\n42\n")
        self.assertNotIn(b"error:", output.lower())

    def test_typed_definition_continuation_runs_and_history_recalls(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        # Continuation clauses are deliberately sent at column zero.  The
        # interactive editor must insert their two-space Wisp indentation.
        self.repl.send(b"define last :: [a] -> a?\n")
        self.repl.send(b"[] -> nil\n")
        self.repl.send(b"[x] -> x\n")
        self.repl.send(b"[_|xs] -> last xs\n")
        # C-p/C-n stay inside the multiline buffer instead of selecting
        # history until the cursor crosses its first/last logical line.
        self.repl.send(b"\x10\x0e")
        self.repl.send(b"\n")
        definition_output = self.repl.read_until("Monad λ ".encode())
        self.assertNotIn(b"expected one complete form", definition_output)
        self.repl.output = b""
        self.repl.send(b"last [1 2 3]\n")
        output = self.repl.read_until(b"\n3\n")
        self.assertNotIn(b"error:", output.lower())

        # M-p bypasses line navigation and recalls the complete prior form.
        self.repl.output = b""
        self.repl.send(b"\x1bp\n")
        recalled = self.repl.read_until(b"\n3\n")
        self.assertNotIn(b"error:", recalled.lower())

    def test_integer_pattern_redefinitions_work_in_interactive_session(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"define is? :: Int -> Int\n")
        self.repl.send(b"1 -> 420\n")
        self.repl.send(b"2 -> 69\n")
        self.repl.send(b"\n")
        definition = self.repl.read_until("Monad λ ".encode())
        self.assertNotIn(b"error:", definition.lower())

        self.repl.output = b""
        self.repl.send(b"is? 1\n")
        first = self.repl.read_until(b"\n420\n")
        self.assertNotIn(b"undefined function", first.lower())

        self.repl.output = b""
        self.repl.send(b"define is? :: Int -> Int\n")
        self.repl.send(b"0 + 1 -> 421\n")
        self.repl.send(b"2 -> 69\n")
        self.repl.send(b"\n")
        definition = self.repl.read_until("Monad λ ".encode())
        self.assertNotIn(b"error:", definition.lower())

        self.repl.output = b""
        self.repl.send(b"is? 1\n")
        second = self.repl.read_until(b"\n421\n")
        self.assertNotIn(b"undefined function", second.lower())

        self.repl.output = b""
        self.repl.send(b"define is? :: Int -> Int\n")
        self.repl.send(b"(1 + 1) -> 422\n")
        self.repl.send(b"1 -> 421\n")
        self.repl.send(b"\n")
        definition = self.repl.read_until("Monad λ ".encode())
        self.assertNotIn(b"error:", definition.lower())

        self.repl.output = b""
        self.repl.send(b"is? 2\n")
        third = self.repl.read_until(b"\n422\n")
        self.assertNotIn(b"runtime crash", third.lower())
        self.assertNotIn(b"undefined function", third.lower())

        self.repl.output = b""
        self.repl.send(b"is? 1\n")
        fourth = self.repl.read_until(b"\n421\n")
        self.assertNotIn(b"runtime crash", fourth.lower())
        self.assertNotIn(b"undefined function", fourth.lower())

    def test_where_continuation_indents_two_columns_deeper(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"define doubled :: Int -> Int\n")
        self.repl.send(b"n -> helper n\n")
        self.repl.send(b"where\n")
        self.repl.send(b"helper x -> x * 2\n")
        self.repl.send(b"\n")
        output = self.repl.read_until("Monad λ ".encode())
        self.assertIn(b"\n          where", output)
        self.assertIn(b"\n            helper", output)

    def test_backspace_deletes_an_empty_electric_pair(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"(")
        self.repl.send(b"\x7f")
        self.repl.send(b"id 7\n")
        output = self.repl.read_until(b"\n7\n")
        self.assertNotIn(b"error:", output.lower())

    def test_ctrl_meta_p_moves_to_the_previous_balanced_expression(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"(id 1) (id 2)")
        self.repl.send(b"\x1b\x10")  # C-M-p / backward-sexp
        self.repl.send(b"\x0b\n")    # kill through end, submit first form
        output = self.repl.read_until(b"\n1\n")
        self.assertNotIn(b"error:", output.lower())

    def test_ctrl_meta_n_moves_past_the_next_balanced_expression(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"(id 1) (id 2)")
        self.repl.send(b"\x01\x1b\x0e")  # C-a, C-M-n / forward-sexp
        self.repl.send(b"\x0b\n")         # kill second form, submit first
        output = self.repl.read_until(b"\n1\n")
        self.assertNotIn(b"error:", output.lower())

    def test_ctrl_meta_pair_motion_does_not_walk_atoms(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"x (id 1)")
        self.repl.send(b"\x01\x1b\x0eX\x0c")
        time.sleep(0.1)
        self.repl.send(b"\x03")
        forward = self.repl.read_until("Monad λ ".encode())
        self.assertIn(b"Xx (id 1)", forward)

        self.repl.output = b""
        self.repl.send(b"(id 1) x")
        self.repl.send(b"\x1b\x10X\x0c")
        time.sleep(0.1)
        self.repl.send(b"\x03")
        backward = self.repl.read_until("Monad λ ".encode())
        self.assertIn(b"(id 1) xX", backward)

    def test_ctrl_meta_k_kills_a_sexp_for_ctrl_y(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"(id 1) (id 2)")
        self.repl.send(b"\x01\x1b\x0b\x1be\n")  # kill, M-e, submit remainder
        first = self.repl.read_until(b"\n2\n")
        self.assertNotIn(b"error:", first.lower())
        self.repl.output = b""
        self.repl.send(b"\x19\n")           # C-y restores killed (id 1)
        yanked = self.repl.read_until(b"\n1\n")
        self.assertNotIn(b"error:", yanked.lower())

    def test_ctrl_p_removes_display_offset_when_crossing_to_first_line(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"define abcdefghij :: Int -> Int\n")
        self.repl.send(b"\x10X\x0c")  # edit and redraw the complete buffer
        time.sleep(0.1)
        self.repl.send(b"\x03")
        output = self.repl.read_until("Monad λ ".encode())
        self.assertIn(b"deXfine", output)

    def test_ctrl_n_adds_display_offset_when_crossing_from_first_line(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"define abcdefghij :: Int -> Int\n")
        self.repl.send(b"id 7")
        self.repl.send(b"\x1ba\x06\x06\x0eX\x0c")  # M-a, first col 2, C-n
        time.sleep(0.1)
        self.repl.send(b"\x03")
        output = self.repl.read_until("Monad λ ".encode())
        self.assertIn(b"Xid 7", output)

    def test_backspace_edits_semantic_indent_then_crosses_display_padding(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"define last :: [a] -> a?\n[] -> nil")
        self.repl.send(b"\x01\x7f\x0c")
        time.sleep(0.1)
        self.repl.send(b"\x7f\x0c")
        time.sleep(0.1)
        self.repl.send(b"\x7f\x0c")
        time.sleep(0.1)
        self.repl.send(b"\x03")
        output = self.repl.read_until("Monad λ ".encode())
        self.assertIn(b"\n         [] -> nil", output)
        self.assertIn(b"\n        [] -> nil", output)
        self.assertIn(b"a?[] -> nil", output)

    def test_ctrl_b_crosses_display_padding_without_entering_it(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"define last :: [a] -> a?\n[] -> nil")
        self.repl.send(b"\x01\x02\x02\x02X\x0c")
        time.sleep(0.1)
        self.repl.send(b"\x03")
        output = self.repl.read_until("Monad λ ".encode())
        self.assertIn(b"define last :: [a] -> a?X\n          [] -> nil", output)

    def test_return_splits_at_point_and_indents_the_moved_suffix(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        header = b"define last :: [a] -> a?"
        self.repl.send(header + b"[] -> nil")
        self.repl.send(b"\x01" + b"\x06" * len(header) + b"\n\x0c")
        time.sleep(0.1)
        self.repl.send(b"\x03")
        output = self.repl.read_until("Monad λ ".encode())
        self.assertIn(header + b"\n          [] -> nil", output)

    def test_ctrl_a_moves_to_first_nonspace_of_current_line(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"define abcdefghij :: Int -> Int\nid 7")
        self.repl.send(b"\x01X\x0c")
        time.sleep(0.1)
        self.repl.send(b"\x03")
        output = self.repl.read_until("Monad λ ".encode())
        self.assertIn(b"\n          Xid 7", output)

    def test_ctrl_e_moves_to_end_of_current_line(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"define abcdefghij :: Int -> Int\nid 7")
        self.repl.send(b"\x10\x05X\x0c")
        time.sleep(0.1)
        self.repl.send(b"\x03")
        output = self.repl.read_until("Monad λ ".encode())
        self.assertIn(b"IntX\n", output)

    def test_meta_a_and_meta_e_span_the_complete_input(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"define abcdefghij :: Int -> Int\nid 7")
        self.repl.send(b"\x1baX\x1beY\x0c")
        time.sleep(0.1)
        self.repl.send(b"\x03")
        output = self.repl.read_until("Monad λ ".encode())
        self.assertIn(b"Xdefine abcdefghij :: Int -> Int", output)
        self.assertIn(b"id 7Y", output)

    def test_ctrl_o_inserts_a_literal_newline_without_submitting(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"define abcdefghij :: Int -> Int\nid 7")
        self.repl.send(b"\x01\x06\x06\x0fX\x0c")
        time.sleep(0.1)
        self.repl.send(b"\x03")
        output = self.repl.read_until("Monad λ ".encode())
        self.assertIn(b"idX\n         7", output)

    def test_ctrl_c_cancels_partial_form_and_next_expression_runs(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"show\n")
        self.repl.send(b"\x03")
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"id 7\n")
        output = self.repl.read_until(b"\n7\n")
        self.assertNotIn(b"requires at least", output)

    def test_ctrl_c_stops_an_unbounded_readline_stream(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"show {1..}\n")
        self.repl.read_until(b"1 2 3")
        self.repl.send(b"\x03")
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"id 3\n")
        output = self.repl.read_until(b"\n3\n")
        self.assertNotIn(b"error:", output.lower())

    def test_ctrl_d_exits_cleanly(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.send(b"\x04")
        self.assertEqual(self.repl.wait(), 0)
        self.repl.pid = 0

    def test_quoted_list_is_complete_after_balanced_expression(self):
        self.repl.read_until("Monad λ ".encode())
        self.repl.output = b""
        self.repl.send(b"'(1 2 3 4)\n")
        output = self.repl.read_until(b"\n(1 2 3 4)\n")
        self.assertNotIn(b"error:", output.lower())


class ReplTuiPtyTests(unittest.TestCase):
    def setUp(self):
        self.repl = PtyRepl(mode="tui")

    def tearDown(self):
        self.repl.close()

    def test_dashboard_and_status_line_render_on_startup(self):
        output = self.repl.read_until(TUI_STATUS_MARKER)
        screen = self.repl.read_screen_until_idle()
        self.assertTrue(
            output.startswith(REPL_STARTUP_BANNER),
            f"startup dashboard does not match: {output!r}",
        )
        self.assertIn(b"Monad", output)
        self.assertNotIn(b"GPT-6 Luna", output)
        status = screen.rsplit(b"\n", 1)[-1]
        self.assertFalse(
            any(frame.encode() in status for frame in TUI_SPINNER_FRAMES),
            "activity spinner remained visible after worker initialization",
        )

    def test_command_palette_filters_executes_and_moves_status_line(self):
        self.repl.read_until(TUI_STATUS_MARKER)
        self.repl.read_screen_until_idle()
        self.repl.send(b"\x1bx")
        screen = self.repl.read_screen_until(b"M-x ")
        lines = screen.splitlines()
        self.assertIn(b"Open REPL settings", screen)
        self.assertIn(b"Monad", lines[-2])
        self.assertTrue(lines[-1].startswith(b"M-x "))

        self.repl.send(b"font tgl")
        screen = self.repl.read_screen_until(b"M-x font tgl")
        self.assertIn(b"Toggle Nerd Font icons", screen)
        self.assertIn(b"M-x font tgl", screen)
        self.assertNotIn(b"Toggle project status", screen)
        self.repl.send(b"\r")

        screen = self.repl.read_screen_until("⚙ 1".encode("utf-8"))
        lines = screen.splitlines()
        self.assertIn(b"Monad", lines[-1])
        self.assertNotIn(b"M-x font tgl", screen)

    def test_palette_orderless_matches_and_emacs_navigation_selects(self):
        self.repl.read_until(TUI_STATUS_MARKER)
        self.repl.read_screen_until_idle()
        self.repl.send(b"\x1bx")
        self.repl.read_screen_until(b"M-x ")
        self.repl.send(b"split")
        self.repl.read_screen_until(b"M-x split")
        screen = self.repl.read_screen_until("› Split window below".encode())
        self.assertIn("Split window right".encode(), screen)

        self.repl.send(b"\x0e")
        self.repl.read_screen_until("› Split window right".encode())
        self.repl.send(b"\x10")
        self.repl.read_screen_until("› Split window below".encode())
        self.repl.send(b"\x03n")
        self.repl.read_screen_until("› Split window right".encode())
        self.repl.send(b"\x03p")
        self.repl.read_screen_until("› Split window below".encode())
        self.repl.send(b"\r")
        screen = self.repl.read_screen_until(b"W1/2")
        self.assertIn("─".encode("utf-8"), screen)

    def test_emacs_window_splits_switching_and_deletion(self):
        self.repl.read_until(TUI_STATUS_MARKER)
        self.repl.read_screen_until_idle()
        self.repl.send(b"\x18" + b"2")
        screen = self.repl.read_screen_until(b"W1/2")
        self.assertIn("─".encode("utf-8"), screen)

        self.repl.send(b"\x18o")
        self.repl.read_screen_until(b"W2/2")
        self.repl.send(b"\x18" + b"3")
        screen = self.repl.read_screen_until(b"W2/3")
        self.assertIn("│".encode("utf-8"), screen)

        self.repl.send(b"\x18^")
        self.repl.send(b"\x18+")
        self.repl.send(b"\x180")
        self.repl.read_screen_until(b"W2/2")
        self.repl.send(b"\x181")
        self.repl.send(b"\x180")
        screen = self.repl.read_screen_until(b"cannot delete the only window")
        self.assertNotIn(b"W2/2", screen)
        self.assertNotIn("│".encode("utf-8"), screen)
        self.assertNotIn("─".encode("utf-8"), screen)

    def test_monad_keymap_global_set_updates_tui_bindings(self):
        self.repl.read_until(TUI_STATUS_MARKER)
        self.repl.read_screen_until_idle()
        self.repl.output = b""
        self.repl.send(
            b'keymap-global-set "C-z" "@palette-open"\nid 987654321\n'
        )
        self.repl.read_until(b"987_654_321")
        self.repl.output = b""
        self.repl.send(b"show {1..}\n")
        self.repl.read_until("⠋".encode("utf-8"))
        self.repl.send(b"\x1a")
        self.repl.read_screen_until(b"M-x ")
        self.repl.send(b"split")
        screen = self.repl.read_screen_until(b"M-x split")
        self.assertIn(b"Split window below", screen)
        self.assertIn(b"Split window right", screen)
        self.repl.send(b"\x03g\x03")

    def test_palette_keeps_live_status_above_prompt_while_streaming(self):
        self.repl.read_until(TUI_STATUS_MARKER)
        self.repl.output = b""
        self.repl.send(b"show {1..}\n")
        self.repl.read_until("⠋".encode("utf-8"))
        self.repl.send(b"\x1bx")
        screen = self.repl.read_screen_until(b"M-x ")
        status_line = screen.splitlines()[-2]
        self.assertIn(b"Monad", status_line)
        self.assertTrue(
            any(frame.encode("utf-8") in status_line for frame in TUI_SPINNER_FRAMES),
            f"spinner is not visible on the raised status line: {status_line!r}",
        )

        seen_frames = {
            frame.encode("utf-8")
            for frame in TUI_SPINNER_FRAMES
            if frame.encode("utf-8") in terminal_text(self.repl.output)
        }
        next_frame = next(
            frame.encode("utf-8")
            for frame in TUI_SPINNER_FRAMES
            if frame.encode("utf-8") not in seen_frames
        )
        self.repl.read_until(next_frame, timeout=5.0)
        self.repl.send(b"\x03")
        self.repl.send(b"\x04")
        self.assertEqual(self.repl.wait(), 0)
        self.repl.pid = 0

    def test_tui_rgb_output_uses_only_supplied_theme_colors(self):
        self.repl.read_until(TUI_STATUS_MARKER)
        self.repl.send(b"\x1b[<0;80;24M")
        self.repl.read_until(b"REPL settings")

        colors = {
            tuple(int(component) for component in match)
            for match in TUI_RGB_RE.findall(self.repl.output)
        }
        self.assertTrue(colors, "TUI emitted no 24-bit theme colors")
        self.assertTrue(
            colors <= TUI_THEME_RGB,
            f"TUI emitted colors outside the supplied theme: "
            f"{sorted(colors - TUI_THEME_RGB)}",
        )
        self.assertIn((26, 25, 30), colors)
        self.assertIn((149, 135, 221), colors)

    def test_expression_result_roundtrips_in_tui(self):
        self.repl.read_until(TUI_STATUS_MARKER)
        self.repl.output = b""
        self.repl.send(b"id (700 + 9)\n")
        output = self.repl.read_until(b"709")
        self.assertNotIn(b"error:", output.lower())

    def test_tui_input_draft_redraws_before_submission(self):
        self.repl.read_until(TUI_STATUS_MARKER)
        self.repl.output = b""
        self.repl.send(b"draft_probe")
        screen = self.repl.read_screen_until(b"draft_probe")
        self.assertIn(b"draft_probe", screen)
        self.repl.send(b"\x03")
        self.repl.send(b"\x04")
        self.assertEqual(self.repl.wait(), 0)
        self.repl.pid = 0

    def test_plain_repl_selects_tui_by_default(self):
        default_repl = PtyRepl(mode="repl")
        try:
            output = default_repl.read_until(TUI_STATUS_MARKER)
            self.assertTrue(output.startswith(REPL_STARTUP_BANNER))
            default_repl.send(b"\x04")
            self.assertEqual(default_repl.wait(), 0)
            default_repl.pid = 0
        finally:
            default_repl.close()

    def test_explicit_tui_requires_an_interactive_terminal(self):
        result = subprocess.run(
            [str(MONAD), "tui"],
            env={**os.environ, "TERM": "xterm-256color"},
            input="",
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            check=False,
            timeout=10,
        )
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("requires an interactive ANSI terminal", result.stdout)

    def test_settings_popup_opens_and_mouse_click_changes_setting(self):
        self.repl.read_until(TUI_STATUS_MARKER)
        self.repl.send(b"\x1b[<0;80;24M")
        menu = self.repl.read_until(b"[x] Activity spinner")
        self.assertIn(b"[x] Activity spinner", menu)
        self.assertIn(b"REPL settings", menu)

        self.repl.send(b"\x1b[<0;45;17M")
        menu = self.repl.read_screen_until(b"[ ] Activity spinner")
        self.assertIn(b"REPL settings", menu)
        self.repl.send(b"\x04")
        self.assertEqual(self.repl.wait(), 0)
        self.repl.pid = 0

    def test_settings_menu_switches_to_legacy_readline(self):
        self.repl.read_until(TUI_STATUS_MARKER)
        self.repl.send(b"\x1b[<0;80;24M")
        self.repl.read_until(b"Switch to Readline")
        self.repl.output = b""
        self.repl.send(b"\x1b[<0;45;22M")
        self.repl.read_until("Monad λ ".encode())
        self.repl.send(b"\x04")
        self.assertEqual(self.repl.wait(), 0)
        self.repl.pid = 0

    def test_tui_renders_string_evaluation_results(self):
        self.repl.read_until(TUI_STATUS_MARKER)
        self.repl.send(b'id "TUI_STRING_RESULT_420243"\n')
        output = self.repl.read_until(b'"TUI_STRING_RESULT_420243"')
        self.assertNotIn(b"error:", output.lower())
        self.repl.send(b"\x04")
        self.assertEqual(self.repl.wait(), 0)
        self.repl.pid = 0

    def test_input_queues_while_an_unbounded_stream_runs(self):
        self.repl.read_until(TUI_STATUS_MARKER)
        self.repl.output = b""
        self.repl.send(b"id (700 + 9)\n")
        self.repl.read_until(b"709")
        self.repl.output = b""
        self.repl.send(b"show {1..}\n")
        self.repl.read_until("⠋".encode())
        self.repl.send(b"id (987654320 + 1)\n")
        output = self.repl.read_until(b"queued 1")
        self.assertTrue(
            any(spinner.encode() in output for spinner in
                ("⠋", "⠙", "⠹", "⠸", "⠼", "⠴", "⠦", "⠧")),
            "loading spinner was not visible during stream generation",
        )
        self.repl.send(b"\x03")
        screen = self.repl.read_screen_until(b"987_654_321")
        self.assertNotIn(b"error:", screen.lower())

    def test_nerd_icon_setting_toggles_to_ascii_status_icon(self):
        self.repl.read_until(TUI_STATUS_MARKER)
        self.repl.send(b"\x1b[<0;80;24M")
        self.repl.read_until(b"[x] Nerd Font icons")
        self.repl.send(b"\x1b[<0;45;20M")
        menu = self.repl.read_screen_until(b"[ ] Nerd Font icons")
        self.assertIn(b"REPL settings", menu)
        screen = self.repl.read_screen_until("⚙ 1".encode("utf-8"))
        self.assertNotIn(TUI_STATUS_MARKER, screen)

    def test_environment_can_disable_nerd_font_icons(self):
        plain_repl = PtyRepl(mode="tui", extra_env={"MONAD_TUI_NERD_ICONS": "0"})
        try:
            output = plain_repl.read_until("⚙ 1".encode("utf-8"))
            self.assertIn(b"Monad", output)
            self.assertNotIn(TUI_STATUS_MARKER, output)
        finally:
            plain_repl.close()


if __name__ == "__main__":
    unittest.main()
