"""Cycle 04: independent first-order representation and operational checks.

These Python models test the intended semantics and the actual Monad source
wiring. They do NOT typecheck or execute Monad, nor prove a CakeML theorem.
The semantic oracle executes lexical closures directly; the first-order model
uses reified environments and code labels; the existing Cycle 03 oracle
independently audits flattened RuntimeHIR transformations.
"""
from __future__ import annotations

from dataclasses import dataclass, replace
from pathlib import Path
import random
import re
import unittest

from test_compiler_closure_cycle03 import (
    A, I, Code, Step, Program, l, v, p, w64, perform, foreign,
    execute_closure, independently_audit, to_flat,
)

ROOT = Path(__file__).resolve().parents[1]
MODULES = (
    'Compiler.IR.FirstOrder',
    'Compiler.Analysis.FirstOrder.Scope',
    'Compiler.Pass.Closure.Represent',
    'Compiler.Pass.Closure.RepresentAudit',
    'Compiler.Pass.FirstOrder.Lower',
    'Compiler.Driver.FirstOrder',
    'Compiler.Driver.Closure',
    'Compiler.Driver.Pipeline',
    'Compiler.Test.FirstOrderCycle04',
)


def mon(name: str) -> str:
    return (ROOT / (name.replace('.', '/') + '.mon')).read_text()


@dataclass(frozen=True)
class Slot:
    index: int
    offset: int
    typ: str


@dataclass(frozen=True)
class Layout:
    code: int
    captures: tuple[Slot, ...]
    arguments: tuple[str, ...]
    result: str


@dataclass(frozen=True)
class FOEntry:
    tag: str
    identity: int
    code: int | str
    args: tuple[A, ...]
    closure: int | None = None


@dataclass(frozen=True)
class FOProgram:
    layouts: tuple[Layout, ...]
    codes: tuple[Code, ...]
    steps: tuple[FOEntry, ...]
    result: A


def describe(program: Program) -> FOProgram:
    """Producer: a simple first-order closure representation construction."""
    layouts = tuple(Layout(c.name,
                           tuple(Slot(j, 8*j, 'i64')
                                 for j in range(len(c.captures))),
                           ('i64',)*len(c.parameters), 'i64')
                    for c in program.code)
    codes = tuple(program.code)
    steps: list[FOEntry] = []
    owned: dict[int, int] = {}
    for step in program.steps:
        if step.tag == 'closure':
            steps.append(FOEntry('make', step.identity, step.code_or_op,
                                 step.args))
            owned[step.identity] = step.code_or_op
        elif step.tag == 'invoke':
            steps.append(FOEntry('call', step.identity,
                                 owned[step.code_or_op], step.args,
                                 step.code_or_op))
        else:
            steps.append(FOEntry(step.tag, step.identity,
                                 step.code_or_op, step.args))
    return FOProgram(layouts, codes, tuple(steps), program.result)


def independent_verify(program: Program, candidate: FOProgram) -> bool:
    """Validator: reconstructs each expected field, code, step from source.

    Deliberately does not call describe() or compare a produced FOProgram.
    Also checks temporal closure lookup and disjoint word names.
    """
    if len(candidate.codes) != len(program.code):
        return False
    if len(candidate.layouts) != len(program.code):
        return False
    if len(candidate.steps) != len(program.steps):
        return False
    if candidate.result != program.result:
        return False
    for original, new_code, layout in zip(program.code, candidate.codes,
                                           candidate.layouts):
        if original != new_code or original.name != layout.code:
            return False
        if len(original.captures) != len(layout.captures):
            return False
        if len(original.parameters) != len(layout.arguments):
            return False
        if any(slot != Slot(i, 8*i, 'i64')
               for i, slot in enumerate(layout.captures)):
            return False
        if layout.arguments != ('i64',)*len(original.parameters):
            return False
        if layout.result != 'i64':
            return False
    seen_env: dict[int, int] = {}
    seen_locals = set()
    for original, actual in zip(program.steps, candidate.steps):
        if original.tag == 'closure':
            if actual != FOEntry('make', original.identity,
                                 original.code_or_op, original.args):
                return False
            if original.identity in seen_env:
                return False
            seen_env[original.identity] = original.code_or_op
        elif original.tag == 'invoke':
            if original.code_or_op not in seen_env:
                return False
            if actual != FOEntry('call', original.identity,
                                 seen_env[original.code_or_op],
                                 original.args, original.code_or_op):
                return False
        else:
            if actual != FOEntry(original.tag, original.identity,
                                 original.code_or_op, original.args):
                return False
        if original.tag != 'closure':
            if original.identity in seen_locals:
                return False
            seen_locals.add(original.identity)
    return True


