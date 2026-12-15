"""Cycle 12: independent x86-64 reference emitter and native execution.

This is a Python test model of the restricted Monad LabLang-to-x64 design.
It does NOT compile Monad source with monadc, replay a Monad kernel proof,
or establish the CakeML HOL4 asm_to_target theorem.
"""
from __future__ import annotations

from dataclasses import dataclass, replace
from pathlib import Path
import random
import shutil
import struct
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


def mon(name):
    return (ROOT / (name.replace('.', '/') + '.mon')).read_text()


@dataclass(frozen=True)
class Block:
    section: int | None
    label: int
    op: str
    args: tuple = ()
    next: int | None = None
    yes: int | None = None
    no: int | None = None


@dataclass(frozen=True)
class Section:
    label: int | None
    formals: tuple[int, ...]
    blocks: tuple[Block, ...]
    entry: int = 0


@dataclass(frozen=True)
class Program:
    main: Section
    functions: tuple[Section, ...]
    owners: tuple[tuple[int, int], ...]


def imm(n): return ('imm', n)


def param(n): return ('p', n)


def loc(n): return ('l', n)


def addr(section, index): return (section, index)


def i32(n): return struct.pack('<i', n)


def i64(n): return struct.pack('<q', n)


def frame_bound(section):
    upper = max(section.formals, default=-1) + 1
    for block in section.blocks:
        for x in block.args:
            if isinstance(x, tuple) and len(x) == 2 and x[0] in ('p', 'l'):
                upper = max(upper, x[1] + 1)
        if block.op in ('copy', 'add', 'sub', 'call'):
            upper = max(upper, block.args[0] + 1)
    if upper > 96:
        raise ValueError('unbounded physical frame')
    return 8 * (upper + (upper & 1))


def load(atom, right=False):
    kind, value = atom
    if kind == 'imm':
        return (b'\x49\xba' if right else b'\x48\xb8') + i64(value)
    if kind not in ('p', 'l') or not 0 <= value < 96:
        raise ValueError('invalid word atom')
    disp = i32(-8 * (value + 1))
    return (bytes.fromhex('4c8b95') if right else bytes.fromhex('488b85')) + disp


def store(slot):
    if not 0 <= slot < 96:
        raise ValueError('invalid word home')
    return bytes.fromhex('488985') + i32(-8 * (slot + 1))


OUTGOING = [bytes.fromhex(x) for x in (
    '4889c7', '4889c6', '4889c2', '4889c1', '4989c0', '4989c1')]
INCOMING = [bytes.fromhex(x) for x in (
    '4889f8', '4889f0', '4889d0', '4889c8', '4c89c0', '4c89c8')]


def args_code(args):
    if len(args) > 6:
        raise ValueError('SysV subset allows at most six word arguments')
    return b''.join(load(arg) + OUTGOING[i] for i, arg in enumerate(args))


def section_map(p):
    return {None: p.main, **{c.label: c for c in p.functions}}


def validate(p):
    sections = section_map(p)
    if len(sections) != len(p.functions) + 1 or p.main.formals:
        return False
    owners = dict(p.owners)
    if len(owners) != len(p.owners) or any(k not in sections for k in owners.values()):
        return False
    for s in sections.values():
        if len(s.formals) > 6 or not s.blocks:
            return False
        labels = {b.label for b in s.blocks}
        if len(labels) != len(s.blocks) or s.entry not in labels:
            return False
        try:
            frame_bound(s)
        except ValueError:
            return False
        for b in s.blocks:
            if b.section != s.label:
                return False
            if b.op in ('copy','add','sub','call','save'):
                if b.next not in labels:
                    return False
            if b.op == 'branch' and (b.yes not in labels or b.no not in labels):
                return False
            if b.op in ('call','tail'):
                _, target, owner, arguments = b.args
                if owner not in owners or owners[owner] != target or target not in sections:
                    return False
                if len(arguments) != len(sections[target].formals):
                    return False
            if b.op == 'save' and (s.label is not None or b.args[1] not in owners.values()):
                return False
            if b.op not in ('copy','add','sub','call','tail','save','branch','ret'):
                return False
    return True


