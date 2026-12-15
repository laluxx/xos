"""Private frontend capsule and shared-library ABI regression."""

from pathlib import Path
import re
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[3]
ATOM = ROOT / "src/testing/contracts/fixtures/embedding/branches/frontend-capsule/atom.embedding.19.frontend-capsule.hidden-pic"


class FrontendCapsuleTests(unittest.TestCase):
    def test_compiler_library_contains_frontend_without_exporting_it(self):
        subprocess.run(
            ["./make", "libmonad-compiler.a", "libmonad-compiler.so"],
            cwd=ROOT, check=True, text=True,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)

        archive = subprocess.run(
            ["ar", "t", "libmonad-compiler.a"], cwd=ROOT, check=True,
            text=True, stdout=subprocess.PIPE).stdout.splitlines()
        expected = {
            "features.o", "macro.o", "pmatch.o",
            "reader.o", "reader_diagnostic.o",
            "reader_syntax.o", "types.o",
            "wisp.o", "wisp_syntax_policy.o",
        }
        self.assertTrue(expected.issubset(set(archive)), archive)

        symbols = subprocess.run(
            ["nm", "-D", "--defined-only", "libmonad-compiler.so"],
            cwd=ROOT, check=True, text=True,
            stdout=subprocess.PIPE).stdout.splitlines()
        exported = [line.rsplit(maxsplit=1)[-1] for line in symbols if line.strip()]
        private = [name for name in exported if not name.startswith("monad_")]
        self.assertEqual(private, [], "private compiler ABI leaked: " + repr(private))

        # The installed shared surface is exactly the union of the public
        # headers' functions; internal transaction and native-build symbols
        # stay local so they can evolve without breaking the .so ABI.
        declared = set()
        for header in ("embed.h", "monad.h", "compiler.h", "qtt.h"):
            text = (ROOT / "src/embed/include/monad" / header).read_text()
            declared.update(re.findall(r"MONAD_API[^;]*?\b(monad_[a-z0-9_]+)\s*\(", text))
        leaked = [name for name in exported if name not in declared]
        self.assertEqual(leaked, [], "non-public compiler ABI exported: " + repr(leaked))

        self.assertTrue((ATOM / "contract.org").is_file())


if __name__ == "__main__":
    unittest.main()
