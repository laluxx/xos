#!/usr/bin/env python3
"""Cycle 02: executable source-contract and independent JSON budget policy checks.

These Python checks do not compile or execute Monad code. They exercise the
specified boundary policy against valid JSON and inspect its integration points.
The embedded Monad tests must still run through the real Monad test runner.
"""
import json
import random
import re
import unittest
from pathlib import Path

SRC = Path(__file__).resolve().parents[1] / 'Data' / 'Json.mon'
TEXT = SRC.read_text(encoding='utf8')

# An independent lexer used only for valid UTF-8 JSON documents. Token spans
# preserve *byte* offsets, unlike character offsets in a Unicode Python str.
TOKEN = re.compile(
    rb'"(?:\\[\x00-\xff]|[^"\\])*"'
    rb'|-?(?:0|[1-9][0-9]*)(?:\.[0-9]+)?(?:[eE][+-]?[0-9]+)?'
    rb'|true|false|null|[][{}:,]'
)


def tokens_for(valid_json: bytes):
    pos, out = 0, []
    for match in TOKEN.finditer(valid_json):
        gap = valid_json[pos:match.start()]
        if gap.strip(b' \t\r\n'):
            raise ValueError(f'lexer gap {gap!r}')
        out.append((match.group(), match.start()))
        pos = match.end()
    if valid_json[pos:].strip(b' \t\r\n'):
        raise ValueError('unexpected lexer tail')
    return out


def budget_scan(valid_json: bytes, limits):
    """Independent, token-based reference policy; returns (offset, code)."""
    input_bytes, max_depth, max_tokens, max_string_bytes, max_digits, max_items = limits
    if min(limits) < 0:
        return (0, 66)
    if len(valid_json) > input_bytes:
        return (input_bytes, 60)
    stack = []  # frame kind, items, awaiting child/key
    token_count = 0
    for word, offset in tokens_for(valid_json):
        if word == b',':
            kind, size, _ = stack[-1]
            stack[-1] = (kind, size, True)
            continue
        if word in (b']', b'}'):
            stack.pop()
            continue
        if word == b':':
            continue
        # Strings, numbers, bool/null, and opening delimiters count as tokens.
        if token_count >= max_tokens:
            return (offset, 62)
        token_count += 1
        if stack:
            kind, size, pending = stack[-1]
            if pending and (kind == '[' or (kind == '{' and word.startswith(b'"'))):
                if size >= max_items:
                    return (offset, 65)
                stack[-1] = (kind, size + 1, False)
        if word in (b'[', b'{'):
            if len(stack) >= max_depth:
                return (offset, 61)
            stack.append((word.decode(), 0, True))
        elif word.startswith(b'"'):
            content_size = len(word) - 2
            if content_size > max_string_bytes:
                return (offset + 1 + max_string_bytes, 63)
        elif word[0] in b'-0123456789':
            digits = [i for i, c in enumerate(word) if ord('0') <= c <= ord('9')]
            if len(digits) > max_digits:
                return (offset + digits[max_digits], 64)
    return None


def all_metrics(doc):
    """Independent recursive semantic oracle plus serialized string/number sizes."""
    toks = tokens_for(doc)
    nesting, max_nesting, tok_count, max_string, max_digit, max_items = 0, 0, 0, 0, 0, 0
    frames = []
    for word, pos in toks:
        if word == b',':
            kind, size, _ = frames[-1]
            frames[-1] = (kind, size, True)
        elif word in (b']', b'}'):
            frames.pop()
            nesting -= 1
        elif word == b':':
            pass
        else:
            tok_count += 1
            if frames:
                kind, size, pending = frames[-1]
                if pending and (kind == '[' or (kind == '{' and word.startswith(b'"'))):
                    size += 1
                    max_items = max(max_items, size)
                    frames[-1] = (kind, size, False)
            if word in (b'[', b'{'):
                nesting += 1
                max_nesting = max(max_nesting, nesting)
                frames.append((word.decode(), 0, True))
            elif word.startswith(b'"'):
                max_string = max(max_string, len(word)-2)
            elif word[0] in b'-0123456789':
                max_digit = max(max_digit, sum(48 <= c <= 57 for c in word))
    assert nesting == 0
    return (len(doc), max_nesting, tok_count, max_string, max_digit, max_items)


def random_value(rng, depth):
    if depth and rng.random() < 0.4:
        if rng.getrandbits(1):
            return [random_value(rng, depth-1) for _ in range(rng.randrange(5))]
        return {f'key{n}': random_value(rng, depth-1) for n in range(rng.randrange(4))}
    return rng.choice([None, True, False, rng.randrange(-10000, 10000),
                       rng.random(), 'hi', '\\"', '☃', '\u0002', 'a/b'])


