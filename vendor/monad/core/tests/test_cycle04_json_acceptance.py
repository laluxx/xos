#!/usr/bin/env python3
"""Cycle 04: static contracts + deterministic independent JSON acceptance corpus.

IMPORTANT: these tests do NOT execute or compile Monad. Native acceptance is
pending the actual Monad compiler, runtime, and test runner. Oracle values are
computed with Python's JSON parser and a separate signed-64 reference policy.
"""
import json
import random
import unittest
from pathlib import Path

from test_cycle02_json_budget import all_metrics, budget_scan

ROOT = Path(__file__).resolve().parents[1]
TEXT = (ROOT / "Data" / "Json.mon").read_text(encoding="utf-8")
INT_MIN, INT_MAX = -(1 << 63), (1 << 63) - 1


def definition(name):
    pat = f"define {name} ::"
    begin = TEXT.index(pat)
    end = TEXT.find("\ndefine ", begin + len(pat))
    return TEXT[begin:end if end != -1 else None]


def reference_integer_kind(decimal_lexeme):
    """Independent reference for signed-64 JsonInteger/JsonNumber choice."""
    n = int(decimal_lexeme)
    return ("integer", n) if INT_MIN <= n <= INT_MAX else ("number", decimal_lexeme)


def random_json_value(rng, depth):
    if depth <= 0:
        return rng.choice([None, True, False, rng.randrange(-10000, 10000),
                           "", "λ", "🙂", "\x00", "\\\"", "a" * 1024])
    choice = rng.randrange(5)
    if choice == 0:
        return [random_json_value(rng, depth - 1) for _ in range(rng.randrange(5))]
    if choice == 1:
        return {str(k): random_json_value(rng, depth - 1)
                for k in range(rng.randrange(5))}
    return random_json_value(rng, 0)


class MonadSourceContract(unittest.TestCase):
    def test_empty_array_observer_does_not_read_head(self):
        source = definition("json-first-array-count-or")
        self.assertIn("fallback [JsonArray values] -> json-first-array-member-count-or fallback values", source)
        helper = definition("json-first-array-member-count-or")
        self.assertIn("fallback [] -> fallback", helper)
        self.assertIn("fallback [first|rest] -> json-array-count-or fallback first", helper)
        self.assertNotIn("rt_coll_head", source + helper)

    def test_overflow_is_checked_before_native_conversion(self):
        source = definition("decode-json-number-value")
        self.assertLess(source.index("not (json-integer-fits-int? lexeme)"),
                        source.index("signed-int start bytes"))
        self.assertIn('JsonNumber lexeme', source)
        self.assertIn('json-minimum-int-lexeme?', source)
        self.assertIn('((0 - 9223372036854775807) - 1)', source)
        checker = definition("json-integer-fits-int?")
        self.assertIn('"9223372036854775808"', checker)
        self.assertIn('"9223372036854775807"', checker)
        self.assertIn('json-decimal-at-most?', checker)

    def test_no_new_unverified_native_primitives(self):
        self.assertNotIn('define __rt_json', TEXT)
        self.assertNotIn('import FFI', TEXT)
        self.assertIn("decode-json-with-budget json-default-budget bytes", definition("decode-json"))

    def test_native_monad_assertions_included(self):
        self.assertIn(':integer-boundaries:', TEXT)
        self.assertIn(':hostile-json:', TEXT)
        for section, minimum in [('integer-boundaries', 5), ('hostile-json', 14)]:
            block = TEXT.split(f'  :{section}:', 1)[1].split(f'  :{section}:', 1)[0]
            self.assertGreaterEqual(block.count('assert-eq'), minimum)


