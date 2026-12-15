"""Cycle 09 DataLang→WordLang: independent liveness and pruned-frame semantics.

These Python models are executable regression oracles, not Monad compiler
executions, HOL4 theorems, or native-kernel proof checking.
"""
from __future__ import annotations

from dataclasses import dataclass, replace
from pathlib import Path
import random
import re
import unittest

from test_compiler_recursion_cycle08 import (
    Instr, Exit, Code, Program, fixture, lower, source_admitted,
    TargetMachine, FuelExhausted, EvaluationFault, lit, arg, local,
)

ROOT = Path(__file__).resolve().parents[1]


def mon(name: str) -> str:
    return (ROOT / (name.replace('.', '/') + '.mon')).read_text()


def word_slot(a):
    kind, x = a
    if kind == 'arg':
        return ('arg', 4 * x + 2)
    if kind == 'local':
        return ('local', 4 * x + 4)
    return a


def used_atom(atom):
    if atom[0] == 'arg':
        return {4 * atom[1] + 2}
    if atom[0] == 'local':
        return {4 * atom[1] + 4}
    return set()


def used_exit(e):
    if e.op == 'ret':
        return used_atom(e.atom)
    if e.op == 'tail':
        return set().union(*(used_atom(a) for a in e.args)) if e.args else set()
    if e.op == 'if0':
        return used_atom(e.atom) | used_exit(e.yes) | used_exit(e.no)
    raise AssertionError(e.op)


def producer_live(steps, live_out):
    live = set(live_out)
    for step in reversed(steps):
        if step.op in ('call', 'word'):
            live.discard(4 * step.dest + 4)
            for a in step.args:
                live |= used_atom(a)
        elif step.op == 'save':
            for a in step.args:
                live |= used_atom(a)
        elif step.op == 'if0':
            live = (used_atom(step.args[0]) |
                    producer_live(step.yes, live) |
                    producer_live(step.no, live))
        else:
            raise AssertionError(step.op)
    return live


@dataclass(frozen=True)
class WordInstr:
    op: str
    dest: int = 0
    label: int = 0
    owner: int = 0
    args: tuple = ()
    cutset: tuple = ()
    yes: tuple = ()
    no: tuple = ()
    name: str = ''


@dataclass(frozen=True)
class WordExit:
    op: str
    atom: tuple = ('lit', 0)
    label: int = 0
    owner: int = 0
    args: tuple = ()
    yes: 'WordExit | None' = None
    no: 'WordExit | None' = None


@dataclass(frozen=True)
class WordCode:
    source: int
    label: int
    owner: int
    captures: tuple[int, ...]
    args: tuple[int, ...]
    steps: tuple[WordInstr, ...]
    exit: WordExit


@dataclass(frozen=True)
class WordProgram:
    codes: tuple[WordCode, ...]
    main: tuple[WordInstr, ...]
    exit: WordExit


def produce_word(p: Program) -> WordProgram:
    """Producer implementation uses a backward live-out annotation."""
    def exit_word(e):
        return WordExit({'ret': 'wreturn', 'tail': 'wtail', 'if0': 'wexitif0'}[e.op],
            atom=word_slot(e.atom), label=e.label, owner=e.owner,
            args=tuple(word_slot(a) for a in e.args),
            yes=exit_word(e.yes) if e.yes else None,
            no=exit_word(e.no) if e.no else None)

    def steps_word(steps, later):
        next_live = set(later)
        translated = []
        for step in reversed(steps):
            if step.op == 'call':
                cut = tuple(sorted(next_live - {4 * step.dest + 4}))
            else:
                cut = ()
            translated.append(WordInstr(
                {'save': 'wsave', 'word': 'wexecute', 'call': 'wcall', 'if0': 'wif0'}[step.op],
                dest=4 * step.dest + 4, label=step.label, owner=step.owner,
                args=tuple(word_slot(a) for a in step.args), cutset=cut,
                yes=steps_word(step.yes, next_live) if step.op == 'if0' else (),
                no=steps_word(step.no, next_live) if step.op == 'if0' else (),
                name=step.name))
            next_live = producer_live((step,), next_live)
        return tuple(reversed(translated))

    return WordProgram(tuple(WordCode(c.source, c.label, c.owner,
        tuple(4 * x + 2 for x in c.captures),
        tuple(4 * x + 2 for x in c.args),
        steps_word(c.steps, used_exit(c.exit)), exit_word(c.exit))
        for c in p.codes),
        steps_word(p.main, used_exit(p.exit)), exit_word(p.exit))


