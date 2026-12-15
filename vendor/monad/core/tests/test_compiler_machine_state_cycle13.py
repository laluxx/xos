"""Cycle 13: independent byte-level target model, ABI and ELF checks.

No monadc is installed here. These execute reference-emitted x86-64 bytes,
not Monad-produced object code, and prove no HOL4 or Monad kernel theorem.
"""
from __future__ import annotations

import random
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
import test_compiler_lab_to_x64_cycle12 as base  # noqa: E402

MASK = (1 << 64) - 1
RETURN_SENTINEL = MASK
START_RSP = 1048584


def read32(code, at):
    return struct.unpack_from('<i', code, at)[0]


def read64(code, at):
    return struct.unpack_from('<Q', code, at)[0]


def decode(code):
    """Reject all unrecognized/truncated instructions, track actual lengths."""
    regs_from_arg = {k: reg for k, reg in zip(base.INCOMING,
                              ('rdi', 'rsi', 'rdx', 'rcx', 'r8', 'r9'))}
    regs_to_arg = {k: reg for k, reg in zip(base.OUTGOING,
                            ('rdi', 'rsi', 'rdx', 'rcx', 'r8', 'r9'))}
    alu = {bytes.fromhex(k): name for k, name in (
        ('4c01d0', 'add'), ('4c29d0','sub'), ('490fafc2','mul'),
        ('4c21d0','and'), ('4c09d0','or'), ('4c31d0','xor'),
        ('4c39d00f94c00fb6c0','eq'))}
    ins = {}
    at = 0
    while at < len(code):
        tail = code[at:]
        if tail.startswith(b'\x55'):
            size, op = 1, ('push_rbp',)
        elif tail.startswith(b'\xc9'):
            size, op = 1, ('leave',)
        elif tail.startswith(b'\xc3'):
            size, op = 1, ('ret',)
        elif tail.startswith(bytes.fromhex('4889e5')):
            size, op = 3, ('mov_rbp_rsp',)
        elif tail.startswith(bytes.fromhex('48f7d8')):
            size, op = 3, ('neg',)
        elif tail.startswith(bytes.fromhex('4885c0')):
            size, op = 3, ('test_rax',)
        elif tail.startswith(bytes.fromhex('4881ec')) and len(tail) >= 7:
            size, op = 7, ('reserve', struct.unpack_from('<I', tail, 3)[0])
        elif tail.startswith(bytes.fromhex('48b8')) and len(tail) >= 10:
            size, op = 10, ('imm', 'rax', read64(code, at + 2))
        elif tail.startswith(bytes.fromhex('49ba')) and len(tail) >= 10:
            size, op = 10, ('imm', 'r10', read64(code, at + 2))
        elif tail.startswith(bytes.fromhex('488b85')) and len(tail) >= 7:
            size, op = 7, ('load', 'rax', read32(code, at + 3))
        elif tail.startswith(bytes.fromhex('4c8b95')) and len(tail) >= 7:
            size, op = 7, ('load', 'r10', read32(code, at + 3))
        elif tail.startswith(bytes.fromhex('488985')) and len(tail) >= 7:
            size, op = 7, ('store', read32(code, at + 3))
        elif tail.startswith(bytes.fromhex('0f84')) and len(tail) >= 6:
            size, op = 6, ('jz', read32(code, at + 2))
        elif tail.startswith(b'\xe8') and len(tail) >= 5:
            size, op = 5, ('call', read32(code, at + 1))
        elif tail.startswith(b'\xe9') and len(tail) >= 5:
            size, op = 5, ('jmp', read32(code, at + 1))
        elif tail[:3] in regs_from_arg:
            size, op = 3, ('mov', 'rax', regs_from_arg[tail[:3]])
        elif tail[:3] in regs_to_arg:
            size, op = 3, ('mov', regs_to_arg[tail[:3]], 'rax')
        elif next((b for b in alu if tail.startswith(b)), None) is not None:
            opcode = next(b for b in alu if tail.startswith(b))
            size, op = len(opcode), ('alu', alu[opcode])
        else:
            raise ValueError(f'invalid or truncated instruction at +0x{at:x}: {tail[:12].hex()}')
        ins[at] = (size, op)
        at += size
    for at, (size, op) in ins.items():
        if op[0] in ('jmp', 'jz', 'call') and at + size + op[1] not in ins:
            raise ValueError(f'transfer to non-instruction +0x{at+size+op[1]:x}')
    return ins