class SourceContract(unittest.TestCase):
    def test_budget_entry_before_grammar(self):
        i = TEXT.index('define decode-json-with-budget ::')
        end = TEXT.index('define decode-json-budget-result ::', i)
        entry = TEXT[i:end]
        self.assertIn('parser-budget-valid?', entry)
        self.assertIn('parser-budget-allows? (json-budget-input-bytes budget)', entry)
        self.assertIn('json-budget-scan budget bytes', entry)
        self.assertNotIn('decode-json-unchecked bytes', entry)
        self.assertIn('bytes [JsonBudgetAccepted] -> decode-json-unchecked bytes', TEXT)

    def test_each_budget_field_connected(self):
        scanner = TEXT[TEXT.index('define json-budget-scan ::'):TEXT.index('define decode-json-unchecked ::')]
        for f in ('nesting', 'tokens', 'string-bytes', 'number-digits', 'collection-items'):
            with self.subTest(field=f):
                field_to_accessor = {
                    'nesting': 'json-budget-nesting-limit',
                    'tokens': 'json-budget-token-limit',
                    'string-bytes': 'json-budget-string-limit',
                    'number-digits': 'json-budget-digit-limit',
                    'collection-items': 'json-budget-items-limit',
                }
                self.assertIn(field_to_accessor[f] + ' budget', scanner)
                # Verify that the accessor actually reads the correct layout
                # field, not an arbitrary replacement constant.
                self.assertIn('budget.' + f, TEXT[TEXT.index('define json-budget-input-bytes ::'):TEXT.index('define decode-json-with-budget ::')])
        for code in range(60, 67):
            self.assertIn(f'| = {code}', TEXT)
        for kind in ('JsonBudgetQuoted', 'JsonBudgetNumeric', 'JsonBudgetArray', 'JsonBudgetObject'):
            self.assertIn(kind, scanner)

    def test_src_contains_actual_monad_budget_regressions(self):
        self.assertIn('  :budgets:', TEXT)
        group = TEXT.split('  :budgets:', 1)[1].split('  :budgets:', 1)[0]
        self.assertGreaterEqual(group.count('assert-eq '), 24)
        for code in ('60','61','62','63','64','65','66'):
            self.assertIn(f')) {code} "JSON', group)


class PolicyReference(unittest.TestCase):
    def test_hand_selected_cases(self):
        samples = [
            (b'null', (4, 0, 1, 0, 0, 0), None),
            (b'null', (3, 2, 2, 2, 2, 2), (3, 60)),
            (b'[[ ]]', (10, 1, 10, 10, 10, 10), (1,61)),
            (b'[null,true]', (20, 2, 2, 10, 10, 10), (6,62)),
            (b'"abc"', (10, 2, 2, 2, 10, 10), (3,63)),
            (b'1.2e3', (10, 2, 2, 10, 2, 10), (4,64)),
            (b'[1,2]', (10, 2, 3, 10, 10, 1), (3,65)),
            (b'{"a":1,"b":2}', (30, 2, 10, 10, 10, 1), (7,65)),
            (b'"\\\""', (10, 2, 2, 1, 10, 10), (2,63)),
            (b'"[{]"', (10, 0, 1, 4, 10, 0), None),
            (b'[]', (10, 1, 1, 0, 0, 0), None),
            (b'{}', (10, 1, 1, 0, 0, 0), None),
            (b'0', (10, 0, 1, 0, 1, 0), None),
            (b'{}', (10, -1, 10, 10, 10, 10), (0,66)),
        ]
        for data, limits, result in samples:
            with self.subTest(data=data, limits=limits):
                json.loads(data)
                self.assertEqual(budget_scan(data, limits), result)

    def test_random_valid_json_budget_boundaries(self):
        rng = random.Random(0xc202)
        for i in range(600):
            data = json.dumps(random_value(rng, 3), separators=(',', ':'), ensure_ascii=True).encode()
            m = all_metrics(data)
            self.assertIsNone(budget_scan(data, m), (i, data, m))
            # Each budget independently rejects one unit less than used.
            for j, used in enumerate(m):
                if used:
                    decreased = list(m)
                    decreased[j] -= 1
                    result = budget_scan(data, decreased)
                    self.assertIsNotNone(result, (i,j,data,m))
                    self.assertEqual(result[1], 60+j, (i,j,data,m,result))


if __name__ == '__main__':
    unittest.main(verbosity=2)
