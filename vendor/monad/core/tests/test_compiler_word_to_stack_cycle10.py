"""CakeML-inspired WordLang->StackLang call-frame regression model.

Two independent executable evaluators are used: Cycle 09's WordMachine
and this file's StackMachine. These tests are *not* native Monad compilation,
HOL4 theorem reproduction, nor verified machine-code generation.
"""
from __future__ import annotations

from dataclasses import dataclass, replace
from pathlib import Path
import random
import unittest

from test_compiler_recursion_cycle08 import (
    Code, Exit, Instr, Program, EvaluationFault, FuelExhausted,
    fixture, lit, arg, local, lower, TargetMachine,
)
from test_compiler_data_to_word_cycle09 import (
    WordMachine, WordProgram, WordInstr, WordCode, WordExit,
    independently_audit_word, produce_word,
)

ROOT = Path(__file__).resolve().parents[1]


def source(module):
    return (ROOT / (module.replace('.', '/') + '.mon')).read_text()


@dataclass(frozen=True)
class StackStep:
    op: str
    dest: int = 0
    label: int = 0
    owner: int = 0
    args: tuple = ()
    layout: tuple = ()
    yes: tuple = ()
    no: tuple = ()
    name: str = ''


@dataclass(frozen=True)
class StackCode:
    source: int
    label: int
    owner: int
    captures: tuple[int, ...]
    args: tuple[int, ...]
    steps: tuple[StackStep, ...]
    exit: WordExit


@dataclass(frozen=True)
class StackProgram:
    codes: tuple[StackCode, ...]
    main: tuple[StackStep, ...]
    exit: WordExit


def lower_stack(source_program: WordProgram) -> StackProgram:
    """Producer: insertion-sort WordLang live sets into dense frame offsets."""
    def insertion(ordered, item):
        if item not in ordered:
            position = next((i for i, slot in enumerate(ordered) if item < slot), len(ordered))
            ordered.insert(position, item)

    def lower_steps(steps):
        result = []
        for instr in steps:
            ordered = []
            for slot in instr.cutset:
                insertion(ordered, slot)
            result.append(StackStep(
                op={'wsave': 'ssave', 'wexecute': 'sexecute',
                    'wcall': 'scall', 'wif0': 'sif0'}[instr.op],
                dest=instr.dest, label=instr.label, owner=instr.owner,
                args=instr.args,
                layout=tuple((slot, index) for index, slot in enumerate(ordered))
                       if instr.op == 'wcall' else (),
                yes=lower_steps(instr.yes), no=lower_steps(instr.no), name=instr.name))
        return tuple(result)

    return StackProgram(tuple(StackCode(
        c.source, c.label, c.owner, c.captures, c.args,
        lower_steps(c.steps), c.exit) for c in source_program.codes),
        lower_steps(source_program.main), source_program.exit)


def audit_stack(word: WordProgram, target: StackProgram) -> bool:
    """Independent source-oriented verifier: never invokes lower_stack."""
    def audit_steps(original, proposed):
        if len(original) != len(proposed):
            return False
        for src, dst in zip(original, proposed):
            if dst.op != {'wsave':'ssave', 'wexecute':'sexecute',
                          'wcall':'scall', 'wif0':'sif0'}.get(src.op):
                return False
            if (src.dest, src.label, src.owner, src.args, src.name) != (
                dst.dest, dst.label, dst.owner, dst.args, dst.name):
                return False
            if src.op == 'wcall':
                slots = [word for word, offset in dst.layout]
                offsets = [offset for word, offset in dst.layout]
                if len(set(src.cutset)) != len(src.cutset):
                    return False
                if len(slots) != len(src.cutset) or set(slots) != set(src.cutset):
                    return False
                if offsets != list(range(len(slots))):
                    return False
                if slots != sorted(slots) or len(slots) != len(set(slots)):
                    return False
                if any(slot in (0,1) for slot in slots):
                    return False
            elif dst.layout:
                return False
            if not audit_steps(src.yes, dst.yes) or not audit_steps(src.no, dst.no):
                return False
        return True

    if len(word.codes) != len(target.codes):
        return False
    for src, dst in zip(word.codes, target.codes):
        if (src.source, src.label, src.owner, src.captures, src.args, src.exit) != (
            dst.source, dst.label, dst.owner, dst.captures, dst.args, dst.exit):
            return False
        if not audit_steps(src.steps, dst.steps):
            return False
    return word.exit == target.exit and audit_steps(word.main, target.main)


