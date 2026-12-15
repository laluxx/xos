"""Executable ownership checks for defaults nested beneath class signatures."""

import tempfile
import unittest
from pathlib import Path
from unittest import mock

from src.testing import core_runner


class InlineClassDefaultTests(unittest.TestCase):
    def test_method_clause_can_match_all_named_signature_parameters(self):
        with tempfile.TemporaryDirectory(prefix="monadc-named-method-") as td:
            root = Path(td)
            core = root / "core"
            core.mkdir()
            module = core / "NamedMethods.mon"
            module.write_text(
                "module NamedMethods [sum]\n\n"
                "method sum :: (left : Int) -> (right : Int) -> Int\n"
                "  left right -> left + right\n\n"
                "tests\n"
                "  assert-eq (sum 19 23) 42 "
                "\"full method clauses bind named signature parameters\"\n",
                encoding="utf-8",
            )
            with mock.patch.object(core_runner, "ROOT", root), \
                 mock.patch.object(core_runner, "CORE_ROOT", core):
                result = core_runner.run_module(module)
            self.assertTrue(result.passed, result.output)
            self.assertEqual(result.assertions, 1)

    def test_imported_inline_defaults_keep_method_name_and_all_parameters(self):
        with tempfile.TemporaryDirectory(prefix="monadc-inline-default-") as td:
            root = Path(td)
            core = root / "core"
            core.mkdir()
            (core / "DefaultOwner.mon").write_text(
                "module DefaultOwner [Step step twice choose again]\n\n"
                "class Step a where\n"
                "  step :: a -> a\n"
                "  twice :: a -> a\n"
                "    x -> step (step x)\n"
                "  choose :: a -> a -> a\n"
                "    x y -> step y\n"
                "  again :: a -> a\n"
                "  again x -> twice x\n\n"
                "instance Step Int\n"
                "  step x -> x + 1\n\n"
                "instance Step Float\n"
                "  step x -> x + 0.5\n",
                encoding="utf-8",
            )
            consumer = core / "Consumer.mon"
            consumer.write_text(
                "import DefaultOwner\nmodule Consumer []\n\n"
                "tests\n"
                "  assert-eq (twice 3) 5 \"imported unary default\"\n"
                "  assert-eq (choose 100 7) 8 \"imported binary default\"\n"
                "  assert-eq (again 3) 5 \"named default remains valid\"\n"
                "  assert-eq (twice 3.0) 4.0 \"Float default instance\"\n"
                "  assert-eq (choose 100.0 7.0) 7.5 \"Float binary default\"\n",
                encoding="utf-8",
            )
            with mock.patch.object(core_runner, "ROOT", root), \
                 mock.patch.object(core_runner, "CORE_ROOT", core):
                result = core_runner.run_module(consumer)
            self.assertTrue(result.passed, result.output)
            self.assertEqual(result.assertions, 5)


if __name__ == "__main__":
    unittest.main()
