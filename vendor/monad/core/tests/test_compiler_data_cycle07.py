"""Cycle 07: independent BVI→Data model, call-frame semantics and contracts.

Python tests exercise a separately written executable model. They do not
execute the Monad source, check HOL4 theorems, or establish native code safety.
"""
from __future__ import annotations

from dataclasses import dataclass, replace
from pathlib import Path
import re
import unittest

from test_compiler_closure_cycle03 import A, I, v, l, p, perform, foreign
from test_compiler_firstorder_cycle04 import describe, example
from test_compiler_bvi_cycle06 import BVI, Entry, Instruction, propose, run_bvi

ROOT = Path(__file__).resolve().parents[1]
MODULES = (
    'Compiler.IR.Data',
    'Compiler.Proof.BVIToData.Equality',
    'Compiler.Pass.BVIToData.Translate',
    'Compiler.Proof.BVIToData.Translation',
    'Compiler.Proof.BVIToData.Evaluation',
    'Compiler.Proof.BVIToData.Simulation',
    'Compiler.Proof.BVIToData.Derivation',
    'Compiler.Test.DataCycle07',
)


def mon(module: str) -> str:
    return (ROOT / (module.replace('.', '/') + '.mon')).read_text()


@dataclass(frozen=True)
class DStep:
    tag: str
    identity: int = -1
    label: int | str = -1
    atoms: tuple[A, ...] = ()
    environment: int | None = None
    word: I | None = None


@dataclass(frozen=True)
class DEntry:
    source: int
    label: int
    captures: tuple[int, ...]
    arguments: tuple[int, ...]
    body: tuple[DStep, ...]
    result: A


@dataclass(frozen=True)
class Data:
    codes: tuple[DEntry, ...]
    main: tuple[DStep, ...]
    result: A


def propose_data(source: BVI) -> Data:
    """Producer uses BVI data; the checker below never calls this."""
    codes = tuple(DEntry(code.source, code.label, code.captures,
                         code.parameters,
                         tuple(DStep('word', word=word) for word in code.body),
                         code.returns)
                  for code in source.codes)
    steps = []
    for step in source.instructions:
        if step.tag == 'store':
            steps.append(DStep('save', step.identity, step.label, step.operands))
        elif step.tag == 'direct':
            steps.append(DStep('invoke', step.identity, step.label,
                               step.operands, step.environment))
        elif step.tag in ('primitive', 'foreign'):
            steps.append(DStep('word', word=I(step.identity, step.label,
                step.operands, step.tag == 'foreign')))
        else:
            raise ValueError(step.tag)
    return Data(codes, tuple(steps), source.returns)


def independent_check(source: BVI, target: Data) -> bool:
    """Source-directed structural validation, independently reconstructed."""
    if len(target.codes) != len(source.codes) or target.result != source.returns:
        return False
    if len(target.main) != len(source.instructions):
        return False
    expected_codes = {code.label: code for code in source.codes}
    if len(expected_codes) != len(source.codes):
        return False
    seen = set()
    for candidate in target.codes:
        if candidate.label in seen:
            return False
        seen.add(candidate.label)
        source_entry = expected_codes.get(candidate.label)
        if source_entry is None:
            return False
        if (candidate.source != source_entry.source or
                candidate.captures != source_entry.captures or
                candidate.arguments != source_entry.parameters or
                candidate.result != source_entry.returns or
                len(candidate.body) != len(source_entry.body)):
            return False
        if any(operand.tag != 'word' or operand.word != original
               for operand, original in zip(candidate.body, source_entry.body)):
            return False
    if seen != set(expected_codes):
        return False
    snapshots = {}
    for source_step, dest in zip(source.instructions, target.main):
        if source_step.tag == 'store':
            expected = DStep('save', source_step.identity,
                             source_step.label, source_step.operands)
            if dest != expected or dest.identity in snapshots:
                return False
            if dest.label not in expected_codes:
                return False
            if len(dest.atoms) != len(expected_codes[dest.label].captures):
                return False
            snapshots[dest.identity] = dest.label
        elif source_step.tag == 'direct':
            expected = DStep('invoke', source_step.identity,
                             source_step.label, source_step.operands,
                             source_step.environment)
            if dest != expected:
                return False
            if snapshots.get(dest.environment) != dest.label:
                return False
            if len(dest.atoms) != len(expected_codes[dest.label].parameters):
                return False
        else:
            expected = DStep('word', word=I(source_step.identity,
                             source_step.label, source_step.operands,
                             source_step.tag == 'foreign'))
            if dest != expected:
                return False
    return True