def run_first_order(candidate: FOProgram) -> tuple[int, tuple]:
    """A separate evaluator for the first-order representation.

    Environment payloads are read at MakeEnvironment, not at Call.
    ExecuteWord effects are executed in the same sequence as each source
    instruction; there is no FFI speculation or memoization.
    """
    code = {d.name: d for d in candidate.codes}
    local: dict[int, int] = {}
    records: dict[int, tuple[int, tuple[int, ...]]] = {}
    effects: list[tuple] = []

    def load(atom: A, frame: dict[int, int], args: dict[int, int]) -> int:
        if atom.kind == 'literal':
            return atom.n
        if atom.kind == 'param':
            return args[atom.n]
        return frame[atom.n]

    for step in candidate.steps:
        actual = tuple(load(a, local, {}) for a in step.args)
        if step.tag == 'make':
            records[step.identity] = (step.code, actual)
        elif step.tag == 'call':
            label, captures = records[step.closure]
            if label != step.code:
                raise ValueError('forged first-order code label')
            declaration = code[label]
            params = dict(zip(declaration.captures + declaration.parameters,
                              captures + actual))
            frame = {}
            for instr in declaration.body:
                arguments = tuple(load(a, frame, params) for a in instr.args)
                frame[instr.out] = (foreign(instr.op, arguments, effects)
                    if instr.foreign else perform(instr.op, arguments))
            local[step.identity] = load(declaration.returns, frame, params)
        elif step.tag == 'primitive':
            local[step.identity] = perform(step.code, actual)
        elif step.tag == 'foreign':
            local[step.identity] = foreign(step.code, actual, effects)
        else:
            raise AssertionError(step)
    return load(candidate.result, local, {}), tuple(effects)


def example(seed: int, extra: bool = False) -> Program:
    rng = random.Random(seed)
    body = (I(20, 'Add', (p(10), p(11))),
            I(21, 'clock', (v(20),), True),
            I(22, 'BitXor', (v(21), p(10))),
            I(23, 'Sub', (v(22), p(11))))
    code = Code(40, (10,), (11,), body, v(23))
    start = rng.randint(-2**32, 2**32)
    other = rng.randint(-2**32, 2**32)
    steps = [Step('primitive', 1, 'Copy', (l(start),)),
             Step('closure', 70, 40, (v(1),)),
             Step('primitive', 2, 'Copy', (l(other),)),
             Step('invoke', 3, 70, (v(2),))]
    final = v(3)
    if extra:
        steps.extend([Step('invoke', 4, 70, (l(rng.randint(-100, 100)),)),
                      Step('primitive', 5, 'Add', (v(3), v(4)))])
        final = v(5)
    return Program((code,), tuple(steps), final)


