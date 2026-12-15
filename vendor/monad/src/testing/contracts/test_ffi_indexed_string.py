"""Indexed String collection values cross the C FFI as real C strings."""

import os
import subprocess
import tempfile
import unittest
from pathlib import Path

from src.testing.monad_binary import resolve_monad_binary, resolve_runtime_archive


ROOT = Path(__file__).resolve().parents[3]
MONAD = resolve_monad_binary()
RUNTIME = resolve_runtime_archive(MONAD)


class FfiIndexedStringContracts(unittest.TestCase):
    def test_indexed_string_is_unboxed_for_const_char_pointer(self):
        with tempfile.TemporaryDirectory(prefix="monadc-ffi-indexed-string-") as td:
            work = Path(td)
            source = work / "IndexedString.mon"
            output = work / "IndexedString"
            source.write_text(
                'include <string.h>\n\n'
                'define names :: [String]\n'
                '  \'("first" "second" "third")\n\n'
                'i = 1\n'
                'show (strlen names[i])\n',
                encoding="utf-8",
            )
            env = os.environ.copy()
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_RUNTIME_LIB"] = str(RUNTIME)
            compiled = subprocess.run(
                [str(MONAD), str(source), "-o", str(output)],
                cwd=work, env=env, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout[-4000:])
            ran = subprocess.run(
                [str(output)], cwd=work, env=env, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                timeout=5, check=False,
            )
            self.assertEqual(ran.returncode, 0, ran.stdout)
            self.assertEqual(ran.stdout, "6\n")


if __name__ == "__main__":
    unittest.main()
