"""Core owns convenient console IO without hiding effects or failures."""

from pathlib import Path
import errno
import os
import pty
import select
import subprocess
import tempfile
import unittest

from src.testing.monad_binary import resolve_monad_binary
ROOT = Path(__file__).resolve().parents[3]


class CoreIOConsoleTests(unittest.TestCase):
    def test_unit_value_can_be_passed_to_a_unit_domain(self):
        program = r'''
module UnitValueProbe []
define accept-unit :: () -> Int
  _ -> 7
show (accept-unit ())
'''
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            source = work / "UnitValueProbe.mon"
            executable = work / "UnitValueProbe"
            source.write_text(program)
            environment = os.environ.copy()
            environment["MONAD_CORE"] = str(ROOT / "core")
            environment["HOME"] = str(work / "home")
            (work / "home").mkdir()
            compiled = subprocess.run(
                [str(resolve_monad_binary()), str(source), "-o", str(executable)],
                cwd=work, env=environment, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            ran = subprocess.run(
                [str(executable)], cwd=work, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.assertEqual(ran.returncode, 0, ran.stdout)
            self.assertEqual(ran.stdout, "7\n")

    def test_console_api_uses_compact_io_arrows_and_structured_results(self):
        source = (ROOT / "core" / "IO" / "Console.mon").read_text()
        for declaration in (
            "define read-stdin-byte :: () -io-> Either IOError Int",
            "define write-stdout :: String -io-> Either IOError Int",
            "define write-stderr :: String -io-> Either IOError Int",
            "define write-line :: String -io-> Either IOError Int",
            "define write-error-line :: String -io-> Either IOError Int",
        ):
            self.assertIn(declaration, source)
        self.assertNotIn("where e has io", source)
        self.assertIn("_ -> read-byte-result stdin", source)

    def test_console_stdout_stderr_lines_and_stdin_execute(self):
        program = r'''
import IO
import IO.Console
import Data.Either
module ConsoleProbe []
show (fromRight (write-line "out") (0 - 1))
show (fromRight (write-error-line "err") (0 - 1))
show (fromRight (read-stdin-byte ()) (0 - 1))
'''
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            source = work / "ConsoleProbe.mon"
            executable = work / "ConsoleProbe"
            source.write_text(program)
            environment = os.environ.copy()
            environment["MONAD_CORE"] = str(ROOT / "core")
            cache_home = work / "home"
            cache_home.mkdir()
            environment["HOME"] = str(cache_home)
            compiled = subprocess.run(
                [str(resolve_monad_binary()), str(source), "-o", str(executable)],
                cwd=work, env=environment, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            ran = subprocess.run(
                [str(executable)], cwd=work, input="Z", text=True,
                stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            self.assertEqual(ran.stdout, "out\n4\n4\n90\n")
            self.assertEqual(ran.stderr, "err\n")

    def test_prompted_line_reads_preserve_bytes_blank_lines_and_final_eof(self):
        program = r'''
import IO.Console
import Data.Either
import IO
module PromptedLineProbe []
define result-bytes :: Either IOError [Int] -> [Int]
  [Right bytes] -> bytes
  [Left _] -> []
show (result-bytes (read-prompted-stdin-result "P1>"))
show (result-bytes (read-prompted-stdin-result "P2>"))
show (result-bytes (read-prompted-stdin-result "P3>"))
show (left? (read-prompted-stdin-result "P4>"))
show (left? (read-prompted-line-fd-result 99999 stdout "P5>"))
'''
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            source = work / "PromptedLineProbe.mon"
            executable = work / "PromptedLineProbe"
            source.write_text(program)
            environment = os.environ.copy()
            environment["MONAD_CORE"] = str(ROOT / "core")
            cache_home = work / "home"
            cache_home.mkdir()
            environment["HOME"] = str(cache_home)
            compiled = subprocess.run(
                [str(resolve_monad_binary()), str(source), "-o", str(executable)],
                cwd=work, env=environment, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.assertEqual(compiled.returncode, 0, compiled.stdout)
            ran = subprocess.run(
                [str(executable)], cwd=work, input="  first \n\nlast",
                text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            self.assertEqual(
                ran.stdout,
                "P1>(32 32 102 105 114 115 116 32)\n"
                "P2>()\n"
                "P3>(108 97 115 116)\n"
                "P4>True\n"
                "P5>True\n",
            )
            self.assertEqual(ran.stderr, "")

    def test_prompted_line_reads_from_a_terminal_input_descriptor(self):
        program = r'''
import IO.Console
import Data.Either
module PromptedTerminalProbe []
define result-bytes :: Either IOError [Int] -> [Int]
  [Right bytes] -> bytes
  [Left _] -> []
show (result-bytes (read-prompted-stdin-result "TTY>"))
'''
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            source = work / "PromptedTerminalProbe.mon"
            executable = work / "PromptedTerminalProbe"
            source.write_text(program)
            environment = os.environ.copy()
            environment["MONAD_CORE"] = str(ROOT / "core")
            cache_home = work / "home"
            cache_home.mkdir()
            environment["HOME"] = str(cache_home)
            compiled = subprocess.run(
                [str(resolve_monad_binary()), str(source), "-o", str(executable)],
                cwd=work, env=environment, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.assertEqual(compiled.returncode, 0, compiled.stdout)

            parent_home = os.environ.get("HOME")
            pid, master = pty.fork()
            if pid == 0:
                os.environ.update(environment)
                if parent_home:
                    os.environ["HOME"] = parent_home
                os.chdir(work)
                os.execv(str(executable), [str(executable)])
            child_reaped = False
            try:
                output = bytearray()
                expected = b"(32 116 101 114 109 32)\r\n"
                while b"TTY>" not in output:
                    readable, _, _ = select.select([master], [], [], 10)
                    self.assertTrue(readable, "prompt was not written to stdout")
                    output.extend(os.read(master, 4096))
                os.write(master, b" term \n")
                while expected not in output:
                    readable, _, _ = select.select([master], [], [], 10)
                    self.assertTrue(readable, "line result was not written")
                    try:
                        output.extend(os.read(master, 4096))
                    except OSError as error:
                        if error.errno != errno.EIO:
                            raise
                        break
                _, status = os.waitpid(pid, 0)
                child_reaped = True
                self.assertTrue(os.WIFEXITED(status), bytes(output))
                self.assertEqual(os.WEXITSTATUS(status), 0, bytes(output))
                self.assertEqual(
                    bytes(output),
                    b"TTY> term \r\n(32 116 101 114 109 32)\r\n",
                )
            finally:
                if not child_reaped:
                    try:
                        os.kill(pid, 9)
                    except ProcessLookupError:
                        pass
                    os.waitpid(pid, 0)
                os.close(master)


if __name__ == "__main__":
    unittest.main()