@dataclass
class Activation:
    label: int
    body: tuple[DStep, ...]
    result: A
    args: dict[int, int]
    locals: dict[int, int]
    pc: int = 0


def execute_data(program: Data, fuel: int = 10_000) -> tuple[int, tuple]:
    """Iterative activation/continuation machine; no BVI interpreter call."""
    table = {entry.label: entry for entry in program.codes}
    snapshots: dict[int, tuple[int, tuple[int, ...]]] = {}
    effects: list[tuple] = []
    active = Activation(0, program.main, program.result, {}, {})
    continuations: list[tuple[Activation, int]] = []

    def atom_value(atom: A, frame: Activation) -> int:
        if atom.kind == 'literal':
            return atom.n
        if atom.kind == 'param':
            return frame.args[atom.n]
        return frame.locals[atom.n]

    while True:
        if fuel == 0:
            raise RuntimeError('out of fuel')
        fuel -= 1
        if active.pc == len(active.body):
            returned = atom_value(active.result, active)
            if not continuations:
                return returned, tuple(effects)
            active, binder = continuations.pop()
            active.locals[binder] = returned
            continue
        step = active.body[active.pc]
        active.pc += 1
        if step.tag == 'save':
            if step.identity in snapshots:
                raise ValueError('duplicate closure owner')
            values = tuple(atom_value(atom, active) for atom in step.atoms)
            snapshots[step.identity] = (int(step.label), values)
        elif step.tag == 'word':
            assert step.word is not None
            word = step.word
            values = tuple(atom_value(atom, active) for atom in word.args)
            active.locals[word.out] = (foreign(word.op, values, effects)
                                       if word.foreign else perform(word.op, values))
        elif step.tag == 'invoke':
            if step.environment not in snapshots:
                raise ValueError('missing closure owner')
            code_label, captured = snapshots[step.environment]
            if code_label != step.label:
                raise ValueError('forged code label')
            callee = table[code_label]
            values = tuple(atom_value(atom, active) for atom in step.atoms)
            if len(values) != len(callee.arguments):
                raise ValueError('wrong call arity')
            if len(captured) != len(callee.captures):
                raise ValueError('wrong environment arity')
            arguments = dict(zip(callee.captures + callee.arguments,
                                 captured + values, strict=True))
            continuations.append((active, step.identity))
            active = Activation(callee.label, callee.body, callee.result,
                                arguments, {})
        else:
            raise ValueError('unknown Data instruction')


