#!/usr/bin/env python3
"""Exhaustive assignment and local-import integrity for shipped Core sources."""

from __future__ import annotations

import unittest
from pathlib import Path

from src.testing.core_inventory import audit_core_sources, resolve_import
from src.testing.core_manifest import classify_core_source

ROOT = Path(__file__).resolve().parents[3]


class CoreInventoryContract(unittest.TestCase):
    def test_agda_builtin_imports_resolve_to_syntax_sources(self):
        self.assertEqual(
            resolve_import(ROOT / "core", "Builtin.Char"),
            ROOT / "core/Syntax/Agda/Builtin/Char.mon",
        )

    def test_every_core_source_has_a_role_and_native_imports_resolve(self):
        roles, errors = audit_core_sources(ROOT / "core")
        self.assertFalse(errors, "\n".join(errors))
        self.assertGreater(roles["native"], 0)
        self.assertGreater(roles["non-native"], 0)
        self.assertGreater(roles["fixture"], 0)
        self.assertGreater(roles["expected-negative"], 0)

    def test_unlisted_sources_do_not_get_an_implicit_role(self):
        self.assertIsNone(classify_core_source(Path("future/Unreviewed.mon")))

    def test_compiler_sources_are_non_native_until_imports_resolve(self):
        self.assertEqual(
            classify_core_source(Path("Compiler/Driver/Pipeline.mon")),
            "non-native",
        )


if __name__ == "__main__":
    unittest.main()
