"""Core callable aliases use one visible, typed declaration surface."""

import os
import subprocess
import tempfile
import unittest
from pathlib import Path

from src.testing.monad_binary import resolve_monad_binary


ROOT = Path(__file__).resolve().parents[3]
CORE = ROOT / "core"
MONAD = resolve_monad_binary()


class CoreAliasStyleTests(unittest.TestCase):
    def test_callable_aliases_are_declared_in_function_headers(self):
        legacy_metadata = []
        for path in sorted(CORE.rglob("*.mon")):
            source = path.read_text(encoding="utf-8")
            for line_number, line in enumerate(source.splitlines(), 1):
                if ":alias" in line:
                    legacy_metadata.append(f"{path.relative_to(ROOT)}:{line_number}")

        self.assertEqual(
            legacy_metadata,
            [],
            "Callable aliases belong between the primary name and `::`, "
            "where the signature and all names remain visible together:\n"
            + "\n".join(legacy_metadata),
        )

    def test_core_alias_headers_keep_one_canonical_implementation(self):
        expected = {
            "core/prelude/Function.mon": (
                "define id identity :: a -> a",
                "define applyTo |> :: a -> (a -> b) -> b",
                "define dollar $ :: (a -> b) -> a -> b",
            ),
            "core/prelude/Sequence.mon": (
                "method head hd :: [a] -> a",
                "method tail tl :: [a] -> [a]",
                "method empty? is-empty? :: [a] -> Bool",
            ),
            "core/prelude/Data/Set.mon": (
                "define cardinality size :: Eq a => {a} -> Int",
                "define to-ascending-list elements :: (Eq a, Ord a) => {a} -> [a]",
                "define union U ∪ :: {a} -> {a} -> {a}",
            ),
        }

        for relative, declarations in expected.items():
            source = (ROOT / relative).read_text(encoding="utf-8")
            for declaration in declarations:
                with self.subTest(relative=relative, declaration=declaration):
                    self.assertIn(declaration, source)

    def test_aliases_are_exported_once_and_not_redeclared_as_wrappers(self):
        function = (CORE / "prelude/Function.mon").read_text(encoding="utf-8")
        sequence = (CORE / "prelude/Sequence.mon").read_text(encoding="utf-8")
        data_set = (CORE / "prelude/Data/Set.mon").read_text(encoding="utf-8")

        self.assertNotRegex(function, r"(?m)^\s*\(\$\)\s*=")
        self.assertNotRegex(function, r"(?m)^define\s+identity\s+::")
        self.assertNotRegex(function, r"(?m)^define\s+\|>\s+::")
        self.assertNotRegex(sequence, r"(?m)^method\s+(?:hd|tl|is-empty\?)\s+::")
        self.assertNotRegex(data_set, r"(?m)^define\s+(?:size|elements|U)\s+::")

    def test_authored_ord_module_compiles_without_source_rewrites(self):
        with tempfile.TemporaryDirectory(prefix="monad-ord-source-") as tmp:
            output = Path(tmp) / "Ord"
            env = os.environ.copy()
            env["HOME"] = str(Path(tmp) / "home")
            env["MONAD_CORE"] = str(CORE)
            compiled = subprocess.run(
                [str(MONAD), str(CORE / "prelude/Data/Ord.mon"), "-o", str(output)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout)


if __name__ == "__main__":
    unittest.main()
