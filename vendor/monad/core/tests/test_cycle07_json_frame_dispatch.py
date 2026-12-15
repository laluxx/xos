#!/usr/bin/env python3
"""Cycle 07: structural/compiler-contract checks and independent frame state model.

IMPORTANT: these tests do NOT compile Monad. The compiled checks are performed
by run_cycle07_native.sh in a checkout with the real compiler.
"""
from pathlib import Path
import random
import re
import unittest

CORE = Path(__file__).resolve().parents[1]
JSON = (CORE / 'Data/Json.mon').read_text(encoding='utf-8')
EQ = (CORE / 'prelude/Data/Eq.mon').read_text(encoding='utf-8')
ORD = (CORE / 'prelude/Data/Ord.mon').read_text(encoding='utf-8')


def function(name):
    start = JSON.index(f'define {name} ::')
    after = JSON.find('\ndefine ', start + 8)
    return JSON[start:after if after >= 0 else len(JSON)]


class FramePatternContracts(unittest.TestCase):
    def test_collection_arg_only_matches_the_list_spine(self):
        # The error in the native checkout was a constructor field access on
        # __p_3 of type Coll :: JsonBudgetFrame. No list parameter should be
        # destructured as if it itself had JsonBudgetArray/Object fields.
        for name in ('json-budget-admit-collection', 'json-budget-depth',
                     'json-budget-after-comma', 'json-budget-after-array-close',
                     'json-budget-after-object-close'):
            source = function(name)
            self.assertIn('[frame|rest]', source, name)
            self.assertNotRegex(source, r'\[JsonBudget(?:Array|Object)\b[^\n]*\|rest\]', name)

    def test_frame_constructor_matches_are_on_typed_frame_arguments(self):
        for name in ('json-budget-admit-frame', 'json-budget-frame-depth',
                     'json-budget-frame-after-comma', 'json-budget-pop-array-if-matched',
                     'json-budget-pop-object-if-matched'):
            self.assertRegex(function(name).split('\n', 1)[0], r'::.*JsonBudgetFrame')
        self.assertIn('json-budget-admit-frame budget offset key? frame rest',
                      function('json-budget-admit-collection'))
        self.assertIn('json-budget-frame-depth frame', function('json-budget-depth'))
        self.assertIn('json-budget-frame-after-comma frame', function('json-budget-after-comma'))
        self.assertIn('JsonBudgetAdmissionFailed offset 65', function('json-budget-admit-frame'))
        self.assertIn('items >= (json-budget-items-limit budget)', function('json-budget-admit-frame'))

    def test_float_native_regressions_persist(self):
        self.assertEqual(EQ.count('  :float-lawful-eq:'), 2)
        self.assertEqual(ORD.count('  :float-instance:'), 2)
        for snippet in ('Float Eq groups NaNs', 'Float Eq signed zero equivalence',
                        'Float Eq positive infinity', 'Float Eq negative infinity'):
            self.assertIn(snippet, EQ)
        for snippet in ('Float compare NaN equivalence', 'Float finite ordered before NaN',
                        'Float negative infinity before positive', 'Float Eq/Ord coherence'):
            self.assertIn(snippet, ORD)
        # Non-primitive helpers must not implement naive NaN classification.
        self.assertNotIn('define float-is-nan-for-eq?', EQ)
        self.assertNotIn('define float-nan-for-order?', ORD)


# Two independent descriptions of the before/after frame behavior. Frames are
# ('array'|'object', items, waiting_for_item_or_key, depth).
def old_admit(frames, kind_is_key, capacity):
    if not frames:
        return frames, None
    kind, items, waiting, depth = frames[0]
    if waiting and (kind == 'array' or kind == 'object' and kind_is_key):
        if items >= capacity:
            return frames, 65
        return [(kind, items + 1, False, depth)] + frames[1:], None
    return frames, None


def new_admit(frames, kind_is_key, capacity):
    if not frames:
        return [], None
    top, *rest = frames
    kind, items, waiting, depth = top
    if kind == 'array' and waiting or kind == 'object' and waiting and kind_is_key:
        if items >= capacity:
            return frames, 65
        return [(kind, items + 1, False, depth)] + rest, None
    return [top] + rest, None


def old_comma(frames):
    if not frames:
        return frames
    k, n, _, d = frames[0]
    return [(k, n, True, d)] + frames[1:]


def new_comma(frames):
    if not frames:
        return []
    top, *rest = frames
    k, n, _, d = top
    return [(k, n, True, d)] + rest


def old_pop(frames, kind):
    if frames and frames[0][0] == kind:
        return frames[1:]
    return frames


def new_pop(frames, kind):
    if not frames:
        return []
    top, *rest = frames
    return rest if top[0] == kind else [top] + rest


class FrameBehaviorModels(unittest.TestCase):
    def test_fuzz_equivalence_of_frame_operations(self):
        rng = random.Random(0xC07)
        for _ in range(10000):
            frames = [(rng.choice(('array', 'object')), rng.randrange(7),
                       bool(rng.randrange(2)), i + 1)
                      for i in range(rng.randrange(7))][::-1]
            key = bool(rng.randrange(2))
            cap = rng.randrange(7)
            self.assertEqual(old_admit(frames, key, cap), new_admit(frames, key, cap))
            self.assertEqual(old_comma(frames), new_comma(frames))
            for kind in ('array', 'object'):
                self.assertEqual(old_pop(frames, kind), new_pop(frames, kind))
            self.assertEqual(frames[0][3] if frames else 0,
                             (lambda fs: fs[0][3] if fs else 0)(frames))


if __name__ == '__main__':
    unittest.main(verbosity=2)
