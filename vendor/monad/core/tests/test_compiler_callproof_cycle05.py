"""Cycle 05 source-contract checks and independent executable test oracles.

These tests execute *Python models*, never Monad source or HOL4 proof scripts.
They test the intended call-frame and trace relations and inspect source
boundaries to detect accidental removal of compiler admission gates.
"""
from __future__ import annotations

from dataclasses import dataclass, replace
from pathlib import Path
import random
import re
import unittest

from test_compiler_closure_cycle03 import (
    I, Program, Code, Step, A, l, v, p,
    example as closure_example,
    execute_closure, execute_flat, independently_audit, to_flat,
)
from test_compiler_firstorder_cycle04 import (
    describe, independent_verify, run_first_order, example as first_example,
    FOEntry, FOProgram, Slot,
)

ROOT = Path(__file__).resolve().parents[1]
NEW_MODULES = (
    "Compiler.IR.CallABI",
    "Compiler.Proof.Closure.FreeVariables",
    "Compiler.Proof.FirstOrder.Call",
    "Compiler.Proof.FirstOrder.Symbolic",
    "Compiler.Proof.FirstOrder.Simulation",
    "Compiler.Proof.CakeML.Obligations",
    "Compiler.Test.CallProofCycle05",
)


def text(module: str) -> str:
    return (ROOT / (module.replace('.', '/') + '.mon')).read_text()


@dataclass(frozen=True)
class CallSlot:
    kind: str
    index: int
    typ: str
    operand: A


@dataclass(frozen=True)
class CallFrame:
    code: int
    owner: int
    result: int
    captures: tuple[CallSlot, ...]
    arguments: tuple[CallSlot, ...]


def resolve_frame(candidate: FOProgram, index: int) -> CallFrame:
    """Untrusted producer oracle: realize the first-order call positions."""
    call = candidate.steps[index]
    assert call.tag == 'call'
    env = next(s for s in candidate.steps if s.tag == 'make'
               and s.identity == call.closure)
    code = next(c for c in candidate.codes if c.name == call.code)
    return CallFrame(call.code, call.closure, call.identity,
        tuple(CallSlot('capture', i, 'i64', a)
              for i, a in enumerate(env.args)),
        tuple(CallSlot('argument', i, 'i64', a)
              for i, a in enumerate(call.args)))


def independent_frame_check(source: Program, first: FOProgram,
                            index: int, candidate: CallFrame) -> bool:
    """Source-directed; never calls the producer above."""
    if not independent_verify(source, first):
        return False
    if not 0 <= index < len(first.steps):
        return False
    call = first.steps[index]
    if call.tag != 'call' or call.code != candidate.code:
        return False
    if call.closure != candidate.owner or call.identity != candidate.result:
        return False
    seen = {}
    for entry in first.steps[:index]:
        if entry.tag == 'make':
            if entry.identity in seen:
                return False
            seen[entry.identity] = entry
    if call.closure not in seen:
        return False
    env = seen[call.closure]
    if env.code != call.code:
        return False
    declaration = next((c for c in source.code if c.name == call.code), None)
    if declaration is None:
        return False
    if len(candidate.captures) != len(declaration.captures):
        return False
    if len(candidate.arguments) != len(declaration.parameters):
        return False
    if any(slot != CallSlot('capture', pos, 'i64', expected)
           for pos, (slot, expected) in enumerate(zip(candidate.captures,
                                                       env.args))):
        return False
    if any(slot != CallSlot('argument', pos, 'i64', expected)
           for pos, (slot, expected) in enumerate(zip(candidate.arguments,
                                                       call.args))):
        return False
    return True


def observable_three_way(source: Program) -> tuple[tuple, tuple, tuple]:
    """Three separately written interpreter models and translation guards."""
    first = describe(source)
    flat = to_flat(source)
    if not independent_verify(source, first):
        raise AssertionError("source->first representation was not admitted")
    if not independently_audit(source, flat):
        raise AssertionError("source->runtime representation was not admitted")
    return (execute_closure(source), run_first_order(first),
            execute_flat(flat, source.result))


