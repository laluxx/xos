#!/usr/bin/env python3
"""Cycle 05: independent, replayable JSON differential vectors + optional native probe.

The Python reference and source-contract tests run without Monad. To execute
*real* native acceptance, provide MONAD_JSON_PROBE=/path/to/compiled-probe.
The probe speaks the JSON-lines protocol documented in core/CYCLE_05.org.
No Python reference result should be described as execution of Monad.
"""

import json
import os
from pathlib import Path
import random
import shlex
import subprocess
import unittest

from test_cycle02_json_budget import all_metrics, budget_scan

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "Data" / "Json.mon").read_text(encoding="utf-8")


class DecimalLexeme:
    def __init__(self, source, integer):
        self.source, self.integer = source, integer


class ObjectPairs:
    def __init__(self, pairs):
        self.pairs = pairs


def normalize(value):
    """Normalize independently parsed JSON to the agreed native probe shape."""
    if value is None:
        return {"tag": "null"}
    if isinstance(value, bool):
        return {"tag": "bool", "value": value}
    if isinstance(value, DecimalLexeme):
        if value.integer and -(1 << 63) <= int(value.source) <= (1 << 63) - 1:
            return {"tag": "integer", "value": str(int(value.source))}
        return {"tag": "number", "lexeme": value.source}
    if isinstance(value, str):
        return {"tag": "string", "value": value}
    if isinstance(value, list):
        return {"tag": "array", "items": [normalize(v) for v in value]}
    if isinstance(value, ObjectPairs):
        return {"tag": "object", "members": [[k, normalize(v)] for k, v in value.pairs]}
    raise TypeError(f"unexpected oracle type: {type(value)}")


def parse_exact(document):
    return json.loads(document.decode("utf-8", "strict"),
                      parse_int=lambda x: DecimalLexeme(x, True),
                      parse_float=lambda x: DecimalLexeme(x, False),
                      parse_constant=lambda x: (_ for _ in ()).throw(ValueError(x)),
                      object_pairs_hook=ObjectPairs)


def case(case_id, payload, budget=None, *, malformed=False):
    request = {"id": case_id, "operation": "decode-json", "bytes_hex": payload.hex()}
    if budget is not None:
        request["operation"] = "decode-json-with-budget"
        request["budget"] = dict(zip(("input-bytes", "nesting", "tokens", "string-bytes",
                                      "number-digits", "collection-items"), budget))
    if malformed:
        # Grammar failures have implementation-specific offsets/codes; require
        # rejection without pretending that Python's diagnostics match Monad's.
        return request, {"ok": False}
    if budget is not None:
        rejection = budget_scan(payload, budget)
        if rejection is not None:
            return request, {"ok": False, "offset": rejection[0], "code": rejection[1]}
    return request, {"ok": True, "value": normalize(parse_exact(payload))}


def random_value(rng, depth):
    if depth and rng.randrange(3) == 0:
        if rng.randrange(2):
            return [random_value(rng, depth - 1) for _ in range(rng.randrange(6))]
        return {f"key{i}": random_value(rng, depth - 1) for i in range(rng.randrange(6))}
    return rng.choice([None, True, False, 0, -(1 << 63), (1 << 63) + 1,
                       rng.randrange(-100000, 100000), "", "λ", "🙂", "\\\"", "\x00"])


def build_vectors():
    """Fixed-seed corpus; no external input or network access required."""
    rng = random.Random(0xC0505)
    valid = [
        b'null', b'true', b'false', b'0', b'-0', b'-9223372036854775808',
        b'9223372036854775807', b'9223372036854775808',
        b'-9223372036854775809', b'1.0', b'1e1000',
        b'[]', b'{}', b'[1,2,3]', b'{"z":1,"a":2}',
        b'{"a":1,"a":2}', b'{"one":[],"two":{"nested":false}}',
        b'"\\uD83D\\uDE42"', b'"\\u03bb"', b'"\\\\\\\""',
        '"λ🙂"'.encode(), b' [ null , true , 3 ] ',
        b' \t\n\rnull\r\n ', b'""', b'"a"', b'"\\n"',
    ]
    for _ in range(250):
        value = random_value(rng, 4)
        valid.append(json.dumps(value, ensure_ascii=bool(rng.randrange(2)),
                                separators=(',', ':')).encode('utf-8'))
    vectors = []
    for i, data in enumerate(valid):
        vectors.append(case(f"valid-{i:04d}", data))
        metrics = all_metrics(data)
        vectors.append(case(f"exact-{i:04d}", data, metrics))
        for budget_index, used in enumerate(metrics):
            if used:
                limit = list(metrics)
                limit[budget_index] -= 1
                vectors.append(case(f"under-{i:04d}-{budget_index}", data, limit))
    invalid = [b'', b' ', b'NaN', b'Infinity', b'+1', b'01', b'-', b'1e', b'1.',
               b'nullx', b'true false', b'[,]', b'[1,]', b'{"x":}',
               b'{"x":1,}', b'{x:1}', b'"\\uD800"', b'"\\uDC00"',
               b'"\\uD800x"', b'"\\u0000', b'"\xff"', b'"\xc0\x80"',
               b'"\xed\xa0\x80"', b'"\x00"', b'null\x0b', b'\x0cnull',
               b'[1 2]', b'{"x" 1}', b'[true,,false]', b'"\\z"']
    for i, data in enumerate(invalid):
        # Some UTF-8/surrogate policy differences are intentional; these
        # fixtures follow Monad's stricter well-formed Unicode contract.
        vectors.append(case(f"invalid-{i:04d}", data, malformed=True))
    return vectors