def independently_audit_word(p: Program, w: WordProgram) -> bool:
    """Independent verifier never runs the producer or producer_live."""
    def before(steps, tail):
        state = set(tail)
        for x in reversed(steps):
            if x.op in ('word', 'call'):
                state -= {4 * x.dest + 4}
                state.update(s for atom in x.args for s in used_atom(atom))
            elif x.op == 'save':
                state.update(s for atom in x.args for s in used_atom(atom))
            elif x.op == 'if0':
                state = (used_atom(x.args[0]) |
                    before(x.yes, state) | before(x.no, state))
            else:
                return {-1}
        return state

    def exit_eq(e, out):
        if {'ret':'wreturn','tail':'wtail','if0':'wexitif0'}[e.op] != out.op:
            return False
        if out.atom != word_slot(e.atom) or e.label != out.label or e.owner != out.owner:
            return False
        if out.args != tuple(map(word_slot, e.args)):
            return False
        if e.op == 'if0':
            return exit_eq(e.yes, out.yes) and exit_eq(e.no, out.no)
        return out.yes is None and out.no is None

    def steps_eq(original, target, future):
        if len(original) != len(target):
            return False
        for i, (source, result) in enumerate(zip(original, target)):
            expected_kind = {'save':'wsave','word':'wexecute',
                             'call':'wcall','if0':'wif0'}[source.op]
            if (result.op != expected_kind or result.dest != 4 * source.dest + 4 or
                result.label != source.label or result.owner != source.owner or
                result.name != source.name or
                result.args != tuple(word_slot(a) for a in source.args)):
                return False
            if source.op == 'call':
                live = before(original[i+1:], future) - {4 * source.dest + 4}
                if len(result.cutset) != len(set(result.cutset)) or set(result.cutset) != live:
                    return False
            elif result.cutset:
                return False
            if source.op == 'if0':
                following = before(original[i+1:], future)
                if not steps_eq(source.yes, result.yes, following):
                    return False
                if not steps_eq(source.no, result.no, following):
                    return False
            elif result.yes or result.no:
                return False
        return True

    if len(p.codes) != len(w.codes):
        return False
    for source, target in zip(p.codes, w.codes):
        if (source.source != target.source or source.label != target.label or
            source.owner != target.owner or
            target.captures != tuple(4 * x + 2 for x in source.captures) or
            target.args != tuple(4 * x + 2 for x in source.args) or
            not exit_eq(source.exit, target.exit) or
            not steps_eq(source.steps, target.steps, used_exit(source.exit))):
            return False
    return exit_eq(p.exit, w.exit) and steps_eq(p.main, w.main, used_exit(p.exit))


class WordMachine:
    """Separate CEK evaluator. Saved continuations physically drop dead slots."""
    def __init__(self, p: WordProgram, fuel: int):
        self.p = p
        self.codes = {c.label:c for c in p.codes}
        self.heap = {}
        self.events = []
        self.stack = []
        self.peak = 0
        self.fuel = fuel

    def resolve(self, atom, frame):
        namespace, value = atom
        if namespace == 'lit':
            return value
        return frame[namespace][value]

    def enter(self, label, owner, args, caller):
        if owner not in self.heap or self.heap[owner][0] != label:
            raise EvaluationFault()
        code = self.codes[label]
        vals = tuple(self.resolve(atom, caller) for atom in args)
        captured = self.heap[owner][1]
        if len(vals) != len(code.args) or len(captured) != len(code.captures):
            raise EvaluationFault()
        return dict(arg=dict(zip(code.captures + code.args, captured + vals)),
                    local={}, steps=list(code.steps), exit=code.exit)

    def run(self):
        frame = dict(arg={}, local={}, steps=list(self.p.main), exit=self.p.exit)
        while True:
            if self.fuel <= 0:
                raise FuelExhausted()
            self.fuel -= 1
            if frame['steps']:
                step = frame['steps'].pop(0)
                if step.op == 'wif0':
                    branch = step.yes if self.resolve(step.args[0], frame) == 0 else step.no
                    frame['steps'] = list(branch) + frame['steps']
                elif step.op == 'wexecute':
                    vals = tuple(self.resolve(a,frame) for a in step.args)
                    if step.name:
                        frame['local'][step.dest] = ('ffi',len(self.events),step.name,vals)
                        self.events.append((len(self.events),step.name,vals))
                    else:
                        frame['local'][step.dest] = vals[0] if len(vals)==1 else ('op',vals)
                elif step.op == 'wsave':
                    if step.owner in self.heap:
                        raise EvaluationFault()
                    self.heap[step.owner] = (step.label,
                        tuple(self.resolve(atom,frame) for atom in step.args))
                elif step.op == 'wcall':
                    callee = self.enter(step.label,step.owner,step.args,frame)
                    cut = set(step.cutset)
                    saved = dict(arg={k:v for k,v in frame['arg'].items() if k in cut},
                                 local={k:v for k,v in frame['local'].items() if k in cut},
                                 steps=frame['steps'],exit=frame['exit'])
                    self.stack.append((saved,step.dest))
                    self.peak = max(self.peak,len(self.stack))
                    frame = callee
                else:
                    raise EvaluationFault()
                continue
            e = frame['exit']
            while e.op == 'wexitif0':
                e = e.yes if self.resolve(e.atom,frame)==0 else e.no
            if e.op == 'wtail':
                frame = self.enter(e.label,e.owner,e.args,frame)
            elif e.op == 'wreturn':
                ret = self.resolve(e.atom,frame)
                if not self.stack:
                    return ret,tuple(self.events),self.peak
                frame,dest = self.stack.pop()
                frame['local'][dest] = ret
            else:
                raise EvaluationFault()


