"""The language toolchain snapshot includes source, never local generated state."""
import tempfile
import unittest
from pathlib import Path

from xos.toolchain import source_file, tree_digest


class ToolchainTests(unittest.TestCase):
    def test_source_policy(self):
        for value in ["src/main.c", "core/Configuration.mon", "src/embed/include/api.h", "src/embed/embed.exports", "make", "CMakeLists.txt"]:
            self.assertTrue(source_file(Path(value)), value)
        for value in ["build/bin/monad", "src/embed/build/lib.a", ".git/config", "core/Foo.o", "src/.cache/data.json"]:
            self.assertFalse(source_file(Path(value)), value)

    def test_tree_digest_changes_with_content(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            file = path / "make"
            file.write_text("first")
            first = tree_digest(path)
            self.assertEqual(first, tree_digest(path))
            file.write_text("second")
            self.assertNotEqual(first, tree_digest(path))


if __name__ == "__main__":
    unittest.main()
