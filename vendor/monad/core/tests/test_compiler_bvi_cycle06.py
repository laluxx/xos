"""Cycle 06: CakeML BVL-to-BVI code-table validation and call semantics.

These are executable Python reference models and tests of Monad source
contracts; they are NOT native Monad compilation or formal proof checking.
The BVI producer and independent validator are separate implementations.
The new interpreter executes actual reusable code-table entries instead of
flat, inlined code; evaluation shares only the declared word/FFI semantics.
"""
from __future__ import annotations

from dataclasses import dataclass, replace
from pathlib import Path
import random
import re
import unittest

from test_compiler_closure_cycle03 import (
    A, Code, I, Program, l, v, p, perform, foreign, execute_closure,
)
from test_compiler_firstorder_cycle04 import (
    FOProgram, FOEntry, describe, independent_verify, run_first_order,
    example,
)

ROOT = Path(__file__).resolve().parents[1]
MODULES = (
    'Compiler.IR.BVI',
    'Compiler.Pass.BVLToBVI.Translate',
    'Compiler.Proof.BVLToBVI.Names',
    'Compiler.Proof.BVLToBVI.Translation',
    'Compiler.Proof.BVLToBVI.Simulation',
    'Compiler.Proof.BVLToBVI.Derivation',
    'Compiler.Test.BVICycle06',
)


def mon(module: str) -> str:
    return (ROOT / (module.replace('.', '/') + '.mon')).read_text()


@dataclass(frozen=True)
class Entry:
    source: int
    label: int
    captures: tuple[int, ...]
    parameters: tuple[int, ...]
    body: tuple[I, ...]
    returns: A


@dataclass(frozen=True)
class Instruction:
    tag: str
    identity: int
    label: int | str
    operands: tuple[A, ...]
    environment: int | None = None


@dataclass(frozen=True)
class BVI:
    codes: tuple[Entry, ...]
    instructions: tuple[Instruction, ...]
    returns: A


def label(source: int) -> int:
    return 32 + 2 * source


def propose(original: FOProgram) -> BVI:
    """Untrusted producer, deliberately not reused by check()."""
    installed = tuple(Entry(c.name, label(c.name), c.captures,
                            c.parameters, c.body, c.returns)
                      for c in original.codes)
    steps = []
    for step in original.steps:
        if step.tag == 'make':
            steps.append(Instruction('store', step.identity,
                                     label(step.code), step.args))
        elif step.tag == 'call':
            steps.append(Instruction('direct', step.identity,
                                     label(step.code), step.args, step.closure))
        else:
            steps.append(Instruction(step.tag, step.identity,
                                     step.code, step.args))
    return BVI(installed, tuple(steps), original.result)


def check(source: FOProgram, target: BVI) -> bool:
    """Independently reconstruct canonical labels and entire source code.

    No producer function is called. The code-table relation is checked
    by code identity rather than assuming the order of installed entries.
    Every environment must precede its call, and code labels must match.
    """
    if not len(source.codes) == len(target.codes):
        return False
    if len(source.steps) != len(target.instructions):
        return False
    if source.result != target.returns:
        return False
    if len({c.name for c in source.codes}) != len(source.codes):
        return False
    code_by_source = {c.name: c for c in source.codes}
    code_by_label = {}
    seen_source = set()
    for actual in target.codes:
        if actual.label < 32 or actual.label % 2 != 0:
            return False
        if actual.source in seen_source or actual.label in code_by_label:
            return False
        seen_source.add(actual.source)
        expected = code_by_source.get(actual.source)
        if expected is None:
            return False
        if actual.label != 32 + 2 * expected.name:
            return False
        if (actual.captures != expected.captures or
                actual.parameters != expected.parameters or
                actual.body != expected.body or
                actual.returns != expected.returns):
            return False
        code_by_label[actual.label] = actual
    if seen_source != set(code_by_source):
        return False
    captured: dict[int, int] = {}
    seen_words = set()
    for original, actual in zip(source.steps, target.instructions):
        if original.tag == 'make':
            if actual != Instruction('store', original.identity,
                                     label(original.code), original.args):
                return False
            if original.identity in captured:
                return False
            captured[original.identity] = actual.label
            if actual.label not in code_by_label:
                return False
            if len(actual.operands) != len(code_by_label[actual.label].captures):
                return False
        elif original.tag == 'call':
            if original.closure not in captured:
                return False
            if actual != Instruction('direct', original.identity,
                                     label(original.code), original.args,
                                     original.closure):
                return False
            if actual.label != captured[original.closure]:
                return False
            callee = code_by_label[actual.label]
            if len(actual.operands) != len(callee.parameters):
                return False
        else:
            if actual != Instruction(original.tag, original.identity,
                                     original.code, original.args):
                return False
        if original.tag != 'make':
            if original.identity in seen_words:
                return False
            seen_words.add(original.identity)
    return True


