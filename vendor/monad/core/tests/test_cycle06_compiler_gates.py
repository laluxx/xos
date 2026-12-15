#!/usr/bin/env python3
"""Compiler-gate regressions. STATIC checks only, not Monad acceptance."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
EQ = (ROOT / "prelude/Data/Eq.mon").read_text()
ORD = (ROOT / "prelude/Data/Ord.mon").read_text()
JSON = (ROOT / "Data/Json.mon").read_text()


class CompilerGateContracts(unittest.TestCase):
    def test_float_primitive_instances_own_all_nan_guards(self):
        self.assertNotIn('define float-is-nan-for-eq?', EQ)
        self.assertNotIn('define float-nan-for-order?', ORD)
        eq_instance = EQ.split('instance Eq Float', 1)[1].split('tests', 1)[0]
        ord_instance = ORD.split('instance Ord Float', 1)[1].split('method negate-for-comparing', 1)[0]
        self.assertIn('(not? (= x x))', eq_instance)
        self.assertIn('(not? (= y y))', eq_instance)
        self.assertIn('not? (<= x x)', ord_instance)
        self.assertIn('not? (<= y y)', ord_instance)

    def test_outer_sum_inner_collection_matched_separately(self):
        for nested in ('[JsonArray []]', '[JsonArray [first|rest]]',
                       '[JsonObject []]', '[JsonObject [Member'):
            self.assertNotIn(nested, JSON)
        for function in ('json-first-array-member-count-or',
                         'json-first-member-key-or', 'json-member-key'):
            self.assertRegex(JSON, r'(?m)^define ' + re.escape(function) + r' ::')

    def test_budget_projections_are_typed_and_wired(self):
        for field, accessor in [('input-bytes', 'json-budget-input-bytes'),
                                ('nesting', 'json-budget-nesting-limit'),
                                ('tokens', 'json-budget-token-limit'),
                                ('string-bytes', 'json-budget-string-limit'),
                                ('number-digits', 'json-budget-digit-limit'),
                                ('collection-items', 'json-budget-items-limit')]:
            self.assertIn(f'define {accessor} :: ParserBudget -> Int\n  budget -> budget.{field}', JSON)
            start = JSON.index('define decode-json-with-budget ::')
            end = JSON.index('define decode-json-unchecked ::')
            self.assertIn(accessor + ' budget', JSON[start:end])
            self.assertNotIn('budget.' + field, JSON[start:end])

    def test_entire_duplicate_key_order_is_asserted(self):
        for index in range(4):
            self.assertIn(f'(json-object-member-key-at-or {index} "missing"', JSON)
        self.assertIn('JSON full-order: duplicate key retained at last index', JSON)
        self.assertIn('index < 0 -> fallback', JSON)


if __name__ == '__main__':
    unittest.main(verbosity=2)