def interpret(code, fuel=50000):
    """Physical memory and real saved RIP, not a symbolic continuation list."""
    instructions = decode(code)
    regs = {'rbp': 0, 'rsp': START_RSP}
    mem = {START_RSP: RETURN_SENTINEL}
    at = 0
    zero = None
    max_depth = 0
    active_depth = 0
    for step in range(fuel):
        if at not in instructions:
            raise ValueError(f'bad program counter {at}')
        size, op = instructions[at]
        next_at = at + size
        kind = op[0]
        if kind == 'push_rbp':
            regs['rsp'] -= 8
            mem[regs['rsp']] = regs['rbp']
        elif kind == 'mov_rbp_rsp':
            regs['rbp'] = regs['rsp']
        elif kind == 'reserve':
            if op[1] % 16:
                raise ValueError('invalid frame alignment')
            regs['rsp'] -= op[1]
        elif kind == 'imm':
            regs[op[1]] = op[2]
        elif kind == 'load':
            address = regs['rbp'] + op[2]
            if address not in mem:
                raise ValueError(f'undefined word home {address}')
            regs[op[1]] = mem[address]
        elif kind == 'store':
            mem[regs['rbp'] + op[1]] = regs['rax']
        elif kind == 'mov':
            regs[op[1]] = regs[op[2]]
        elif kind == 'alu':
            left, right = regs['rax'], regs['r10']
            operations = {'add': lambda: left + right, 'sub': lambda: left - right,
                          'mul': lambda: left * right, 'and': lambda: left & right,
                          'or': lambda: left | right, 'xor': lambda: left ^ right,
                          'eq': lambda: int(left == right)}
            regs['rax'] = operations[op[1]]() & MASK
        elif kind == 'neg':
            regs['rax'] = -regs['rax'] & MASK
        elif kind == 'test_rax':
            zero = regs['rax'] == 0
        elif kind == 'jmp':
            next_at += op[1]
        elif kind == 'jz':
            if zero is None:
                raise ValueError('undefined zero flag')
            if zero:
                next_at += op[1]
        elif kind == 'call':
            if regs['rsp'] % 16:
                raise ValueError('misaligned call')
            regs['rsp'] -= 8
            mem[regs['rsp']] = next_at
            next_at += op[1]
            active_depth += 1
            max_depth = max(max_depth, active_depth)
        elif kind == 'leave':
            regs['rsp'] = regs['rbp']
            regs['rbp'] = mem[regs['rsp']]
            regs['rsp'] += 8
        elif kind == 'ret':
            saved = mem[regs['rsp']]
            regs['rsp'] += 8
            if saved == RETURN_SENTINEL:
                assert regs['rsp'] == START_RSP + 8, 'stack not restored'
                return regs['rax'], max_depth
            next_at = saved
            active_depth -= 1
        else:
            raise AssertionError(kind)
        if regs['rsp'] < 0:
            raise ValueError('stack underflow')
        at = next_at
    raise ValueError('fuel exhausted: inconclusive')


def negate_function(value):
    frame = bytes.fromhex('554889e54881ec') + base.i32(16)
    return frame + base.load(base.imm(value)) + bytes.fromhex('48f7d8') + \
        base.store(0) + base.load(base.loc(0)) + bytes.fromhex('c9c3')


def extract_text_from_object(code):
    if not shutil.which('gcc') or not shutil.which('objcopy') or not shutil.which('readelf'):
        raise unittest.SkipTest('GNU binutils are unavailable')
    with tempfile.TemporaryDirectory() as root:
        root = Path(root)
        source = root / 'image.S'
        source.write_text('.text\n.globl monad_entry\n.type monad_entry,@function\n'
                          'monad_entry:\n' + ''.join(
                            '.byte ' + ','.join(str(b) for b in code[i:i+16]) + '\n'
                            for i in range(0, len(code),16)) +
                          '.size monad_entry, .-monad_entry\n')
        output = root / 'image.o'
        subprocess.run(['gcc', '-c', str(source), '-o',str(output)], check=True,
                       capture_output=True, timeout=10)
        header = subprocess.check_output(['readelf','-h',str(output)], text=True, timeout=10)
        symbols = subprocess.check_output(['readelf','-s',str(output)], text=True,timeout=10)
        raw = root / 'text.bin'
        subprocess.run(['objcopy','--only-section=.text','-O','binary',str(output),str(raw)],
                       check=True, capture_output=True, timeout=10)
        return raw.read_bytes(),header,symbols