def run_bvi(target: BVI) -> tuple[int, tuple]:
    """Distinct interpreter: code-table lookup and isolated call frames.

    Captures are resolved on BStore. Word locals in a called function belong
    to the called frame; caller locals cannot be overwritten by its binders.
    Foreign events are shared in exact program order, including reentries.
    """
    table = {c.label: c for c in target.codes}
    locals_: dict[int, int] = {}
    captures: dict[int, tuple[int, tuple[int, ...]]] = {}
    effects: list[tuple] = []

    def load(atom: A, frame: dict[int, int], params: dict[int, int]) -> int:
        if atom.kind == 'literal':
            return atom.n
        if atom.kind == 'param':
            return params[atom.n]
        return frame[atom.n]

    for instruction in target.instructions:
        values = tuple(load(a, locals_, {}) for a in instruction.operands)
        if instruction.tag == 'store':
            captures[instruction.identity] = (instruction.label, values)
        elif instruction.tag == 'direct':
            actual_label, saved = captures[instruction.environment]
            if actual_label != instruction.label:
                raise ValueError('closure points to different code')
            code = table[instruction.label]
            if len(code.parameters) != len(values):
                raise ValueError('call arity mismatch')
            args = dict(zip(code.captures + code.parameters, saved + values))
            frame: dict[int, int] = {}
            for body in code.body:
                inputs = tuple(load(a, frame, args) for a in body.args)
                if body.foreign:
                    frame[body.out] = foreign(body.op, inputs, effects)
                else:
                    frame[body.out] = perform(body.op, inputs)
            locals_[instruction.identity] = load(code.returns, frame, args)
        elif instruction.tag == 'primitive':
            locals_[instruction.identity] = perform(instruction.label, values)
        elif instruction.tag == 'foreign':
            locals_[instruction.identity] = foreign(instruction.label, values, effects)
        else:
            raise AssertionError(instruction.tag)
    return load(target.returns, locals_, {}), tuple(effects)