def model(p, fuel=10000):
    """Independent reference state machine, unrelated to selected x64 bytes."""
    if not validate(p):
        raise ValueError('not admitted')
    sections = section_map(p)
    graph = {addr(s.label, b.label): b for s in sections.values() for b in s.blocks}
    owners = dict(p.owners)
    pc = addr(None, p.main.entry)
    frame = {}
    continuation = []
    captures = set()
    for _ in range(fuel):
        b = graph[pc]
        def value(atom):
            return atom[1] if atom[0] == 'imm' else frame[atom[1]]
        if b.op == 'save':
            owner, code = b.args
            if owner in captures or owners[owner] != code:
                raise ValueError('duplicate or forged owner')
            captures.add(owner)
            pc = addr(b.section, b.next)
        elif b.op == 'copy':
            dst, a = b.args
            frame[dst] = value(a) & ((1 << 64) - 1)
            pc = addr(b.section,b.next)
        elif b.op in ('add','sub'):
            dst, x, y = b.args
            frame[dst] = ((value(x) + value(y)) if b.op == 'add'
                          else (value(x) - value(y))) & ((1 << 64) - 1)
            pc = addr(b.section,b.next)
        elif b.op == 'branch':
            pc = addr(b.section,b.yes if value(b.args[0]) == 0 else b.no)
        elif b.op in ('call','tail'):
            dst, target, owner, args = b.args
            if owner not in captures:
                raise ValueError('owner not installed')
            actual = [value(a) for a in args]
            if b.op == 'call':
                continuation.append((dict(frame), addr(b.section,b.next), dst))
            frame = dict(zip(sections[target].formals, actual))
            pc = addr(target,sections[target].entry)
        elif b.op == 'ret':
            result = value(b.args[0])
            if not continuation:
                return result
            frame, pc, dst = continuation.pop()
            frame[dst] = result
    raise ValueError('exhausted fuel')


def encode(p):
    """Two-pass reference assembler: text, positions and resolved links."""
    if not validate(p):
        raise ValueError('source rejected')
    sections = [p.main] + list(p.functions)
    code = bytearray()
    positions = {}
    fixes = []

    def emit(raw):
        code.extend(raw)

    def link(raw, displacement, target):
        begin = len(code)
        emit(raw)
        fixes.append((begin + displacement, target))

    for section in sections:
        frame = frame_bound(section)
        ordered = sorted(section.blocks, key=lambda b: (b.label != section.entry, b.label))
        for b in ordered:
            place = addr(section.label, b.label)
            if place in positions:
                raise ValueError('duplicate address')
            positions[place] = len(code)
            if b.label == section.entry:
                emit(bytes.fromhex('554889e54881ec') + i32(frame))
                for i, slot in enumerate(section.formals):
                    emit(INCOMING[i] + store(slot))
            if b.op == 'save':
                link(b'\xe9\0\0\0\0',1,addr(b.section,b.next))
            elif b.op == 'copy':
                dst, atom = b.args
                emit(load(atom) + store(dst))
                link(b'\xe9\0\0\0\0',1,addr(b.section,b.next))
            elif b.op in ('add','sub'):
                dst, first, second = b.args
                op = bytes.fromhex('4c01d0' if b.op == 'add' else '4c29d0')
                emit(load(first) + load(second,True) + op + store(dst))
                link(b'\xe9\0\0\0\0',1,addr(b.section,b.next))
            elif b.op == 'branch':
                emit(load(b.args[0]) + bytes.fromhex('4885c0'))
                link(bytes.fromhex('0f8400000000'),2,addr(b.section,b.yes))
                link(b'\xe9\0\0\0\0',1,addr(b.section,b.no))
            elif b.op in ('call','tail'):
                dst, target, _, args = b.args
                emit(args_code(args))
                if b.op == 'tail':
                    emit(b'\xc9')
                    link(b'\xe9\0\0\0\0',1,addr(target,sections_map_entry(p,target)))
                else:
                    link(b'\xe8\0\0\0\0',1,addr(target,sections_map_entry(p,target)))
                    emit(store(dst))
                    link(b'\xe9\0\0\0\0',1,addr(b.section,b.next))
            elif b.op == 'ret':
                emit(load(b.args[0]) + bytes.fromhex('c9c3'))
    patches = []
    for site,target in fixes:
        if target not in positions:
            raise ValueError('unresolved label')
        delta = positions[target] - site - 4
        code[site:site+4] = i32(delta)
        patches.append((site,target,delta))
    return bytes(code), positions, tuple(patches)


