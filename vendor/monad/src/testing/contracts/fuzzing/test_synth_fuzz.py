"""Unit contracts for the synthesis fuzzer's construction-time guarantees."""

from __future__ import annotations

import io
import random
import unittest
from contextlib import redirect_stdout

from src.testing.contracts.fuzzing import synth_fuzz as sf


class SynthesisGeneratorTests(unittest.TestCase):
    def test_qtt_generator_preserves_requested_type_and_value(self) -> None:
        for seed in range(80):
            expr = sf.synth_qtt_expr(random.Random(seed), "Int", 4)
            self.assertEqual(expr.typ, "Int")
            self.assertIsInstance(expr.value, int)
            self.assertTrue(expr.src)

    def test_synthesis_fuel_bounds_tree_growth(self) -> None:
        fuel = 40
        for seed in range(40):
            qtt = sf.synth_qtt_expr(random.Random(seed), "Int", fuel)
            judgment = sf.synth_judgment_expr(
                random.Random(seed), "Int", fuel, {"x": "Int"}
            )
            self.assertLessEqual(qtt.size, 2 * fuel + 1)
            self.assertLessEqual(judgment.size, 2 * fuel + 1)

    def test_qtt_generator_rejects_outside_current_certified_surface(self) -> None:
        with self.assertRaises(ValueError):
            sf.synth_qtt_expr(random.Random(0), "String", 2)

    def test_judgment_generator_preserves_requested_type(self) -> None:
        context = {"x": "Int", "flag": "Bool"}
        for seed in range(80):
            rng = random.Random(seed)
            for typ in ("Int", "Bool"):
                expr = sf.synth_judgment_expr(rng, typ, 4, context)
                self.assertEqual(expr.typ, typ)
                self.assertTrue(expr.src)

    def test_case_generation_is_reproducible(self) -> None:
        for profile in sf.DEFAULT_PROFILES:
            left = sf.generate_case(41, 3, profile, 4)
            right = sf.generate_case(41, 3, profile, 4)
            self.assertEqual(left, right)

    def test_profiles_encode_expected_semantic_oracles(self) -> None:
        judgment = sf.generate_case(7, 0, "judgment", 3)
        conversion = sf.generate_case(7, 1, "conversion", 3)
        refinement = sf.generate_case(7, 2, "refinement", 3)
        qtt = sf.generate_case(7, 3, "qtt", 3)
        self.assertIn("⊢", judgment.source)
        self.assertIn("≡", conversion.source)
        self.assertIn("∈ Int", refinement.source)
        self.assertEqual(qtt.qtt_definition, "synth-run")
        self.assertIn("lambda (-> Int)", qtt.source)

    def test_cli_shows_generated_source_by_default(self) -> None:
        self.assertEqual(sf._parse_args([]).source_mode, "all")
        self.assertEqual(sf._parse_args(["--no-source"]).source_mode, "none")
        self.assertEqual(sf._parse_args(["--source", "failures"]).source_mode, "failures")

    def test_code_block_renders_literal_source_and_bright_white_code(self) -> None:
        renderer = sf.SynthRenderer(color=True, glyph_style="unicode", requested_width=80)
        output = io.StringIO()
        with redirect_stdout(output):
            renderer.code_block("(module Demo)\n(show 42)\n")
        rendered = output.getvalue()
        self.assertIn("generated.mon", rendered)
        self.assertIn("(module Demo)", rendered)
        self.assertIn("(show 42)", rendered)
        self.assertIn("\033[97m", rendered)

    def test_code_block_has_plain_ascii_fallback(self) -> None:
        renderer = sf.SynthRenderer(color=False, glyph_style="ascii", requested_width=72)
        output = io.StringIO()
        with redirect_stdout(output):
            renderer.code_block("(show 7)\n")
        rendered = output.getvalue()
        self.assertNotIn("\033[", rendered)
        self.assertIn("+", rendered)
        self.assertIn("| (show 7)", rendered)

    def test_qtt_verdict_parser_is_definition_local(self) -> None:
        valid = """
├─ definition synth-run @ 1:1
│  ├─ typed Core: valid
│  ├─ ownership ANF: valid blocks=1 instructions=2
│  └─ verdict: VERIFIED — safe
└─ module verdict: VERIFIED
"""
        wrong = """
├─ definition synth-run @ 1:1
│  ├─ typed Core: valid
│  ├─ ownership ANF: unsupported-core-form blocks=0 instructions=0
│  └─ verdict: UNSUPPORTED
├─ definition other @ 2:1
│  ├─ typed Core: valid
│  ├─ ownership ANF: valid blocks=1 instructions=2
│  └─ verdict: VERIFIED
└─ module verdict: PARTIAL
"""
        self.assertTrue(sf._qtt_verified(valid, "synth-run"))
        self.assertFalse(sf._qtt_verified(wrong, "synth-run"))


if __name__ == "__main__":
    unittest.main()
