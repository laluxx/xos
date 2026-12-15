"""Cycle 41: mathematically laid-out constructor signatures across Core."""
import importlib.util
from pathlib import Path
import re
import tempfile
import unittest

CORE = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "align_gadt_constructors", CORE / "tools" / "align_gadt_constructors.py"
)
assert SPEC and SPEC.loader
module = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(module)


class GADTAlignmentTests(unittest.TestCase):
    SAMPLE = """data CMLawQuestion :: Set
  CMRenamingIdentityQuestion      : SCExpr n → CMLawQuestion
  CMRenamingCompositionQuestion   : SCExpr n → CMRenaming n m →
                                    CMRenaming m k → CMLawQuestion
  CMSubstitutionIdentityQuestion  : SCExpr n → CMLawQuestion
  CMSubstitutionCompositionQuestion : SCExpr n → CMSubstitution n m →
                                      CMSubstitution m k → CMLawQuestion
  CMRenamingSubstitutionQuestion  : SCExpr n → CMRenaming n m → CMLawQuestion
"""

    def test_exact_requested_example(self):
        formatted = module.align_text(self.SAMPLE)
        self.assertIn("  CMRenamingIdentityQuestion        : SCExpr", formatted)
        self.assertIn("  CMSubstitutionCompositionQuestion : SCExpr", formatted)
        self.assertIn("\n                                      CMRenaming m k", formatted)
        self.assertEqual(module.align_text(formatted), formatted)

    def test_ignores_functions_and_legacy_adts(self):
        source = """data Color = Red | Blue
module Examples
class Eq a where
  equals : a → a → Bool
foo : A → B
foo x = x
| data Imaginary :: Set
  NotAConstructor : Imaginary
"""
        self.assertEqual(module.align_text(source), source)

    def test_multiline_constructor_type(self):
        source = """data Equivalence :: Set
  MkEquivalence :
    (x : A) →
    (y : A) → Equivalence
"""
        target = module.align_text(source)
        self.assertIn("  MkEquivalence :\n                  (x : A)", target)
        self.assertNotIn("MkEquivalence : \n", target)
        self.assertEqual(module.align_text(target), target)

    def test_constructor_param_colon_is_not_a_constructor(self):
        source = """data Derives :: Set
  DLambda : (A : Set) →
            (body : Expr) → Derives
  DApplication : (f : Expr) → Derives
"""
        target = module.align_text(source)
        self.assertIn("  DLambda      :", target)
        self.assertIn("  DApplication :", target)
        self.assertIn("\n                 (body : Expr)", target)
        self.assertEqual(module.align_text(target), target)

    def test_all_monad_sources_are_aligned(self):
        examined, blocks, modified = module.scan(CORE, False)
        self.assertGreaterEqual(examined, 140)
        self.assertGreaterEqual(blocks, 150)
        self.assertEqual(modified, [])

    def test_every_constructor_in_one_block_shares_column(self):
        for path in CORE.rglob("*.mon"):
            lines = path.read_text().splitlines()
            for block in module.constructor_blocks(lines):
                columns = [lines[i].index(":") for i in block]
                self.assertEqual(len(set(columns)), 1, str(path))

    def test_write_idempotent_and_read_only_check(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            f = root / "Example.mon"
            f.write_text(self.SAMPLE)
            self.assertEqual(len(module.scan(root, False)[2]), 1)
            self.assertEqual(len(module.scan(root, True)[2]), 1)
            self.assertEqual(module.scan(root, False)[2], [])
            self.assertEqual(module.scan(root, True)[2], [])

    def test_lexical_tokens_unchanged_by_whitespace_refactor(self):
        for path in CORE.rglob("*.mon"):
            source = path.read_text()
            target = module.align_text(source)
            self.assertEqual(source, target, str(path))
        # For an unformatted sample the order/identity of non-space units
        # must remain exactly the same, including Unicode operators.
        self.assertEqual(
            re.sub(r"\s+", "", module.align_text(self.SAMPLE)),
            re.sub(r"\s+", "", self.SAMPLE),
        )

    def test_implementation_contract_is_explicit(self):
        contract = (CORE / "docs" / "Monad-Mathematical-Compiler-Implementation.org").read_text()
        for term in ["GADT", "Set ℓ", "J", "method", "Unicode", "HIR", "Unknown", "Cycle-41-only"]:
            self.assertIn(term, contract)


if __name__ == "__main__":
    unittest.main()