def sections_map_entry(p, target):
    return section_map(p)[target].entry


def run_native(code):
    """Run *only* generated test code in a child process (faults stay isolated)."""
    if shutil.which('gcc') is None:
        raise unittest.SkipTest('gcc unavailable')
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        obj = root/'program.o'
        assembly = root/'program.S'
        assembly.write_text('.text\n.globl monad_entry\n.type monad_entry,@function\n'
                            'monad_entry:\n' + ''.join(
                                '  .byte '+','.join(str(x) for x in code[i:i+16])+'\n'
                                for i in range(0,len(code),16)) +
                            '.size monad_entry, .-monad_entry\n')
        harness = root/'harness.c'
        harness.write_text('#include <stdio.h>\n#include <stdint.h>\n'
                           'extern uint64_t monad_entry(void);\n'
                           'int main(void) { printf("%llu\\n", '
                           '(unsigned long long)monad_entry()); return 0; }\n')
        subprocess.run(['gcc','-c',str(assembly),'-o',str(obj)],check=True,
                       capture_output=True,timeout=10)
        subprocess.run(['gcc','-no-pie',str(harness),str(obj),'-o',str(root/'run')],
                       check=True,capture_output=True,timeout=10)
        process = subprocess.run([str(root/'run')],capture_output=True,text=True,timeout=10)
        if process.returncode:
            raise AssertionError(f'native code exited {process.returncode}: {process.stderr}')
        return int(process.stdout.strip())


def direct_call(n):
    main = Section(None,(),(
        Block(None,0,'save',(7,112),next=1),
        Block(None,1,'call',(24,112,7,(imm(n),)),next=2),
        Block(None,2,'ret',(loc(24),)),
    ))
    fn = Section(112,(42,),(
        Block(112,0,'ret',(param(42),)),
    ))
    return Program(main,(fn,),((7,112),))


def recursive_countdown(n, tail=True):
    main = Section(None,(),(
        Block(None,0,'save',(7,112),next=1),
        Block(None,1,'call',(24,112,7,(imm(n),)),next=2),
        Block(None,2,'ret',(loc(24),)),
    ))
    func = Section(112,(42,),(
        Block(112,0,'branch',(param(42),),yes=1,no=2),
        Block(112,1,'ret',(imm(37),)),
        Block(112,2,'sub',(16,param(42),imm(1)),next=3),
        Block(112,3,'tail' if tail else 'call',
              (24,112,7,(loc(16),)),next=None if tail else 4),
        *((Block(112,4,'ret',(loc(24),)),) if not tail else ()),
    ))
    return Program(main,(func,),((7,112),))


