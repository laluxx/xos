"""Cycle 15: structural proof navigation oracle and source integrity checks.

The Python model tests path traversal and edit isolation independently. The
source checks guard the Monad implementation's intended trust boundary. They
do NOT type-check dependent Monad constructors or certify the native kernel.
"""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
from random import Random
import re
import unittest

CORE = Path(__file__).resolve().parents[1]
SRC = (CORE / 'Logic/Derivation/Navigation.mon').read_text(encoding='utf-8')
SESSION = (CORE / 'Logic/Derivation/Session.mon').read_text(encoding='utf-8')


@dataclass(frozen=True)
class Open:
    judgment: str


@dataclass(frozen=True)
class Exact:
    judgment: str


@dataclass(frozen=True)
class Plus:
    left: object
    right: object


@dataclass(frozen=True)
class Lambda:
    body: object


@dataclass(frozen=True)
class Application:
    function: object
    argument: object


def children(tree):
    if isinstance(tree, Plus):
        return [('left', tree.left), ('right', tree.right)]
    if isinstance(tree, Lambda):
        return [('body', tree.body)]
    if isinstance(tree, Application):
        return [('function', tree.function), ('argument', tree.argument)]
    return []


def paths(tree, root=()):
    if isinstance(tree, Open):
        return [root]
    if isinstance(tree, Exact):
        return []
    return [path for name, child in children(tree)
            for path in paths(child, root + (name,))]


def focus(tree, path):
    if not path:
        return tree.judgment if isinstance(tree, Open) else None
    for name, child in children(tree):
        if name == path[0]:
            return focus(child, path[1:])
    return None


def solve(tree, path, fuel, discovered):
    """A failed or stale edit is inert; a plan can only close a located hole."""
    if fuel <= 0:
        return tree
    if not path:
        return Exact(tree.judgment) if isinstance(tree, Open) and discovered else tree
    if isinstance(tree, Plus):
        if path[0] == 'left':
            return Plus(solve(tree.left, path[1:], fuel, discovered), tree.right)
        if path[0] == 'right':
            return Plus(tree.left, solve(tree.right, path[1:], fuel, discovered))
    if isinstance(tree, Lambda) and path[0] == 'body':
        return Lambda(solve(tree.body, path[1:], fuel, discovered))
    if isinstance(tree, Application):
        if path[0] == 'function':
            return Application(solve(tree.function, path[1:], fuel, discovered), tree.argument)
        if path[0] == 'argument':
            return Application(tree.function, solve(tree.argument, path[1:], fuel, discovered))
    return tree