class DataCycle07(unittest.TestCase):
    def setUp(self):
        self.source = propose(describe(example(53, True)))
        self.target = propose_data(self.source)

    def test_all_modules_exist_and_maintain_syntax_agda_quality(self):
        for module in MODULES:
            with self.subTest(module=module):
                content = mon(module)
                self.assertIn(f'module {module} where', content)
                self.assertGreater(len(content.splitlines()), 100)
                self.assertNotIn('|||', content)
                self.assertNotRegex(content, r'(?m)^\s*--\s')

    def test_producer_checker_semantics_are_distinct(self):
        for module in ('Compiler.Proof.BVIToData.Translation',
                       'Compiler.Proof.BVIToData.Evaluation',
                       'Compiler.Proof.BVIToData.Simulation'):
            self.assertNotIn('import Compiler.Pass.BVIToData.Translate', mon(module))
        self.assertIn('code-table-rel?', mon('Compiler.Proof.BVIToData.Translation'))
        self.assertIn('import Compiler.Proof.BVIToData.Equality',
                      mon('Compiler.Proof.BVIToData.Translation'))
        self.assertNotIn('import Compiler.Driver.RuntimeHIR',
                         mon('Compiler.Proof.BVIToData.Translation'))
        self.assertIn('return-symbolic-callee', mon('Compiler.Proof.BVIToData.Evaluation'))
        self.assertIn('data ProgramTranslated ::', mon('Compiler.Proof.BVIToData.Derivation'))

    def test_driver_gates_data_before_original_backend(self):
        driver = mon('Compiler.Driver.FirstOrder')
        phases = ('verify-bvl-to-bvi', 'verify-bvi-simulation',
                  'verify-bvi-to-data', 'verify-bvi-data-simulation',
                  'propose-first-order-runtime', 'compile-optimized-runtime')
        indices = [driver.index(p) for p in phases]
        self.assertEqual(indices, sorted(indices))
        self.assertIn('FirstOrderDataAuditFailed', driver)
        self.assertIn('FirstOrderDataSimulationFailed', driver)
        self.assertIn('AuditedData → DataSimulation', driver)

    def test_2000_randomized_three_stage_observations(self):
        for seed in range(2000):
            program = propose(describe(example(seed * 11 + 13, seed % 5 != 0)))
            candidate = propose_data(program)
            with self.subTest(seed=seed):
                self.assertTrue(independent_check(program, candidate))
                self.assertEqual(run_bvi(program), execute_data(candidate))

    def test_reused_function_has_single_installed_body(self):
        self.assertTrue(independent_check(self.source, self.target))
        self.assertEqual(len(self.target.codes), len(self.source.codes))
        self.assertEqual(sum(step.tag == 'invoke' for step in self.target.main), 2)
        self.assertEqual(run_bvi(self.source), execute_data(self.target))

    def test_code_table_order_permutation_allowed(self):
        code = self.source.codes[0]
        other = Entry(99, 230, (66,), (67,),
                      (I(88, 'Sub', (v(66), v(67))),), l(88))
        source = replace(self.source, codes=self.source.codes + (other,))
        target = propose_data(source)
        self.assertTrue(independent_check(source, target))
        self.assertTrue(independent_check(source, replace(target,
            codes=tuple(reversed(target.codes)))))

    def test_adversarial_code_mutations_fail_closed(self):
        original = self.target.codes[0]
        altered = (
            replace(original, label=original.label + 2),
            replace(original, result=l(9999)),
            replace(original, captures=()),
            replace(original, arguments=()),
            replace(original, body=()),
            replace(original, body=original.body + original.body[:1]),
        )
        for entry in altered:
            with self.subTest(entry=entry):
                self.assertFalse(independent_check(self.source,
                    replace(self.target, codes=(entry,))))

    def test_adversarial_main_mutations_fail_closed(self):
        for index, step in enumerate(self.target.main):
            edits = [replace(step, identity=step.identity + 200)]
            if step.tag in ('save', 'invoke'):
                edits += [replace(step, label=int(step.label)+2),
                          replace(step, atoms=())]
            if step.tag == 'invoke':
                edits += [replace(step, environment=999)]
            for edited in edits:
                modified = list(self.target.main)
                modified[index] = edited
                with self.subTest(index=index, edited=edited):
                    self.assertFalse(independent_check(self.source,
                        replace(self.target, main=tuple(modified))))

    def test_foreign_effect_order_cannot_be_swapped(self):
        steps = list(self.target.main)
        steps[0], steps[1] = steps[1], steps[0]
        self.assertFalse(independent_check(self.source,
            replace(self.target, main=tuple(steps))))

    def test_return_continuation_isolation(self):
        """The callee can reuse caller locals without overwriting them."""
        program = self.source
        target = self.target
        self.assertEqual(execute_data(target), run_bvi(program))
        self.assertEqual(execute_data(target, fuel=10_000), run_bvi(program))

    def test_nested_interprocedural_calls_preserve_caller_locals(self):
        """A callee and grandcallee may reuse all caller local identifiers."""
        inner = DEntry(10, 64, (), (10,),
                       (DStep('word', word=I(7, 'Copy', (p(10),))),), v(7))
        outer = DEntry(11, 66, (), (11,),
                       (DStep('invoke', 7, 64, (p(11),), 1),
                        DStep('word', word=I(8, 'Add', (v(7), l(5))))), v(8))
        main = (
            DStep('save', 1, 64),
            DStep('save', 2, 66),
            DStep('word', word=I(7, 'Copy', (l(100),))),
            DStep('invoke', 9, 66, (l(12),), 2),
            DStep('word', word=I(10, 'Add', (v(7), v(9)))),
        )
        candidate = Data((inner, outer), main, v(10))
        self.assertEqual(execute_data(candidate), (117, ()))
        with self.assertRaisesRegex(RuntimeError, 'out of fuel'):
            execute_data(candidate, fuel=5)

    def test_nested_ffi_trace_survives_return_continuations(self):
        inner = DEntry(21, 72, (), (10,),
                       (DStep('word', word=I(7, 'observe', (p(10),), True)),),
                       v(7))
        outer = DEntry(22, 74, (), (11,),
                       (DStep('invoke', 7, 72, (p(11),), 1),
                        DStep('word', word=I(8, 'echo', (v(7),), True))), v(8))
        main = (
            DStep('save', 1, 72),
            DStep('save', 2, 74),
            DStep('word', word=I(5, 'before', (l(3),), True)),
            DStep('invoke', 6, 74, (v(5),), 2),
            DStep('word', word=I(7, 'after', (v(6),), True)),
        )
        result, effects = execute_data(Data((inner, outer), main, v(7)))
        self.assertEqual([event[0] for event in effects],
                         ['before', 'observe', 'echo', 'after'])
        self.assertEqual(effects[0][1], (3,))
        self.assertEqual(effects[1][1], (155,))
        self.assertEqual(effects[2][1], (163*2 - 17 + 3*155,))
        self.assertEqual(result, 163*4 - 17 + 3*effects[3][1][0])

    def test_environment_snapshot_is_immutable(self):
        code = DEntry(12, 70, (10,), (), (), p(10))
        main = (
            DStep('word', word=I(1, 'Copy', (l(5),))),
            DStep('save', 2, 70, (v(1),)),
            DStep('word', word=I(1, 'Copy', (l(91),))),
            DStep('invoke', 3, 70, (), 2),
        )
        self.assertEqual(execute_data(Data((code,), main, v(3))), (5, ()))

    def test_fuel_is_a_distinct_failure(self):
        with self.assertRaisesRegex(RuntimeError, 'out of fuel'):
            execute_data(self.target, fuel=1)
        self.assertEqual(execute_data(self.target, fuel=10_000),
                         run_bvi(self.source))

    def test_missing_capture_and_malformed_result_fail(self):
        first = next(i for i, step in enumerate(self.target.main)
                     if step.tag == 'invoke')
        bad = list(self.target.main)
        bad[first] = replace(bad[first], environment=300000)
        with self.assertRaisesRegex(ValueError, 'missing closure'):
            execute_data(replace(self.target, main=tuple(bad)))
        with self.assertRaises(KeyError):
            execute_data(replace(self.target, result=v(300000)))

    def test_no_native_proof_overclaim(self):
        ledger = mon('Compiler.Proof.CakeML.Obligations')
        self.assertIn('family-maturity BVIToData = CheckedModel', ledger)
        self.assertIn('data-boundary-implemented? NativeInductiveSimulation = False',
                      mon('Compiler.Proof.BVIToData.Simulation'))
        self.assertIn('clock-data-proof-honest?', mon('Compiler.Test.DataCycle07'))


if __name__ == '__main__':
    unittest.main()