class IntegerAcceptanceReference(unittest.TestCase):
    def test_exact_threshold_values(self):
        samples = [
            (str(INT_MIN), 'integer'), (str(INT_MIN + 1), 'integer'),
            (str(INT_MAX - 1), 'integer'), (str(INT_MAX), 'integer'),
            (str(INT_MIN - 1), 'number'), (str(INT_MAX + 1), 'number'),
            (str(-(10**200)), 'number'), (str(10**200), 'number'),
            ('-0', 'integer'), ('0', 'integer'),
        ]
        for lexeme, expected in samples:
            with self.subTest(lexeme=lexeme):
                self.assertEqual(reference_integer_kind(lexeme)[0], expected)
                self.assertEqual(json.loads(lexeme), int(lexeme))

    def test_seeded_integer_boundaries(self):
        rng = random.Random(0xC404B)
        for _ in range(6000):
            sign = -1 if rng.randrange(2) else 1
            if rng.randrange(2):
                magnitude = rng.randrange(0, (1 << 63) + 1025)
            else:
                magnitude = int(''.join(str(rng.randrange(10)) for _ in range(rng.randrange(1, 200))))
            lexeme = str(sign * magnitude)
            kind, value = reference_integer_kind(lexeme)
            self.assertEqual(kind == 'integer', INT_MIN <= int(lexeme) <= INT_MAX)
            self.assertEqual(value, int(lexeme) if kind == 'integer' else lexeme)


class GrammarAndBudgetReference(unittest.TestCase):
    def test_utf8_and_unicode_hostile_corpus(self):
        invalid_utf8 = [
            b'"\xc0\x80"', b'"\xed\xa0\x80"', b'"\xf4\x90\x80\x80"',
            b'"\x80"', b'"\xe2\x82"', b'"\xf0\x90\x80"',
        ]
        for specimen in invalid_utf8:
            with self.subTest(specimen=specimen):
                with self.assertRaises(UnicodeDecodeError):
                    specimen.decode('utf-8', 'strict')
        # Python's JSON decoder *accepts* lone escaped surrogates. This is an
        # intentional oracle divergence: Monad's RFC 8259 Unicode policy is
        # stricter, and its own embedded Monad assertions test rejection.
        for specimen in ('"\\ud800"', '"\\udc00"'):
            result = json.loads(specimen)
            self.assertEqual(len(result), 1)
            self.assertTrue(0xD800 <= ord(result) <= 0xDFFF)

    def test_known_invalid_json_syntax_oracle(self):
        specimens = [b'', b'01', b'00', b'1e', b'1e+', b'1.', b'-.5', b'+1',
                     b'[1,]', b'{"a":1,}', b'{a:1}', b'"\x00"',
                     b'"\\u12x4"', b'null true', b'"unterminated',
                     b'[{]', b'truex', b'NaN', b'Infinity']
        for specimen in specimens:
            with self.subTest(specimen=specimen):
                with self.assertRaises((json.JSONDecodeError, UnicodeDecodeError, ValueError)):
                    json.loads(specimen.decode('utf-8', 'strict'),
                               parse_constant=lambda x: (_ for _ in ()).throw(ValueError(x)))

    def test_1500_seeded_valid_json_documents_with_all_budget_boundaries(self):
        rng = random.Random(0xC404F)
        for i in range(1500):
            value = random_json_value(rng, 4)
            raw = json.dumps(value, ensure_ascii=(i % 2 == 0),
                             separators=(',', ':')).encode('utf-8')
            self.assertEqual(json.loads(raw.decode()), value)
            metrics = all_metrics(raw)
            self.assertIsNone(budget_scan(raw, metrics))
            for field, used in enumerate(metrics):
                if used == 0:
                    continue
                lower = list(metrics)
                lower[field] -= 1
                rejection = budget_scan(raw, tuple(lower))
                self.assertIsNotNone(rejection)
                self.assertEqual(rejection[1], 60 + field)

    def test_1200_seeded_malformed_mutations_oracle(self):
        rng = random.Random(0xC404E)
        invalid_count = 0
        for _ in range(1200):
            original = json.dumps(random_json_value(rng, 2), separators=(',', ':')).encode()
            position = rng.randrange(len(original) + 1)
            mutation = rng.choice([b'\x00', b'\xff', b'\x1f', b']', b'{', b'\\', b'\xc0'])
            changed = original[:position] + mutation + original[position:]
            try:
                json.loads(changed.decode('utf-8', 'strict'))
            except (UnicodeDecodeError, json.JSONDecodeError):
                invalid_count += 1
        # Some mutations legitimately produce valid JSON, so don't classify
        # every mutation as invalid by construction.
        self.assertGreater(invalid_count, 1000)


if __name__ == '__main__':
    unittest.main(verbosity=2)