def assert_probe_matches(test, requests, expected, observed):
    test.assertEqual(len(observed), len(requests), "probe output count")
    for index, (request, outcome, actual) in enumerate(zip(requests, expected, observed)):
        test.assertIsInstance(actual, dict, (index, request))
        test.assertEqual(actual.get("id"), request["id"], (index, request))
        test.assertEqual(actual.get("ok"), outcome["ok"], (index, request, actual))
        if outcome["ok"]:
            test.assertEqual(actual.get("value"), outcome["value"], (index, request, actual))
        else:
            for field in ("code", "offset"):
                if field in outcome:
                    test.assertEqual(actual.get(field), outcome[field],
                                     (index, request, actual))


class Cycle05SourceContract(unittest.TestCase):
    def test_objects_reverse_once_at_boundary(self):
        self.assertIn('reversed offset -> Parsed (JsonObject (reverse reversed)) offset True', SOURCE)
        self.assertIn('members offset [0x7d|rest] -> json-object-reply members (offset + 1)', SOURCE)
        self.assertIn('key value members -> __rt_prepend (Member key value) members', SOURCE)
        self.assertIn('offset [0x7d|rest] -> Parsed (JsonObject (list)) (offset + 1) True', SOURCE)

    def test_safe_first_object_key_accessor(self):
        self.assertIn('json-first-object-key-or', SOURCE)
        self.assertIn('fallback [JsonObject members] -> json-first-member-key-or fallback members', SOURCE)
        self.assertIn('fallback [] -> fallback', SOURCE)
        self.assertIn('fallback [member|rest] -> json-member-key member', SOURCE)
        self.assertIn('[Member key value] -> key', SOURCE)
        section = SOURCE.split('  :object-order:', 1)[1].split('  :object-order:', 1)[0]
        self.assertGreaterEqual(section.count('assert-eq '), 5)

    def test_strict_whitespace_regressions_exist(self):
        section = SOURCE.split('  :strict-json:', 1)[1].split('  :strict-json:', 1)[0]
        self.assertGreaterEqual(section.count('assert-eq '), 6)
        for text in ('forbids vertical tab', 'forbids form feed', 'UTF-8 bytes'):
            self.assertIn(text, section)

    def test_duplicate_key_oracle_retains_encounter_order(self):
        result = normalize(parse_exact(b'{"z":1,"a":2,"z":3}'))
        self.assertEqual([p[0] for p in result['members']], ['z', 'a', 'z'])
        self.assertEqual([p[1]['value'] for p in result['members']], ['1', '2', '3'])

    def test_deterministic_corpus_and_limits(self):
        corpus = build_vectors()
        self.assertGreater(len(corpus), 1000)
        self.assertEqual(corpus, build_vectors())
        self.assertTrue(any(v[0]['id'].startswith('invalid-') for v in corpus))
        self.assertTrue(any(v[1].get('code') == 65 for v in corpus))
        self.assertTrue(any(v[1].get('code') == 61 for v in corpus))

    def test_python_oracle_accepts_valid_cases_and_rejects_invalid(self):
        corpus = build_vectors()
        for request, expected in corpus:
            if request['id'].startswith('valid-'):
                self.assertTrue(expected['ok'], request)
            if request['id'].startswith('invalid-'):
                self.assertFalse(expected['ok'], request)

    def test_native_probe_if_available(self):
        command = os.environ.get('MONAD_JSON_PROBE')
        if not command:
            self.skipTest('No MONAD_JSON_PROBE provided; native acceptance NOT executed')
        vectors = build_vectors()
        requests = [r for r, _ in vectors]
        expected = [e for _, e in vectors]
        input_lines = ''.join(json.dumps(r, separators=(',', ':')) + '\n' for r in requests)
        try:
            process = subprocess.run(shlex.split(command), input=input_lines,
                                     text=True, stdout=subprocess.PIPE,
                                     stderr=subprocess.PIPE, timeout=60,
                                     check=False)
        except (OSError, subprocess.TimeoutExpired) as exc:
            self.fail(f'native probe unavailable or hung: {exc}')
        self.assertEqual(process.returncode, 0, process.stderr[-4000:])
        try:
            outputs = [json.loads(line) for line in process.stdout.splitlines()]
        except json.JSONDecodeError as exc:
            self.fail(f'native probe emitted invalid JSONL: {exc}')
        assert_probe_matches(self, requests, expected, outputs)


if __name__ == '__main__':
    unittest.main(verbosity=2)