class Cycle12Tests(unittest.TestCase):
    def test_sources_are_real_and_proofs_do_not_import_producer(self):
        modules = [
            'Compiler.IR.NativeLab', 'Compiler.Pass.LabToX64.Frame',
            'Compiler.Pass.LabToX64.Encode','Compiler.Pass.LabToX64.Layout',
            'Compiler.Proof.LabToX64.Admission','Compiler.Proof.LabToX64.Audit',
            'Compiler.Proof.LabToX64.Relocation',
            'Compiler.Proof.LabToX64.Derivation',
            'Compiler.Driver.NativeLab','Compiler.Test.NativeCycle12',
        ]
        for module in modules:
            contents = mon(module)
            self.assertIn(f'module {module} where',contents)
            self.assertNotIn('|||',contents)
            self.assertNotIn('postulate',contents)
            self.assertNotIn('undefined',contents)
        audit = mon('Compiler.Proof.LabToX64.Audit')
        self.assertNotIn('import Compiler.Pass.LabToX64.Encode',audit)
        self.assertNotIn('import Compiler.Pass.LabToX64.Layout',audit)
        self.assertIn('native-relocation-audit?',audit)
        pipeline = mon('Compiler.Driver.Pipeline')
        self.assertIn('CompileRecursiveScalarNative',pipeline)
        self.assertIn('prepare-recursive-native',pipeline)
        self.assertIn('family-maturity LabToTarget = CheckedModel',
                      mon('Compiler.Proof.CakeML.Obligations'))

    def test_real_x86_direct_call_and_return(self):
        for n in (0, 1, 13, 65537, 4000000000):
            p = direct_call(n)
            code, places, fixes = encode(p)
            self.assertEqual(places[(None,0)], 0)
            self.assertTrue(any(code[site-1] == 0xe8 for site,_,_ in fixes))
            self.assertEqual(run_native(code), model(p))

    def test_six_argument_sysv_register_roundtrip(self):
        formals = (2, 6, 10, 14, 18, 22)
        main = Section(None,(),(
            Block(None,0,'save',(7,112),next=1),
            Block(None,1,'call',(24,112,7,tuple(imm(x) for x in (10,20,30,40,50,60))),next=2),
            Block(None,2,'ret',(loc(24),)),
        ))
        func = Section(112,formals,(Block(112,0,'ret',(param(22),)),))
        program = Program(main,(func,),((7,112),))
        code,_,_ = encode(program)
        self.assertEqual(model(program),60)
        self.assertEqual(run_native(code),60)

    def test_two_calls_preserve_caller_stack_homes(self):
        p = direct_call(19)
        blocks = (
            p.main.blocks[0],
            p.main.blocks[1],
            Block(None,2,'call',(28,112,7,(loc(24),)),next=3),
            Block(None,3,'ret',(loc(28),)),
        )
        p = replace(p, main=replace(p.main, blocks=blocks))
        self.assertEqual(run_native(encode(p)[0]),model(p))

    def test_real_native_tail_calls_keep_frame_unbounded_by_depth(self):
        for n in (0, 1, 2, 9, 70, 1200):
            p = recursive_countdown(n)
            code, _, patches = encode(p)
            self.assertEqual(run_native(code), model(p, fuel=10000))
            self.assertTrue(any(code[site-1] == 0xe9 for site,_,_ in patches))

    def test_real_native_nontail_recursion_restores_callers(self):
        for n in (0, 1, 2, 7, 35):
            p = recursive_countdown(n, tail=False)
            code, _, _ = encode(p)
            self.assertEqual(run_native(code), model(p, fuel=10000))

    def test_one_thousand_randomized_relative_jump_and_call_skeletons(self):
        rng = random.Random(0xC12E)
        for _ in range(1000):
            p = recursive_countdown(rng.randrange(70),bool(rng.randrange(2)))
            code, positions, patches = encode(p)
            self.assertEqual(len(positions), len(p.main.blocks)+sum(len(f.blocks) for f in p.functions))
            for site,target,delta in patches:
                self.assertEqual(positions[target],site+4+struct.unpack_from('<i',code,site)[0])
                self.assertEqual(delta,positions[target]-(site+4))

    def test_rejects_unsupported_dynamic_or_oversized_inputs(self):
        base = direct_call(5)
        self.assertFalse(validate(replace(base,owners=((7,112),(7,112)))))
        self.assertFalse(validate(replace(base,main=replace(base.main,formals=(2,)))))
        call = base.main.blocks[1]
        invalid = replace(call,args=(24,112,999,(imm(5),)))
        self.assertFalse(validate(replace(base,main=replace(base.main,blocks=(base.main.blocks[0],invalid,base.main.blocks[2])))))
        self.assertFalse(validate(replace(base,functions=(replace(base.functions[0],formals=(100,)),))))
        self.assertFalse(validate(replace(base,functions=(replace(base.functions[0],blocks=()),))))

    def test_encoding_samples_and_branch_offset_sign(self):
        p = recursive_countdown(4)
        code, positions, patches = encode(p)
        self.assertTrue(code.startswith(bytes.fromhex('554889e5')))
        self.assertTrue(any(delta < 0 for _,_,delta in patches))
        self.assertTrue(any(code[site-2:site] == b'\x0f\x84' for site,_,_ in patches))
        self.assertEqual(run_native(code), 37)


if __name__ == '__main__':
    unittest.main()