class NavigationReferenceTests(unittest.TestCase):
    def setUp(self):
        self.tree = Lambda(Plus(Open('left : Int'), Application(
            Exact('closed : Int -> Int'), Open('argument : Int'))))
        self.left = ('body', 'left')
        self.argument = ('body', 'right', 'argument')

    def test_enumerates_only_open_leaves_in_source_order(self):
        self.assertEqual(paths(self.tree), [self.left, self.argument])

    def test_root_hole_focus(self):
        self.assertEqual(focus(Open('root : Int'), ()), 'root : Int')

    def test_closed_root_is_not_a_hole(self):
        self.assertIsNone(focus(Exact('root : Int'), ()))
        self.assertIsNone(focus(self.tree, ()))

    def test_focus_preserves_exact_requested_judgment(self):
        self.assertEqual(focus(self.tree, self.argument), 'argument : Int')
        self.assertEqual(focus(self.tree, self.left), 'left : Int')

    def test_wrong_branch_and_parent_paths_fail_closed(self):
        for path in (('left',), ('body', 'function'),
                     ('body', 'right', 'function'),
                     ('body', 'left', 'body'),
                     ('body', 'right', 'argument', 'left')):
            self.assertIsNone(focus(self.tree, path))

    def test_zero_and_negative_fuel_do_nothing(self):
        for fuel in (0, -1, -99):
            self.assertEqual(solve(self.tree, self.left, fuel, True), self.tree)

    def test_exhausted_search_leaves_tree_unchanged(self):
        self.assertEqual(solve(self.tree, self.left, 16, False), self.tree)

    def test_success_only_changes_one_target_hole(self):
        after = solve(self.tree, self.left, 16, True)
        self.assertEqual(paths(after), [self.argument])
        self.assertEqual(focus(after, self.argument), 'argument : Int')
        self.assertIsNone(focus(after, self.left))
        self.assertEqual(after.body.right, self.tree.body.right)

    def test_stale_and_malformed_edits_are_inert(self):
        after = solve(self.tree, self.left, 16, True)
        for path in (self.left, (), ('body', 'invalid'),
                     ('body', 'right', 'function')):
            self.assertEqual(solve(after, path, 16, True), after)

    def test_revising_snapshot_does_not_change_original(self):
        before = self.tree
        after = solve(before, self.left, 16, True)
        self.assertEqual(paths(before), [self.left, self.argument])
        self.assertNotEqual(paths(after), paths(before))

    def test_randomized_deterministic_enumeration_and_isolation(self):
        rng = Random(15005)
        def tree(depth, index):
            if depth == 0:
                return Open(str(index)) if rng.randrange(4) else Exact(str(index))
            kind = rng.randrange(5)
            if kind == 0: return Open(str(index))
            if kind == 1: return Exact(str(index))
            if kind == 2: return Lambda(tree(depth-1, index*2))
            if kind == 3: return Plus(tree(depth-1, index*2), tree(depth-1, index*2+1))
            return Application(tree(depth-1, index*2), tree(depth-1, index*2+1))
        for _ in range(300):
            t = tree(5, 1)
            before = paths(t)
            self.assertEqual(len(before), len(set(before)))
            for p in before:
                self.assertIsNotNone(focus(t, p))
                edited = solve(t, p, 10, True)
                self.assertEqual(paths(edited), [q for q in before if q != p])
                for q in before:
                    if q != p:
                        self.assertEqual(focus(edited, q), focus(t, q))

    def test_source_has_the_six_shared_path_constructors(self):
        for name in ('ThisGoal', 'LeftOperand', 'RightOperand',
                     'LambdaBody', 'FunctionTerm', 'ArgumentTerm'):
            with self.subTest(constructor=name):
                self.assertRegex(SRC, rf'(?m)^  {name} : GoalPath(?: -> GoalPath)?$')
                self.assertIn(name, SESSION)
        self.assertIn('GoalFocus?', SRC)
        self.assertIn('Focused : (gamma : Scope)', SRC)

    def test_source_traverses_every_refinement_constructor(self):
        body = SRC.split('method goal-paths ::', 1)[1].split(';;; Read-only focus:', 1)[0]
        for constructor in ('OpenGoal', 'ExactGoal', 'RefinePlus',
                            'RefineLambda', 'RefineApplication'):
            self.assertIn(constructor, body)
        self.assertIn('StepLeft', body)
        self.assertIn('StepRight', body)
        self.assertIn('StepBody', body)
        self.assertIn('StepFunction', body)
        self.assertIn('StepArgument', body)

    def test_source_search_is_typed_and_bounded(self):
        body = SRC.split('method solve-at ::', 1)[1].split(';;; Executable-paper laws', 1)[0]
        self.assertIn('fuel <= 0 -> state', body)
        self.assertIn('discover-plan tel gamma expression ty fuel', body)
        self.assertIn('| PlanFound plan -> ExactGoal plan', body)
        self.assertIn('  state _ _ -> state', body)
        for prohibited in ('unsafe-cast', 'assume-axiom', 'trust-me', ' : Proof'):
            self.assertNotIn(prohibited, body)

    def test_navigation_is_not_a_trusted_kernel_dependency(self):
        # Navigation may call the admissible search, never the inverse.
        import re
        for name in ('Indexed', 'Judgment', 'Admissibility', 'ConcreteSearch', 'Refinement'):
            self.assertNotIn('import Logic.Derivation.Navigation',
                             (CORE / f'Logic/Derivation/{name}.mon').read_text())
        self.assertIn('import Logic.Derivation.Navigation', SESSION)


if __name__ == '__main__':
    unittest.main()
