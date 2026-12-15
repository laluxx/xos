import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
MONAD = ROOT / "build" / "bin" / "monad"


class HowToTestExampleTests(unittest.TestCase):
    def test_compact_bang_is_boolean_not_without_changing_not_equal(self):
        source = """\
thing = True
if !thing then show 1 else show 2
if thing != False then show 3 else show 4
"""
        with tempfile.TemporaryDirectory() as directory:
            source_path = Path(directory) / "BangNot.mon"
            source_path.write_text(source)
            executable = Path(directory) / "BangNot"
            compiled = subprocess.run(
                [str(MONAD), str(source_path), "-q", "-o", str(executable)],
                cwd=ROOT,
                text=True,
                capture_output=True,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stderr)
            ran = subprocess.run([str(executable)], text=True, capture_output=True)
            self.assertEqual(ran.returncode, 0, ran.stderr)
            self.assertEqual(ran.stdout, "2\n3\n")

    def test_c_style_if_without_else_is_a_conditional_action(self):
        source = """\
thing = True
if !thing show "compact"
if (!thing) show "grouped"
thing = False
if !thing show "ran compact"
if (!thing) show "ran grouped"
if §thing show "ran unicode"
"""
        with tempfile.TemporaryDirectory() as directory:
            source_path = Path(directory) / "CStyleIf.mon"
            source_path.write_text(source)
            executable = Path(directory) / "CStyleIf"
            compiled = subprocess.run(
                [str(MONAD), str(source_path), "-q", "-o", str(executable)],
                cwd=ROOT,
                text=True,
                capture_output=True,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stderr)
            ran = subprocess.run([str(executable)], text=True, capture_output=True)
            self.assertEqual(ran.returncode, 0, ran.stderr)
            self.assertEqual(
                ran.stdout, "ran compact\nran grouped\nran unicode\n"
            )

    def test_complete_requested_program_runs_without_rewriting(self):
        source = """\
show map (+ 3) [1 2 3]

last :: [a]    -> a?
        []     -> nil
        [x]    -> x
        [_|xs] -> last xs

for 10
 show (last "ciao") ++ "llare"

thing = True

if !thing show "ciao"
if (!thing) show "ciao"
"""
        with tempfile.TemporaryDirectory() as directory:
            source_path = Path(directory) / "Requested.mon"
            source_path.write_text(source)
            executable = Path(directory) / "Requested"
            compiled = subprocess.run(
                [str(MONAD), str(source_path), "-q", "-o", str(executable)],
                cwd=ROOT,
                text=True,
                capture_output=True,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stderr)
            ran = subprocess.run([str(executable)], text=True, capture_output=True)
            self.assertEqual(ran.returncode, 0, ran.stderr)
            self.assertEqual(
                ran.stdout,
                "[4 5 6]\n" + ("ollare\n" * 10),
            )

    def test_map_and_optional_char_append_render_values(self):
        source = """\
show map (+ 3) [1 2 3]

last :: [a] -> a?
        [] -> nil
        [x] -> x
        [_|xs] -> last xs

show (last "ciao") ++ "llare"
"""
        with tempfile.TemporaryDirectory() as directory:
            source_path = Path(directory) / "Test.mon"
            source_path.write_text(source)
            executable = Path(directory) / "Test"
            compiled = subprocess.run(
                [str(MONAD), str(source_path), "-q", "-o", str(executable)],
                cwd=ROOT,
                text=True,
                capture_output=True,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stderr)
            ran = subprocess.run(
                [str(executable)], text=True, capture_output=True
            )
            self.assertEqual(ran.returncode, 0, ran.stderr)
            self.assertEqual(ran.stdout, "[4 5 6]\nollare\n")


if __name__ == "__main__":
    unittest.main()
