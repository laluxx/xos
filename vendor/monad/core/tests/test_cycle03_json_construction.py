#!/usr/bin/env python3
"""Cycle 03 JSON construction checks.

Contract checks inspect Data/Json.mon; algorithm/reference tests are executed in
Python and MUST NOT be represented as execution of the Monad implementation.
"""
import json
import math
import random
import re
import unittest
from pathlib import Path

SOURCE = Path(__file__).resolve().parents[1] / 'Data' / 'Json.mon'
TEXT = SOURCE.read_text(encoding='utf-8')


def function(name):
    """Return a Monad definition (up to the next top-level definition)."""
    start = TEXT.index('define ' + name + ' ::')
    end = TEXT.find('\ndefine ', start + 1)
    return TEXT[start:end if end != -1 else None]


def balanced_join(chunks):
    """The reference version of the balanced string-fragment reduction."""
    level = list(chunks)
    byte_copies = 0
    while len(level) > 1:
        next_level = []
        for index in range(0, len(level), 2):
            if index + 1 < len(level):
                left, right = level[index:index + 2]
                byte_copies += len(left.encode()) + len(right.encode())
                next_level.append(left + right)
            else:
                next_level.append(level[index])
        level = next_level
    return (level[0] if level else '', byte_copies)


def old_prefix_append(chunks):
    text = ''
    byte_copies = 0
    for chunk in chunks:
        byte_copies += len(text.encode()) + len(chunk.encode())
        text += chunk
    return text, byte_copies


def random_json_string(rng):
    alphabet = ['a', 'é', 'λ', '🙂', '/', '\\', '"', '\n', '\t', '\b', '\f', '\r', '\x00']
    return ''.join(rng.choice(alphabet) for _ in range(rng.randrange(0, 600)))


def lexically_decoded_fragments(quoted):
    """Independent Python JSON-string lexer, for valid JSON quoted strings."""
    assert quoted[0] == '"' and quoted[-1] == '"'
    pieces, i = [], 1
    while i < len(quoted) - 1:
        c = quoted[i]
        if c != '\\':
            pieces.append(c)
            i += 1
            continue
        esc = quoted[i + 1]
        if esc == 'u':
            scalar = int(quoted[i + 2:i + 6], 16)
            i += 6
            if 0xd800 <= scalar <= 0xdbff:
                assert quoted[i:i + 2] == '\\u'
                low = int(quoted[i + 2:i + 6], 16)
                assert 0xdc00 <= low <= 0xdfff
                scalar = 0x10000 + ((scalar - 0xd800) << 10) + (low - 0xdc00)
                i += 6
            pieces.append(chr(scalar))
        else:
            pieces.append({'"': '"', '\\': '\\', '/': '/', 'b': '\b', 'f': '\f',
                           'n': '\n', 'r': '\r', 't': '\t'}[esc])
            i += 2
    return pieces


class SourceContract(unittest.TestCase):
    def test_arrays_use_one_reverse_and_no_prefix_concat(self):
        self.assertIn('JsonArray (reverse reversed)', function('json-array-reply'))
        self.assertIn('prepend value reversed', function('decode-json-array-after'))
        self.assertNotIn('concat values', function('decode-json-array-after'))
        self.assertIn('decode-json-array-after-value (json-singleton value)', function('decode-json-array-first'))

    def test_strings_capture_chunks_and_balance_once(self):
        self.assertIn('JsonStringFragments [String]', TEXT)
        self.assertIn('prepend fragment reversed', function('json-string-add'))
        self.assertIn('reverse reversed', function('json-string-finish'))
        self.assertIn('json-string-merge-rounds (json-string-merge-pairs fragments)', function('json-string-merge-rounds'))
        self.assertIn('left ++ right', function('json-string-merge-pairs'))
        self.assertNotIn('text ++', TEXT)
        self.assertIn('(JsonString (json-string-finish chunks))', function('decode-json-string-loop'))
        self.assertIn('json-string-add chunks (encode-scalar result.value)', function('decode-json-surrogate-result'))
        self.assertIn('json-string-add chunks (encode-scalar scalar)', function('decode-json-unicode-scalar'))

    def test_budget_depth_constant_time_top_frame(self):
        frame_defs = TEXT[TEXT.index('data JsonBudgetFrame'):TEXT.index('data JsonBudgetMode')]
        self.assertIn('JsonBudgetArray Int Bool Int', frame_defs)
        self.assertIn('JsonBudgetObject Int Bool Int', frame_defs)
        self.assertIn('json-budget-depth frames', function('json-budget-start-checked'))
        self.assertNotIn('count frames', function('json-budget-start-checked'))
        self.assertIn('json-budget-frame-depth frame', function('json-budget-depth'))
        self.assertIn('-> depth', function('json-budget-frame-depth'))
        self.assertIn('JsonBudgetArray items pending depth', function('json-budget-admit-frame'))
        self.assertIn('JsonBudgetObject items pending depth', function('json-budget-admit-frame'))
        self.assertIn('| pending -> JsonBudgetAdmitted', function('json-budget-admit-frame'))
        self.assertIn('| pending and key? -> JsonBudgetAdmitted', function('json-budget-admit-frame'))

    def test_embedded_monad_regressions_present(self):
        section = TEXT.split('  :construction:', 1)[1].split('  :construction:', 1)[0]
        self.assertGreaterEqual(section.count('assert-eq'), 7)
        for phrase in ('preserves input order', 'preserves ASCII', 'preserves escapes',
                       'scalar escape preserved', 'surrogate pair preserved', 'UTF-8 unchanged'):
            self.assertIn(phrase, section)


class ReferenceAlgorithms(unittest.TestCase):
    def test_array_order_for_nested_mixed_values(self):
        rng = random.Random(0x3A33)
        for _ in range(1000):
            values = [rng.randrange(1000) if rng.randrange(2) else []
                      for __ in range(rng.randrange(1, 256))]
            reversed_accumulator = []
            for value in values:
                reversed_accumulator.insert(0, value)  # reference; not performance test
            self.assertEqual(list(reversed(reversed_accumulator)), values)
            self.assertEqual(json.loads(json.dumps(values)), values)

    def test_1000_json_strings_against_stdlib(self):
        rng = random.Random(0x3B44)
        for i in range(1000):
            source = random_json_string(rng)
            encoded = json.dumps(source, ensure_ascii=bool(i % 2))
            fragments = lexically_decoded_fragments(encoded)
            joined, _ = balanced_join(fragments)
            self.assertEqual(joined, source)
            self.assertEqual(joined, json.loads(encoded))

    def test_copy_growth_is_logarithmic_not_quadratic(self):
        for n in (1, 2, 3, 16, 31, 256, 2048, 8192):
            chunks = ['x'] * n
            balanced, balanced_copies = balanced_join(chunks)
            naive, naive_copies = old_prefix_append(chunks)
            self.assertEqual(balanced, naive)
            self.assertLessEqual(balanced_copies, n * math.ceil(math.log2(n)) if n > 1 else 0)
            self.assertEqual(naive_copies, n * (n + 1) // 2)
        self.assertLess(balanced_join(['x'] * 8192)[1] * 100,
                        old_prefix_append(['x'] * 8192)[1])


if __name__ == '__main__':
    unittest.main(verbosity=2)