class ProofPortCycle05Tests(unittest.TestCase):
    def setUp(self):
        self.original = first_example(114, True)
        self.first = describe(self.original)
        self.frame = resolve_frame(self.first, 3)

    def test_declared_modules_exist_and_have_substance(self):
        for module in NEW_MODULES:
            with self.subTest(module=module):
                source = text(module)
                self.assertIn(f'module {module} where', source)
                self.assertNotIn('|||', source)
                self.assertGreater(len(source.splitlines()), 65)

    def test_runtime_pipeline_requires_call_and_simulation_gates(self):
        driver = text('Compiler.Driver.FirstOrder')
        ordered = ('verify-representation original proposed',
                   'verify-first-order-calls (audited-first-program represented)',
                   'propose-first-order-runtime',
                   'verify-closure-conversion original',
                   'verify-first-order-simulation original',
                   'compile-optimized-runtime fuel')
        positions = [driver.index(key) for key in ordered]
        self.assertEqual(positions, sorted(positions))
        self.assertIn('FirstOrderCallProofFailed', driver)
        self.assertIn('FirstOrderSimulationFailed', driver)

    def test_call_proof_does_not_import_call_frame_producer(self):
        code = text('Compiler.Proof.FirstOrder.Call')
        self.assertNotIn('import Compiler.Pass.FirstOrder.Lower', code)
        self.assertNotIn('import Compiler.Pass.Closure.Convert', code)
        for obligation in ('check-capture-slots?', 'check-argument-slots?',
                           'check-source-layout?', 'verify-call-steps'):
            self.assertIn(obligation, code)

    def test_simulation_does_not_import_first_order_lowerer(self):
        code = text('Compiler.Proof.FirstOrder.Simulation')
        self.assertNotIn('import Compiler.Pass.FirstOrder.Lower', code)
        self.assertNotIn('import Compiler.Pass.Closure.Convert', code)
        for evaluator in ('source-symbolic-observation',
                          'first-symbolic-observation',
                          'runtime-symbolic-observation'):
            self.assertIn(evaluator, code)

    def test_proof_port_is_truthful_about_missing_machine_theorems(self):
        code = text('Compiler.Proof.CakeML.Obligations')
        self.assertIn('family-maturity ClosureToBVL = CheckedModel', code)
        self.assertIn('family-maturity BVLToBVI = CheckedModel', code)
        self.assertIn('KernelCertified', code)
        self.assertNotIn('family-maturity ClosureToBVL = KernelCertified', code)

    def test_native_canaries_have_accepted_and_rejected_examples(self):
        native = text('Compiler.Test.CallProofCycle05')
        for name in ('clock-free-formals-bound?',
                     'clock-call-frame-sound?', 'clock-forged-frame-rejected?',
                     'clock-forged-code-rejected?', 'clock-first-simulation?',
                     'clock-forged-runtime-rejected?',
                     'clock-native-theorem-not-claimed?'):
            self.assertIn(name, native)

    def test_call_frame_model_accepts_valid_source(self):
        self.assertTrue(independent_frame_check(self.original, self.first,
                                                3, self.frame))

    def test_wrong_call_role_rejected(self):
        bad = replace(self.frame, captures=(replace(self.frame.captures[0],
                                                   kind='argument'),))
        self.assertFalse(independent_frame_check(self.original, self.first, 3, bad))

    def test_wrong_call_position_rejected(self):
        bad = replace(self.frame, captures=(replace(self.frame.captures[0],
                                                   index=1),))
        self.assertFalse(independent_frame_check(self.original, self.first, 3, bad))

    def test_wrong_call_type_rejected(self):
        bad = replace(self.frame, captures=(replace(self.frame.captures[0],
                                                   typ='ptr'),))
        self.assertFalse(independent_frame_check(self.original, self.first, 3, bad))

    def test_wrong_call_operand_rejected(self):
        bad = replace(self.frame, arguments=(replace(self.frame.arguments[0],
                                                     operand=l(999)),))
        self.assertFalse(independent_frame_check(self.original, self.first, 3, bad))

    def test_wrong_code_label_rejected(self):
        self.assertFalse(independent_frame_check(self.original, self.first, 3,
                         replace(self.frame, code=999)))

    def test_wrong_environment_owner_rejected(self):
        self.assertFalse(independent_frame_check(self.original, self.first, 3,
                         replace(self.frame, owner=999)))

    def test_wrong_result_owner_rejected(self):
        self.assertFalse(independent_frame_check(self.original, self.first, 3,
                         replace(self.frame, result=999)))

    def test_invalid_call_site_rejected(self):
        self.assertFalse(independent_frame_check(self.original, self.first, 1,
                                                 self.frame))

    def test_2400_randomized_three_way_observations(self):
        for seed in range(2400):
            program = closure_example(random.Random(seed * 17 + 9),
                         with_effects=seed % 3 != 0,
                         count=1 + seed % 7)
            with self.subTest(seed=seed):
                source, intermediate, lowered = observable_three_way(program)
                self.assertEqual(source, intermediate)
                self.assertEqual(intermediate, lowered)
                first = describe(program)
                for index, entry in enumerate(first.steps):
                    if entry.tag == 'call':
                        frame = resolve_frame(first, index)
                        self.assertTrue(independent_frame_check(program, first,
                                                               index, frame))

    def test_900_randomized_complex_body_observations(self):
        for seed in range(900):
            program = first_example(seed * 29 + 30, seed % 2 == 1)
            with self.subTest(seed=seed):
                a, b, c = observable_three_way(program)
                self.assertEqual(a, b)
                self.assertEqual(b, c)

    def test_dropped_effect_is_observationally_visible(self):
        source = closure_example(random.Random(22), with_effects=True,
                                 count=4)
        original = execute_flat(to_flat(source), source.result)
        corrupted = tuple(i for i in to_flat(source) if not i.foreign)
        self.assertFalse(independently_audit(source, corrupted))
        self.assertGreater(len(original[1]), 0)

    def test_environment_provenance_is_checked_before_execution(self):
        first = self.first
        bad_steps = list(first.steps)
        bad_steps[3] = replace(bad_steps[3], code=91)
        bad = replace(first, steps=tuple(bad_steps))
        self.assertFalse(independent_verify(self.original, bad))
        self.assertFalse(independent_frame_check(self.original, bad, 3,
                                                 self.frame))


if __name__ == '__main__':
    unittest.main()