class FirstOrderCycle04Tests(unittest.TestCase):
    def setUp(self):
        self.sample = example(16, True)
        self.encoded = describe(self.sample)

    def test_reference_lexical_evaluation(self):
        self.assertEqual(execute_closure(self.sample),
                         run_first_order(self.encoded))

    def test_normal_form_is_independently_audited(self):
        self.assertTrue(independent_verify(self.sample, self.encoded))

    def test_flat_backend_translation_still_audited(self):
        self.assertTrue(independently_audit(self.sample, to_flat(self.sample)))

    def test_2000_randomized_source_operational_equivalences(self):
        for seed in range(2000):
            src = example(seed, seed % 2 == 1)
            intermediate = describe(src)
            with self.subTest(seed=seed):
                self.assertTrue(independent_verify(src, intermediate))
                self.assertEqual(execute_closure(src),
                                 run_first_order(intermediate))
                self.assertTrue(independently_audit(src, to_flat(src)))

    def test_changed_code_body_rejected(self):
        code = self.encoded.codes[0]
        altered = replace(code, body=code.body[:-1])
        self.assertFalse(independent_verify(self.sample, replace(
            self.encoded, codes=(altered,))))

    def test_forged_slot_byte_offset_rejected(self):
        layout = self.encoded.layouts[0]
        corrupted = replace(layout, captures=(Slot(0, 16, 'i64'),))
        self.assertFalse(independent_verify(self.sample, replace(
            self.encoded, layouts=(corrupted,))))

    def test_reordered_capture_fields_rejected(self):
        source = self.sample
        code = replace(source.code[0], captures=(10, 12))
        src = replace(source, code=(code,))
        represented = describe(src)
        shape = represented.layouts[0]
        forged = replace(shape, captures=(Slot(1, 8, 'i64'),
                                          Slot(0, 0, 'i64')))
        self.assertFalse(independent_verify(src, replace(
            represented, layouts=(forged,))))

    def test_wrong_argument_arity_rejected(self):
        layout = self.encoded.layouts[0]
        forged = replace(layout, arguments=('i64', 'i64'))
        self.assertFalse(independent_verify(self.sample, replace(
            self.encoded, layouts=(forged,))))

    def test_wrong_environment_type_rejected(self):
        layout = self.encoded.layouts[0]
        forged = replace(layout, captures=(Slot(0, 0, 'ptr'),))
        self.assertFalse(independent_verify(self.sample, replace(
            self.encoded, layouts=(forged,))))

    def test_forged_call_code_label_rejected(self):
        steps = list(self.encoded.steps)
        steps[3] = replace(steps[3], code=41)
        self.assertFalse(independent_verify(self.sample, replace(
            self.encoded, steps=tuple(steps))))
        with self.assertRaises(ValueError):
            run_first_order(replace(self.encoded, steps=tuple(steps)))

    def test_forged_call_environment_identity_rejected(self):
        steps = list(self.encoded.steps)
        steps[3] = replace(steps[3], closure=12345)
        self.assertFalse(independent_verify(self.sample, replace(
            self.encoded, steps=tuple(steps))))

    def test_forged_capture_at_creation_rejected(self):
        steps = list(self.encoded.steps)
        steps[1] = replace(steps[1], args=(v(2),))
        self.assertFalse(independent_verify(self.sample, replace(
            self.encoded, steps=tuple(steps))))

    def test_moved_make_environment_rejected(self):
        steps = list(self.encoded.steps)
        steps[1], steps[2] = steps[2], steps[1]
        self.assertFalse(independent_verify(self.sample, replace(
            self.encoded, steps=tuple(steps))))

    def test_reordered_foreign_effects_in_lifted_body_rejected(self):
        old = self.encoded.codes[0]
        altered = replace(old, body=(old.body[1], old.body[0],
                                     *old.body[2:]))
        self.assertFalse(independent_verify(self.sample, replace(
            self.encoded, codes=(altered,))))

    def test_dropped_one_call_rejected(self):
        self.assertFalse(independent_verify(self.sample, replace(
            self.encoded, steps=self.encoded.steps[:-1])))

    def test_extra_allocation_rejected(self):
        step = FOEntry('make', 700, 40, (v(1),))
        self.assertFalse(independent_verify(self.sample, replace(
            self.encoded, steps=(*self.encoded.steps, step))))

    def test_changed_return_rejected(self):
        self.assertFalse(independent_verify(self.sample, replace(
            self.encoded, result=v(2))))

    def test_untrusted_first_order_still_needs_original(self):
        alternate = example(100, True)
        self.assertNotEqual(alternate, self.sample)
        self.assertFalse(independent_verify(self.sample, describe(alternate)))

    def test_every_new_module_exists_and_has_real_code(self):
        for module in MODULES:
            with self.subTest(module=module):
                body = mon(module)
                self.assertIn('module '+module+' where', body)
                self.assertNotIn('|||', body)
                self.assertGreater(len(body.splitlines()), 45)

    def test_first_order_auditor_does_not_import_producer(self):
        text = mon('Compiler.Pass.Closure.RepresentAudit')
        self.assertNotRegex(text, r'^import Compiler\.Pass\.Closure\.Represent$',)
        self.assertIn('audit-representation-steps', text)
        self.assertIn('audit-capture-fields', text)
        self.assertIn('same-runtime-instructions?', text)

    def test_layout_offsets_are_derived_not_trusted(self):
        for name in ('Compiler.IR.FirstOrder',
                     'Compiler.Analysis.FirstOrder.Scope',
                     'Compiler.Pass.Closure.RepresentAudit'):
            self.assertRegex(mon(name), r'8 \* (index|position|slot)')

    def test_first_order_call_checks_code_target(self):
        scope = mon('Compiler.Analysis.FirstOrder.Scope')
        lower = mon('Compiler.Pass.FirstOrder.Lower')
        self.assertIn('environment-code environment', scope)
        self.assertIn('environment-code environment', lower)
        self.assertIn('FirstOrderTargetDisagreement', lower)

    def test_compiler_requires_two_independent_phase_gates(self):
        driver = mon('Compiler.Driver.FirstOrder')
        self.assertLess(driver.index('verify-representation original proposed'),
                        driver.index('verify-closure-conversion original'))
        self.assertLess(driver.index('verify-closure-conversion original'),
                        driver.index('compile-optimized-runtime fuel'))

    def test_canonical_closure_route_uses_first_order(self):
        driver = mon('Compiler.Driver.Closure')
        self.assertIn('propose-representation source', driver)
        self.assertIn('compile-first-order-object fuel source', driver)
        self.assertIn('representation-audit-accepts? original', driver)
        self.assertNotIn('compile-optimized-runtime fuel source', driver)

    def test_pipeline_supports_evidence_tagged_new_request(self):
        pipe = mon('Compiler.Driver.Pipeline')
        self.assertIn('CompileFirstOrderSource', pipe)
        self.assertIn('FirstOrderFunctionalObject', pipe)
        self.assertIn('FirstOrderPipelineFailed', pipe)
        self.assertIn('first-object-bytes object', pipe)

    def test_layout_not_a_heap_abi(self):
        ir = mon('Compiler.IR.FirstOrder')
        self.assertIn('no pointer interpretation', ir)
        self.assertIn('logical Word64 slot', ir)


if __name__ == '__main__':
    unittest.main()