class StackMachine:
    """Target CEK: a continuation stores *only* serialized stack cells."""
    def __init__(self, p: StackProgram, fuel: int):
        self.p = p
        self.codes = {code.label: code for code in p.codes}
        self.heap = {}
        self.effects = []
        self.stack = []
        self.peak = 0
        self.fuel = fuel

    @staticmethod
    def atom(ref, frame):
        kind, value = ref
        return value if kind == 'lit' else frame[kind][value]

    def enter(self, label, owner, args, caller):
        if owner not in self.heap or self.heap[owner][0] != label:
            raise EvaluationFault('missing closure or wrong code label')
        if label not in self.codes:
            raise EvaluationFault('missing code')
        code = self.codes[label]
        arguments = tuple(self.atom(arg, caller) for arg in args)
        captured = self.heap[owner][1]
        if len(arguments) != len(code.args) or len(captured) != len(code.captures):
            raise EvaluationFault('arity mismatch')
        return {'arg': dict(zip(code.captures + code.args, captured + arguments)),
                'local': {}, 'steps': list(code.steps), 'exit': code.exit}

    @staticmethod
    def serialize(frame, layout):
        cells = []
        for index, (slot, offset) in enumerate(layout):
            if index != offset:
                raise EvaluationFault('bad non-dense offset')
            if slot in frame['arg']:
                cells.append(('arg', slot, frame['arg'][slot]))
            elif slot in frame['local']:
                cells.append(('local', slot, frame['local'][slot]))
            else:
                raise EvaluationFault('missing live word')
        return tuple(cells)

    @staticmethod
    def restore(cells, steps, exit):
        frame = {'arg': {}, 'local': {}, 'steps': steps, 'exit': exit}
        for kind, slot, value in cells:
            if slot in frame[kind]:
                raise EvaluationFault('duplicate restored word')
            frame[kind][slot] = value
        return frame

    def run(self):
        frame = {'arg': {}, 'local': {},
                 'steps': list(self.p.main), 'exit': self.p.exit}
        while True:
            if self.fuel == 0:
                raise FuelExhausted()
            self.fuel -= 1
            if frame['steps']:
                step = frame['steps'].pop(0)
                if step.op == 'sif0':
                    branch = step.yes if self.atom(step.args[0], frame) == 0 else step.no
                    frame['steps'] = list(branch) + frame['steps']
                elif step.op == 'sexecute':
                    arguments = tuple(self.atom(arg, frame) for arg in step.args)
                    if step.name:
                        frame['local'][step.dest] = (
                            'ffi', len(self.effects), step.name, arguments)
                        self.effects.append((len(self.effects), step.name, arguments))
                    else:
                        frame['local'][step.dest] = (
                            arguments[0] if len(arguments) == 1 else ('op', arguments))
                elif step.op == 'ssave':
                    if step.owner in self.heap:
                        raise EvaluationFault('duplicate environment')
                    self.heap[step.owner] = (
                        step.label, tuple(self.atom(x, frame) for x in step.args))
                elif step.op == 'scall':
                    callee = self.enter(step.label, step.owner, step.args, frame)
                    cells = self.serialize(frame, step.layout)
                    self.stack.append((cells, frame['steps'], frame['exit'], step.dest))
                    self.peak = max(self.peak, len(self.stack))
                    frame = callee
                else:
                    raise EvaluationFault('invalid instruction')
                continue
            finish = frame['exit']
            while finish.op == 'wexitif0':
                finish = finish.yes if self.atom(finish.atom, frame) == 0 else finish.no
            if finish.op == 'wtail':
                frame = self.enter(finish.label, finish.owner, finish.args, frame)
            elif finish.op == 'wreturn':
                value = self.atom(finish.atom, frame)
                if not self.stack:
                    return value, tuple(self.effects), self.peak
                cells, steps, exit, dest = self.stack.pop()
                frame = self.restore(cells, steps, exit)
                frame['local'][dest] = value
            else:
                raise EvaluationFault('invalid exit')