class Cycle09Tests(unittest.TestCase):
    def test_monad_source_and_no_circular_checks(self):
        modules = [
            'Compiler.IR.WordRecursive', 'Compiler.Pass.DataToWord.Live',
            'Compiler.Pass.DataToWord.Recursive',
            'Compiler.Proof.DataToWord.Liveness',
            'Compiler.Proof.DataToWord.Translation',
            'Compiler.Proof.DataToWord.Evaluation',
            'Compiler.Proof.DataToWord.Simulation',
            'Compiler.Proof.DataToWord.Derivation',
            'Compiler.Driver.WordStage', 'Compiler.Test.WordCycle09',
        ]
        for name in modules:
            source=mon(name)
            self.assertIn(f'module {name} where',source)
            self.assertNotIn('|||',source)
            self.assertNotIn('undefined',source)
            self.assertRegex(source, r'\n\n\n[a-z][a-z0-9-]+ : ')
        for name in ('Compiler.Proof.DataToWord.Liveness',
                     'Compiler.Proof.DataToWord.Translation',
                     'Compiler.Proof.DataToWord.Evaluation'):
            self.assertNotIn('import Compiler.Pass.DataToWord.',mon(name))
        self.assertIn('word-save-live cutset words',mon('Compiler.Proof.DataToWord.Evaluation'))
        self.assertIn('proof-exact-set cutset',mon('Compiler.Proof.DataToWord.Translation'))

    def test_driver_and_proof_status_are_explicit(self):
        pipeline = mon('Compiler.Driver.Pipeline')
        driver = mon('Compiler.Driver.WordStage')
        ledger = mon('Compiler.Proof.CakeML.Obligations')
        self.assertIn('prepare-recursive-word',pipeline)
        self.assertIn('prepare-recursive-stage fuel source',driver)
        self.assertIn('verify-word-translation',driver)
        self.assertIn('verify-word-simulation',driver)
        self.assertIn('word-stage-emits-machine-code? = False',driver)
        self.assertIn('family-maturity DataToWord = CheckedModel',ledger)
        self.assertIn('WordFuelInconclusive',mon('Compiler.Proof.DataToWord.Simulation'))

    def test_two_thousand_randomized_call_frame_observations(self):
        rng = random.Random(0xCA4E09)
        for _ in range(2000):
            p = fixture(rng.randint(0,100000),rng.randint(0,100000))
            word = produce_word(p)
            self.assertTrue(independently_audit_word(p,word))
            source = TargetMachine(lower(p),100).run()
            target = WordMachine(word,100).run()
            self.assertEqual(source,target)
            call1,call2 = word.main[2], word.main[3]
            self.assertNotIn(call1.dest,call1.cutset)
            self.assertNotIn(call2.dest,call2.cutset)
            self.assertIn(call1.dest,call2.cutset)

    def test_live_input_and_dead_local_are_distinguished(self):
        inner = Code(40,112,7,(),(11,),(),Exit('ret',atom=arg(11)))
        outer = Code(41,114,9,(),(11,),(
            Instr('word',dest=5,args=(lit(123),)),
            Instr('call',dest=2,label=112,owner=7,args=(arg(11),)),
            Instr('word',dest=3,args=(arg(11),),name='again'),
        ),Exit('ret',atom=local(2)))
        p = Program((inner,outer),(
            Instr('save',owner=7,label=112),Instr('save',owner=9,label=114),
            Instr('call',dest=8,label=114,owner=9,args=(lit(5),)),
        ),Exit('ret',atom=local(8)))
        word = produce_word(p)
        self.assertTrue(independently_audit_word(p,word))
        call = word.codes[1].steps[1]
        self.assertIn(4*11+2,call.cutset)
        self.assertNotIn(4*5+4,call.cutset)
        self.assertNotIn(call.dest,call.cutset)
        self.assertEqual(TargetMachine(lower(p),100).run(),WordMachine(word,100).run())
        forged = replace(call,cutset=())
        broken_code=replace(word.codes[1],steps=word.codes[1].steps[:1]+(forged,)+word.codes[1].steps[2:])
        broken=replace(word,codes=(word.codes[0],broken_code))
        self.assertFalse(independently_audit_word(p,broken))
        with self.assertRaises(KeyError):
            WordMachine(broken,100).run()

    def test_adversarial_cutsets_and_slot_aliases(self):
        p = fixture(3,7)
        word = produce_word(p)
        self.assertTrue(independently_audit_word(p,word))
        call = word.main[3]
        mutations = [
            replace(call,cutset=()),
            replace(call,cutset=call.cutset+(call.cutset[0],)),
            replace(call,cutset=call.cutset+(0,)),
            replace(call,cutset=call.cutset+(1,)),
            replace(call,dest=call.dest+2),
            replace(call,args=(('arg',2),)),
            replace(call,label=100),
            replace(call,owner=111),
        ]
        for altered in mutations:
            bad=replace(word,main=word.main[:3]+(altered,)+word.main[4:])
            self.assertFalse(independently_audit_word(p,bad),altered)
        wrong_ffi=replace(word.main[-1],name='other')
        self.assertFalse(independently_audit_word(p,replace(word,main=word.main[:-1]+(wrong_ffi,))))
        bad_code=replace(word.codes[0],label=998)
        self.assertFalse(independently_audit_word(p,replace(word,codes=(bad_code,word.codes[1]))))

    def test_branch_liveness_is_union_not_runtime_path(self):
        callee = Code(40,112,7,(),(11,),(),Exit('ret',atom=arg(11)))
        p = Program((callee,),(
            Instr('save',owner=7,label=112),
            Instr('word',dest=10,args=(lit(7),)),
            Instr('word',dest=11,args=(lit(8),)),
            Instr('call',dest=3,label=112,owner=7,args=(lit(0),)),
            Instr('if0',args=(lit(0),),
                yes=(Instr('word',dest=7,args=(local(10),),name='left'),),
                no=(Instr('word',dest=8,args=(local(11),),name='right'),)),
        ),Exit('ret',atom=local(3)))
        word=produce_word(p)
        self.assertTrue(independently_audit_word(p,word))
        self.assertEqual(set(word.main[3].cutset),{4*10+4,4*11+4})
        self.assertEqual(TargetMachine(lower(p),100).run(),WordMachine(word,100).run())

    def test_fuel_exhaustion_is_inconclusive_not_equivalence(self):
        looping=Code(40,112,7,(),(11,),(),Exit('tail',label=112,owner=7,args=(arg(11),)))
        p=Program((looping,),(
            Instr('save',owner=7,label=112),
            Instr('call',dest=1,label=112,owner=7,args=(lit(5),)),
        ),Exit('ret',atom=local(1)))
        word=produce_word(p)
        self.assertTrue(independently_audit_word(p,word))
        with self.assertRaises(FuelExhausted):
            TargetMachine(lower(p),80).run()
        with self.assertRaises(FuelExhausted):
            WordMachine(word,80).run()

    def test_slot_domains_are_disjoint_for_first_thousand_names(self):
        params={4*n+2 for n in range(1000)}
        locals_={4*n+4 for n in range(1000)}
        self.assertFalse(params & locals_)
        self.assertNotIn(0,params | locals_)
        self.assertNotIn(1,params | locals_)


if __name__=='__main__':
    unittest.main()