class Cycle13Tests(unittest.TestCase):
    def test_target_sources_import_no_instruction_selector(self):
        modules = ('Compiler.IR.X64Execution','Compiler.Proof.LabToX64.Decode',
                   'Compiler.Proof.LabToX64.MachineStep',
                   'Compiler.Proof.LabToX64.StateRelation',
                   'Compiler.Proof.LabToX64.MachineAudit',
                   'Compiler.Proof.LabToX64.MachineDerivation',
                   'Compiler.Test.MachineCycle13')
        for module in modules:
            content = base.mon(module)
            self.assertIn('module '+module+' where',content)
            self.assertNotIn('|||', content)
            self.assertNotIn('postulate', content)
            self.assertNotIn('undefined', content)
            self.assertNotIn('import Compiler.Pass.LabToX64.Encode',content)
            self.assertNotIn('import Compiler.Pass.LabToX64.Layout',content)
        self.assertIn('x64-machine-image-audit? selected installed',
                      base.mon('Compiler.Driver.NativeLab'))
        self.assertIn('NativeMachineAuditFailed',base.mon('Compiler.Driver.NativeLab'))
        self.assertIn('data MachineProgramCorrect :: LabProgram → NativeImage → Set',
                      base.mon('Compiler.Proof.LabToX64.MachineDerivation'))
        self.assertNotIn('MachineProgramCertificate :',
                         base.mon('Compiler.Proof.LabToX64.MachineDerivation'))

    def test_regression_negate_is_stored_after_operation(self):
        source = base.mon('Compiler.Pass.LabToX64.Encode')
        unary = source.split('native-compile-unary :',1)[1].split('native-unary-operation :',1)[0]
        self.assertLess(unary.index('native-unary-operation operation'),
                        unary.index('native-store-rax binder'))
        self.assertIn('[ loaded , native-literal body , stored ]',unary)
        for value in (0, 1, -1, 17, -17, (1<<63)-1, -(1<<63)):
            code = negate_function(value)
            self.assertEqual(interpret(code)[0],(-value)&MASK)
            self.assertEqual(base.run_native(code),(-value)&MASK)

    def test_machine_interpreter_agrees_with_native_calls_and_recursion(self):
        for value in (0, 1, 13, 99, 65537):
            prog = base.direct_call(value)
            code, _, _ = base.encode(prog)
            self.assertEqual(interpret(code)[0],base.model(prog))
            self.assertEqual(interpret(code)[0],base.run_native(code))
        for tail in (False, True):
            for n in (0, 1, 3, 7, 12, 40):
                prog = base.recursive_countdown(n,tail)
                code, _, _ = base.encode(prog)
                value, depth = interpret(code)
                self.assertEqual(value,base.model(prog))
                self.assertEqual(value,base.run_native(code))
                if tail:
                    self.assertEqual(depth,1)
                else:
                    self.assertEqual(depth,n+1)

    def test_randomized_byte_level_execution_matches_reference_source(self):
        randomizer = random.Random(0xCA13)
        for i in range(500):
            n = randomizer.randrange(0,42)
            tail = randomizer.choice((True,False))
            program = base.recursive_countdown(n,tail)
            code, positions, patches = base.encode(program)
            result, depth = interpret(code)
            self.assertEqual(result,base.model(program))
            for site, target, _ in patches:
                self.assertEqual(positions[target],site+4+struct.unpack_from('<i',code,site)[0])

    def test_invalid_instruction_and_middle_of_instruction_target_rejected(self):
        source, _, patches = base.encode(base.recursive_countdown(5))
        self.assertRaises(ValueError,decode,source[:-1])
        broken = bytearray(source)
        broken[0] = 0xCC
        self.assertRaises(ValueError,decode,bytes(broken))
        site, _, _ = patches[0]
        code = bytearray(source)
        struct.pack_into('<i',code,site,2-site-4)
        self.assertRaises(ValueError,decode,bytes(code))

    def test_invalid_home_memory_and_unaligned_call_rejected(self):
        code,_,_ = base.encode(base.direct_call(23))
        corrupted = bytearray(code)
        # Change SUB RSP, imm32 from an aligned frame into a misaligned one.
        self.assertEqual(corrupted[:7],bytes.fromhex('554889e54881ec'))
        struct.pack_into('<i',corrupted,7,7)
        self.assertRaises(ValueError,interpret,bytes(corrupted))
        # Decode a standalone LOAD without an initialized stack cell.
        rogue = bytes.fromhex('554889e54881ec10000000488b85f8ffffffc9c3')
        self.assertRaises(ValueError,interpret,rogue)

    def test_object_text_and_symbol_readback(self):
        code,_,_=base.encode(base.direct_call(37))
        raw, header, symtab = extract_text_from_object(code)
        self.assertEqual(raw,code)
        self.assertIn('REL (Relocatable file)',header)
        self.assertIn('Advanced Micro Devices X86-64',header)
        self.assertIn('monad_entry',symtab)
        self.assertEqual(interpret(raw)[0],37)


if __name__=='__main__':
    unittest.main()