class Cycle10Tests(unittest.TestCase):
    def test_sources_integrated_and_independent(self):
        modules = [
            'Compiler.IR.StackRecursive', 'Compiler.Pass.WordToStack.Layout',
            'Compiler.Pass.WordToStack.Recursive',
            'Compiler.Proof.WordToStack.Representation',
            'Compiler.Proof.WordToStack.Translation',
            'Compiler.Proof.WordToStack.Evaluation',
            'Compiler.Proof.WordToStack.Simulation',
            'Compiler.Proof.WordToStack.Derivation',
            'Compiler.Driver.StackStage', 'Compiler.Test.StackCycle10',
        ]
        for name in modules:
            text = source(name)
            self.assertIn(f'module {name} where', text)
            self.assertNotIn('|||', text)
            self.assertNotIn('postulate', text)
            self.assertNotIn('undefined', text)
        for name in ('Compiler.Proof.WordToStack.Representation',
                     'Compiler.Proof.WordToStack.Translation',
                     'Compiler.Proof.WordToStack.Evaluation'):
            self.assertNotIn('import Compiler.Pass.WordToStack.', source(name))
        self.assertIn('prepare-recursive-stack-stage', source('Compiler.Driver.Pipeline'))
        self.assertIn('family-maturity WordToStack = CheckedModel',
                      source('Compiler.Proof.CakeML.Obligations'))
        self.assertIn('stack-stage-emits-machine-code? = False',
                      source('Compiler.Driver.StackStage'))

    def test_2000_randomized_traces(self):
        randomizer = random.Random(0xCA4E10)
        for _ in range(2000):
            p = fixture(randomizer.randrange(500000), randomizer.randrange(500000))
            word = produce_word(p)
            target = lower_stack(word)
            self.assertTrue(independently_audit_word(p, word))
            self.assertTrue(audit_stack(word, target))
            self.assertEqual(WordMachine(word, 120).run(), StackMachine(target, 120).run())

    def test_saved_cells_discard_dead_locals(self):
        p = fixture(5, 13)
        word = produce_word(p)
        stack = lower_stack(word)
        call = stack.main[3]
        self.assertEqual(call.op, 'scall')
        live = set(word.main[3].cutset)
        self.assertEqual({slot for slot, index in call.layout}, live)
        self.assertNotIn(call.dest, live)
        self.assertTrue(audit_stack(word, stack))

    def test_wrong_offset_and_duplicate_frame_rejected(self):
        word = produce_word(fixture(5, 13))
        stack = lower_stack(word)
        call = stack.main[3]
        mutations = [
            replace(call, layout=()),
            replace(call, layout=call.layout + (call.layout[0],)),
            replace(call, layout=tuple((slot, i+1) for slot,i in call.layout)),
            replace(call, layout=tuple(reversed(call.layout))),
            replace(call, layout=call.layout + ((0, len(call.layout)),)),
            replace(call, layout=call.layout + ((1, len(call.layout)),)),
            replace(call, label=999), replace(call, owner=999),
        ]
        for mutated in mutations:
            if mutated == call:
                continue
            proposal = replace(stack, main=stack.main[:3]+(mutated,)+stack.main[4:])
            self.assertFalse(audit_stack(word, proposal), mutated)

    def test_corrupt_frame_has_observable_runtime_consequence(self):
        original = produce_word(fixture(3, 7))
        good = lower_stack(original)
        normal = StackMachine(good, 120).run()
        self.assertEqual(normal, WordMachine(original, 120).run())
        source_call = original.main[3]
        self.assertGreater(len(source_call.cutset), 0)
        bad_call = replace(good.main[3], layout=())
        forged = replace(good, main=good.main[:3] + (bad_call,) + good.main[4:])
        self.assertFalse(audit_stack(original, forged))
        with self.assertRaises((EvaluationFault, KeyError)):
            StackMachine(forged, 120).run()

    def test_serialized_frame_contains_only_live_values(self):
        frame = {
            'arg': {2: 'arg-live', 6: 'arg-dead'},
            'local': {8: 'local-live', 12: 'local-dead'},
            'steps': [], 'exit': WordExit('wreturn'),
        }
        cells = StackMachine.serialize(frame, ((2, 0), (8, 1)))
        self.assertEqual(cells, (('arg', 2, 'arg-live'), ('local', 8, 'local-live')))
        restored = StackMachine.restore(cells, [], frame['exit'])
        self.assertEqual(restored['arg'], {2: 'arg-live'})
        self.assertEqual(restored['local'], {8: 'local-live'})
        self.assertNotIn(6, restored['arg'])
        self.assertNotIn(12, restored['local'])

    def test_ffi_changes_and_table_mutations_rejected(self):
        word = produce_word(fixture(4, 9))
        stack = lower_stack(word)
        changed_ffi = replace(stack.main[-1], name='forged')
        self.assertFalse(audit_stack(word, replace(
            stack, main=stack.main[:-1]+(changed_ffi,))))
        self.assertFalse(audit_stack(word, replace(stack, codes=stack.codes[:1])))
        self.assertFalse(audit_stack(word, replace(stack,
            codes=(replace(stack.codes[0], label=555),)+stack.codes[1:])))

    def test_nested_calls_and_branch_join(self):
        inner = Code(40,112,7,(),(11,),(),Exit('ret',atom=arg(11)))
        outer = Code(41,114,9,(),(11,),(
            Instr('word',dest=10,args=(lit(17),)),
            Instr('word',dest=11,args=(lit(28),)),
            Instr('call',dest=3,label=112,owner=7,args=(arg(11),)),
            Instr('if0',args=(lit(0),),
                yes=(Instr('word',dest=4,args=(local(10),),name='left'),),
                no=(Instr('word',dest=5,args=(local(11),),name='right'),)),
        ),Exit('ret',atom=local(3)))
        p = Program((inner,outer),(
            Instr('save',owner=7,label=112), Instr('save',owner=9,label=114),
            Instr('call',dest=8,label=114,owner=9,args=(lit(5),)),
        ),Exit('ret',atom=local(8)))
        word = produce_word(p)
        target = lower_stack(word)
        self.assertTrue(audit_stack(word, target))
        self.assertEqual(WordMachine(word, 150).run(), StackMachine(target, 150).run())
        self.assertEqual(WordMachine(word, 150).run()[2], 2)
        self.assertEqual(set(word.codes[1].steps[2].cutset), {44,48})

    def test_tail_call_does_not_allocate_continuation(self):
        tail = Code(40,112,7,(),(11,),(),Exit('tail',label=112,owner=7,args=(arg(11),)))
        p = Program((tail,),(
            Instr('save',owner=7,label=112),
            Instr('call',dest=1,label=112,owner=7,args=(lit(5),)),
        ),Exit('ret',atom=local(1)))
        word = produce_word(p)
        target = lower_stack(word)
        self.assertTrue(audit_stack(word,target))
        with self.assertRaises(FuelExhausted):
            WordMachine(word,90).run()
        with self.assertRaises(FuelExhausted):
            StackMachine(target,90).run()

    def test_frame_permutation_is_canonical(self):
        p = fixture(1,2)
        word = produce_word(p)
        target = lower_stack(word)
        for original, translated in zip(word.main,target.main):
            if original.op == 'wcall':
                self.assertEqual(translated.layout,
                    tuple((slot,i) for i,slot in enumerate(sorted(original.cutset))))


if __name__ == '__main__':
    unittest.main()
