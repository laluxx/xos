"""Contracts for optional human-readable Monad interface headers."""

import os
import subprocess
import tempfile
import unittest
from pathlib import Path

from src.testing.monad_binary import resolve_monad_binary


ROOT = Path(__file__).resolve().parents[3]
MONAD = resolve_monad_binary()


class HeaderCommandContracts(unittest.TestCase):
    def test_help_advertises_header_generation(self):
        result = subprocess.run(
            [str(MONAD), "help"], text=True,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False,
        )
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("header", result.stdout)
        self.assertIn("<file.mon|directory>", result.stdout)

    def test_file_and_recursive_directory_emit_mh_interfaces(self):
        with tempfile.TemporaryDirectory(prefix="monadc-header-") as td:
            tree = Path(td) / "api"
            nested = tree / "nested"
            nested.mkdir(parents=True)
            first = tree / "Numbers.mon"
            second = nested / "Names.mon"
            first.write_text(
                "module Numbers [answer add-one identity effectful Maybe]\n"
                "data Maybe Nothing | Just Int\n"
                "data Hidden Hidden\n"
                "define answer :: Int\n"
                "  42\n"
                "define add-one :: Int -> Int\n"
                "  x -> x + 1\n"
                "define identity :: a -> a\n"
                "  x -> x\n"
                "define effectful :: Int -io-> Int\n"
                "  value -> value\n"
                "define hidden-value :: Int\n"
                "  7\n",
                encoding="utf-8",
            )
            second.write_text(
                "module Names [greeting]\n"
                'define greeting :: String\n'
                '  "ciao"\n',
                encoding="utf-8",
            )
            env = os.environ.copy()
            env["MONAD_CORE"] = str(ROOT / "core")

            one = subprocess.run(
                [str(MONAD), "header", str(first)], cwd=ROOT, env=env,
                text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                check=False, timeout=30,
            )
            self.assertEqual(one.returncode, 0, one.stdout)
            first_header = first.with_suffix(".mh")
            self.assertTrue(first_header.exists())
            first_text = first_header.read_text(encoding="utf-8")
            self.assertIn(";;; Monad interface", first_text)
            self.assertIn(";;; Types", first_text)
            self.assertIn("type Maybe", first_text)
            self.assertNotIn("type Hidden", first_text)
            self.assertIn("answer :: Int", first_text)
            self.assertIn("add-one :: Int -> Int", first_text)
            self.assertIn("identity :: a -> a", first_text)
            self.assertIn("effectful :: Int -io-> Int", first_text)
            self.assertIn("Nothing :: Maybe", first_text)
            self.assertIn("Just :: Int -> Maybe", first_text)
            self.assertNotIn("hidden-value", first_text)

            first_header.unlink()
            recursive = subprocess.run(
                [str(MONAD), "header", str(tree)], cwd=ROOT, env=env,
                text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                check=False, timeout=60,
            )
            self.assertEqual(recursive.returncode, 0, recursive.stdout)
            self.assertTrue(first_header.exists())
            self.assertTrue(second.with_suffix(".mh").exists())
            self.assertIn("greeting :: String", second.with_suffix(".mh").read_text())
            self.assertIn("generated", recursive.stdout.lower())

    def test_header_rejects_a_non_monad_file(self):
        with tempfile.TemporaryDirectory(prefix="monadc-header-invalid-") as td:
            path = Path(td) / "notes.txt"
            path.write_text("not Monad", encoding="utf-8")
            result = subprocess.run(
                [str(MONAD), "header", str(path)], text=True,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(".mon file or directory", result.stdout)


if __name__ == "__main__":
    unittest.main()