class BVICycle06Tests(unittest.TestCase):
    def setUp(self):
        self.source = example(5, True)
        self.first = describe(self.source)
        self.target = propose(self.first)

    def test_modules_are_substantial_and_use_monad_style(self):
        for module in MODULES:
            with self.subTest(module=module):
                text = mon(module)
                self.assertIn(f'module {module} where', text)
                self.assertNotIn('|||', text)
                self.assertGreater(len(text.splitlines()), 75)
                self.assertFalse(re.search(r'(?m)^\s*--\s', text))

    def test_driver_checks_bvi_before_flattening_and_elf(self):
        driver = mon('Compiler.Driver.FirstOrder')
        phases = ('verify-representation original proposed',
                  'verify-first-order-calls',
                  'propose-bvi',
                  'verify-bvl-to-bvi',
                  'verify-bvi-simulation',
                  'propose-first-order-runtime',
                  'verify-closure-conversion original',
                  'compile-optimized-runtime fuel')
        indices = [driver.index(p) for p in phases]
        self.assertEqual(indices, sorted(indices))
        self.assertIn('first-object-bvi-simulation', driver)
        self.assertIn('FirstOrderBVIAuditFailed', driver)
        self.assertIn('FirstOrderBVISimulationFailed', driver)

    def test_translation_validator_does_not_import_producer(self):
        text = mon('Compiler.Proof.BVLToBVI.Translation')
        self.assertNotIn('import Compiler.Pass.BVLToBVI.Translate', text)
        for part in ('bvi-matches-source-code?', 'bvi-step-sequence-identical?',
                     'bvi-targets-scoped?', 'verify-bvl-to-bvi'):
            self.assertIn(part, text)

    def test_symbolic_semantics_does_not_import_pass(self):
        text = mon('Compiler.Proof.BVLToBVI.Simulation')
        self.assertNotIn('import Compiler.Pass.BVLToBVI.Translate', text)
        for part in ('bvi-execute-code', 'return-symbolic-callee',
                     'verify-bvi-simulation', 'symbolic-observation-equal?'):
            self.assertIn(part, text)

    def test_proof_status_stays_non_kernel(self):
        obligations = mon('Compiler.Proof.CakeML.Obligations')
        self.assertIn('family-maturity BVLToBVI = CheckedModel', obligations)
        self.assertNotIn('family-maturity BVLToBVI = KernelCertified', obligations)
        self.assertIn('clock-bvi-native-proof-not-claimed?',
                      mon('Compiler.Test.BVICycle06'))
        self.assertIn('clock-bvi-word-witness',
                      mon('Compiler.Test.BVICycle06'))
        self.assertIn('data InstalledSteps ::',
                      mon('Compiler.Proof.BVLToBVI.Derivation'))

    def test_valid_program_has_one_reusable_body(self):
        self.assertTrue(check(self.first, self.target))
        self.assertEqual(len(self.target.codes), 1)
        self.assertEqual(sum(s.tag == 'direct' for s in self.target.instructions), 2)
        self.assertEqual(run_bvi(self.target), execute_closure(self.source))
        self.assertEqual(run_bvi(self.target), run_first_order(self.first))

    def test_1500_randomized_three_way_observations(self):
        for seed in range(1500):
            source = example(seed * 31 + 3, seed % 4 != 0)
            first = describe(source)
            target = propose(first)
            with self.subTest(seed=seed):
                self.assertTrue(independent_verify(source, first))
                self.assertTrue(check(first, target))
                self.assertEqual(execute_closure(source), run_first_order(first))
                self.assertEqual(execute_closure(source), run_bvi(target))

    def test_reordered_code_table_is_still_valid(self):
        source = self.source
        c = source.code[0]
        other = Code(41, (19,), (18,), (I(90, 'Sub', (p(19), p(18))),), v(90))
        augmented = replace(source, code=source.code + (other,))
        first = describe(augmented)
        candidate = propose(first)
        self.assertTrue(check(first, candidate))
        self.assertTrue(check(first, replace(candidate,
            codes=tuple(reversed(candidate.codes)))))

    def test_forged_even_code_label_is_rejected(self):
        c = self.target.codes[0]
        bad = replace(c, label=label(c.source)+2)
        self.assertFalse(check(self.first, replace(self.target, codes=(bad,))))

    def test_stub_and_wrapper_namespaces_are_rejected(self):
        c = self.target.codes[0]
        for forged in (0, 1, 31, 33+2*c.source):
            with self.subTest(label=forged):
                bad = replace(c, label=forged)
                self.assertFalse(check(self.first, replace(self.target, codes=(bad,))))

    def test_changed_ffi_symbol_rejected(self):
        c = self.target.codes[0]
        body = list(c.body)
        target_idx = next(i for i, x in enumerate(body) if x.foreign)
        body[target_idx] = replace(body[target_idx], op='silenced')
        forged = replace(c, body=tuple(body))
        self.assertFalse(check(self.first, replace(self.target, codes=(forged,))))

    def test_lost_code_instructions_rejected(self):
        code = self.target.codes[0]
        bad = replace(code, body=code.body[:-1])
        self.assertFalse(check(self.first, replace(self.target, codes=(bad,))))

    def test_wrong_return_atom_rejected(self):
        c = self.target.codes[0]
        bad = replace(c, returns=p(c.captures[0]))
        self.assertFalse(check(self.first, replace(self.target, codes=(bad,))))

    def test_changed_capture_operand_rejected(self):
        instructions = list(self.target.instructions)
        idx = next(i for i, step in enumerate(instructions) if step.tag == 'store')
        step = instructions[idx]
        instructions[idx] = replace(step, operands=(l(42),))
        self.assertFalse(check(self.first, replace(self.target,
                                                  instructions=tuple(instructions))))

    def test_dangling_environment_rejected(self):
        instructions = list(self.target.instructions)
        idx = next(i for i, step in enumerate(instructions) if step.tag == 'direct')
        instructions[idx] = replace(instructions[idx], environment=999)
        self.assertFalse(check(self.first, replace(self.target,
                                                  instructions=tuple(instructions))))

    def test_changed_arity_rejected(self):
        instructions = list(self.target.instructions)
        idx = next(i for i, step in enumerate(instructions) if step.tag == 'direct')
        instructions[idx] = replace(instructions[idx], operands=())
        self.assertFalse(check(self.first, replace(self.target,
                                                  instructions=tuple(instructions))))

    def test_dropped_effect_rejected(self):
        code = self.target.codes[0]
        body = list(code.body)
        idx = next(i for i, instruction in enumerate(body) if instruction.foreign)
        body.pop(idx)
        forged = replace(code, body=tuple(body))
        self.assertFalse(check(self.first, replace(self.target, codes=(forged,))))

    def test_duplicate_code_entry_rejected(self):
        doubled = replace(self.target, codes=self.target.codes * 2)
        self.assertFalse(check(self.first, doubled))

    def test_reordered_effects_rejected(self):
        instructions = list(self.target.instructions)
        i, j = 0, 1
        instructions[i], instructions[j] = instructions[j], instructions[i]
        self.assertFalse(check(self.first, replace(self.target,
                                                  instructions=tuple(instructions))))


if __name__ == '__main__':
    unittest.main()
