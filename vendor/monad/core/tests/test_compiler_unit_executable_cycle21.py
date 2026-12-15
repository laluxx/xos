"""Cycle 21 independent reference models, source audits and ELF integration.

No assertion here is evidence of native Monad compilation, Agda-kernel
admission, or a mechanized source-to-machine simulation theorem. Python
reimplements the intended checks; GNU as supplies independent ELF fixtures.
"""

from __future__ import annotations

from collections import Counter
from dataclasses import dataclass, replace
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import platform
import random
import shutil
import subprocess
import unittest

from test_compiler_core_text_cycle19 import Scanner, reference_evaluate, saturated_global, STAR, Reject
from test_compiler_core_word_cycle20 import (
    WordAtom, WordFun, lower_reference, replay_reference,
    execute_reference, abstract_unit_world,
)
from test_compiler_closed_link_cycle16 import (
    Reloc, SourceObject, LinkRejected, build_link, verify_link,
    parse_gnu_elf_object,
)

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "Compiler/Bootstrap/CoreText/Word"
EXEC = SOURCE / "Executable"
PROOF = SOURCE / "Proof"

DIRECT = "module UnitMain where\nmain : Unit\nmain = tt\n"
CHAIN = """module UnitMain where
seed : Unit
seed = tt
leaf : Unit
leaf = seed
main : Unit
main = leaf
"""
REPEATED = """module UnitMain where
seed : Unit
seed = tt
leaf : Unit
leaf = seed
main : Unit
main = leaf
"""
NESTED = """module UnitMain where
seed : Unit
seed = tt
id : Unit -> Unit
id x = x
second : Unit -> Unit -> Unit
second x y = y
main : Unit
main = second(id(seed), id(tt))
"""


@dataclass(frozen=True)
class ExprEvidence:
    rule: str
    witness: object
    children: tuple['ExprEvidence', ...] = ()


def derive_expr(expr, params, prior):
    """Construct finite source syntax evidence without executing a compiler."""
    kind = expr[0]
    if kind == 'var':
        name = expr[1]
        if name == 'tt':
            return ExprEvidence('star', ())
        if name in params:
            return ExprEvidence('param', params.index(name))
        if prior.get(name) == 0:
            return ExprEvidence('global', name)
        raise Reject('not a saturated prior global')
    if kind == 'call':
        _, name, args = expr
        if name in params or name not in prior or len(args) != prior[name]:
            raise Reject('not a saturated application')
        return ExprEvidence('call', name, tuple(derive_expr(a, params, prior) for a in args))
    raise Reject('outside total Unit fragment')


def check_expr(expr, params, prior, evidence):
    """Independent structural verifier, not an evaluator or proof checker."""
    if expr[0] == 'var':
        name = expr[1]
        if name == 'tt':
            return evidence == ExprEvidence('star', ())
        if name in params:
            return (evidence.rule == 'param' and evidence.witness == params.index(name)
                    and not evidence.children)
        return (evidence.rule == 'global' and evidence.witness == name
                and not evidence.children and prior.get(name) == 0)
    if expr[0] == 'call':
        _, name, args = expr
        return (evidence.rule == 'call' and evidence.witness == name
                and name not in params and prior.get(name) == len(args)
                and len(args) == len(evidence.children)
                and all(check_expr(arg, params, prior, ev)
                        for arg, ev in zip(args, evidence.children)))
    return False


def calls_from_evidence(evidence):
    if evidence.rule in ('star', 'param'):
        return ()
    if evidence.rule == 'global':
        return (evidence.witness,)
    return tuple(v for child in evidence.children for v in calls_from_evidence(child)) + (
        evidence.witness,
    )


def check_unit_prefix(source, functions):
    """Reconstruct the full nonrecursive source prefix; fail on any mismatch."""
    _, defs = Scanner(source).read_module()
    if not replay_reference(source, functions) or len(defs) != len(functions):
        raise Reject('failed source-to-RuntimeHIR replay')
    if not abstract_unit_world(functions):
        raise Reject('failed conditional Unit abstract interpretation')
    prior, evidence = {}, []
    for expected_id, (decl, fn) in enumerate(zip(defs, functions), start=1):
        if fn.identity != expected_id or fn.name != decl.name or fn.params != decl.binders:
            raise Reject('changed source identity')
        proof = derive_expr(decl.expr, decl.binders, prior)
        if not check_expr(decl.expr, decl.binders, prior, proof):
            raise Reject('inconsistent tree')
        if calls_from_evidence(proof) != tuple(ins.callee for ins in fn.instructions):
            raise Reject('source event order altered')
        evidence.append(proof)
        prior[decl.name] = len(decl.binders)
    return tuple(evidence)


def source_object_fixture(fn):
    """Non-Monad hand-authored encoding used ONLY as a linker oracle.

    This is not a code generator for the full Unit fragment: for ABI-sensitive
    experiments use actual Monad output, not the fixture's fixed eax=0.
    """
    code = bytearray()
    relocs = []
    for call in fn.instructions:
        at = len(code) + 1
        code.extend(b'\xe8\x00\x00\x00\x00')
        relocs.append(Reloc(at, call.callee))
    code.extend(b'\x31\xc0\xc3')  # xor eax,eax; ret
    return SourceObject(fn.name, bytes(code), tuple(relocs), len(fn.params))


def unit_link_reference(source, entry='main'):
    funcs, core = lower_reference(source)
    check_unit_prefix(source, funcs)
    if not funcs or entry not in {f.name for f in funcs}:
        raise Reject('unknown entry')
    if next(f for f in funcs if f.name == entry).params:
        raise Reject('entry must have arity zero')
    if reference_evaluate(saturated_global(core[-1]), (), core) != STAR:
        raise Reject('not Unit')
    if execute_reference(funcs, entry)[0] != 0:
        raise Reject('target result not Unit')
    objects = tuple(source_object_fixture(fn) for fn in funcs)
    linked = build_link(objects, entry)
    verify_source_image(funcs, linked)
    return funcs, linked


def verify_source_image(functions, linked):
    """Reconstruct every source edge and check the file's rel32 targets."""
    if len(functions) != len(linked.objects):
        raise Reject('not all original functions installed')
    expected = {fn.name: fn for fn in functions}
    if set(expected) != {obj.owner for obj in linked.objects}:
        raise Reject('object owners do not match original source')
    verify_link(linked)
    for obj in linked.objects:
        fn = expected[obj.owner]
        source_edges = Counter(ins.callee for ins in fn.instructions)
        file_edges = Counter(ref.symbol for ref in obj.relocs)
        if source_edges != file_edges:
            raise Reject('source call multiset altered')
        imports = {name: (arity, result) for name, arity, result in fn.imports}
        for ref in obj.relocs:
            if ref.symbol not in expected:
                raise Reject('unresolved source provider')
            target = expected[ref.symbol]
            if imports.get(ref.symbol) != (len(target.params), 'Signed64'):
                raise Reject('nominal provider ABI altered')
    return True


class UnitPrefixTests(unittest.TestCase):
    def test_constant(self):
        funcs, _ = lower_reference(DIRECT)
        self.assertEqual([ev.rule for ev in check_unit_prefix(DIRECT, funcs)], ['star'])

    def test_nullary_chain(self):
        funcs, _ = lower_reference(CHAIN)
        trees = check_unit_prefix(CHAIN, funcs)
        self.assertEqual([calls_from_evidence(ev) for ev in trees], [(), ('seed',), ('leaf',)])

    def test_nested_order_and_repeated_calls(self):
        funcs, _ = lower_reference(NESTED)
        tree = check_unit_prefix(NESTED, funcs)[-1]
        self.assertEqual(calls_from_evidence(tree), ('seed', 'id', 'id', 'second'))

    def test_forged_argument_rule_rejected(self):
        _, decls = Scanner(NESTED).read_module()
        expression = decls[-1].expr
        tree = derive_expr(expression, (), {'seed': 0, 'id': 1, 'second': 2})
        self.assertFalse(check_expr(expression, (), {'seed': 0, 'id': 1, 'second': 2},
                                    replace(tree, witness='id')))

    def test_forged_parameter_ordinal_rejected(self):
        _, decls = Scanner(NESTED).read_module()
        expression = decls[1].expr
        tree = derive_expr(expression, ('x',), {'seed': 0})
        self.assertFalse(check_expr(expression, ('x',), {'seed': 0},
                                    replace(tree, witness=42)))

    def test_unsaturated_prior_global_is_rejected(self):
        _, decls = Scanner(NESTED).read_module()
        with self.assertRaises(Reject):
            derive_expr(('var', 'id'), (), {'id': 1})

    def test_source_candidate_reordering_rejected(self):
        funcs, _ = lower_reference(NESTED)
        with self.assertRaises(Reject):
            check_unit_prefix(NESTED, (*funcs[:-2], funcs[-1], funcs[-2]))

    def test_bad_call_order_rejected(self):
        funcs, _ = lower_reference(NESTED)
        last = funcs[-1]
        with self.assertRaises(Reject):
            check_unit_prefix(NESTED, (*funcs[:-1], replace(last, instructions=tuple(
                reversed(last.instructions))),))

    def test_bad_import_arity_rejected(self):
        funcs, _ = lower_reference(NESTED)
        last = funcs[-1]
        forged = replace(last, imports=tuple((n, arity + 1, typ)
                                              for n, arity, typ in last.imports))
        with self.assertRaises(Reject):
            check_unit_prefix(NESTED, (*funcs[:-1], forged))

    def test_unknown_source_global_rejected(self):
        bad = 'module W where\nmain : Unit\nmain = stranger\n'
        with self.assertRaises(Reject):
            lower_reference(bad)

    def test_nonzero_cannot_be_unit(self):
        funcs, _ = lower_reference('module W where\nid : Unit -> Unit\nid x = x\n')
        self.assertEqual(execute_reference(funcs, 'id', (1,))[0], 1)
        self.assertFalse(execute_reference(funcs, 'id', (1,))[0] == 0)

    def test_randomized_nullary_chains(self):
        rng = random.Random(2100)
        for _ in range(120):
            n = rng.randrange(2, 26)
            lines = ['module W where', 'f0 : Unit', 'f0 = tt']
            for i in range(1, n):
                prev = rng.randrange(i)
                lines.extend([f'f{i} : Unit', f'f{i} = f{prev}'])
            text = '\n'.join(lines) + '\n'
            funcs, core = lower_reference(text)
            self.assertEqual(len(check_unit_prefix(text, funcs)), n)
            self.assertEqual(execute_reference(funcs, f'f{n-1}')[0], 0)


class SourceProvenantExecutableTests(unittest.TestCase):
    def test_single_source_entry(self):
        funcs, linked = unit_link_reference(DIRECT)
        self.assertEqual(len(funcs), 1)
        self.assertEqual(linked.file[:4], b'\x7fELF')
        self.assertEqual(linked.offsets['main'], 16)

    def test_two_internal_edges(self):
        funcs, linked = unit_link_reference(CHAIN)
        self.assertEqual([f.name for f in funcs], ['seed', 'leaf', 'main'])
        self.assertTrue(verify_source_image(funcs, linked))
        self.assertEqual(len(linked.file), 4096 + len(linked.text))

    def test_image_is_deterministic(self):
        self.assertEqual(unit_link_reference(CHAIN)[1].file,
                         unit_link_reference(CHAIN)[1].file)

    def test_cannot_link_unadmitted_source_callee(self):
        funcs, image = unit_link_reference(CHAIN)
        changed = replace(funcs[-1], instructions=(replace(funcs[-1].instructions[0],
                                                           callee='seed'),))
        with self.assertRaises(Reject):
            verify_source_image((*funcs[:-1], changed), image)

    def test_cannot_change_relocation_target(self):
        funcs, image = unit_link_reference(CHAIN)
        obj = image.objects[-1]
        broken = replace(obj, relocs=(replace(obj.relocs[0], symbol='seed'),))
        with self.assertRaises((Reject, LinkRejected)):
            verify_source_image(funcs, replace(image, objects=(*image.objects[:-1], broken)))

    def test_cannot_duplicate_relocation_occurrence(self):
        funcs, image = unit_link_reference(CHAIN)
        obj = image.objects[-1]
        broken = replace(obj, relocs=(*obj.relocs, obj.relocs[0]))
        with self.assertRaises((Reject, LinkRejected)):
            verify_source_image(funcs, replace(image, objects=(*image.objects[:-1], broken)))

    def test_bad_entry_contract(self):
        with self.assertRaises(Reject):
            unit_link_reference('module W where\nmain : Unit -> Unit\nmain x = x\n')

    def test_bad_machine_displacement_rejected(self):
        funcs, image = unit_link_reference(CHAIN)
        altered = bytearray(image.file)
        altered[4096 + image.offsets['main'] + 1] ^= 1
        with self.assertRaises(LinkRejected):
            verify_source_image(funcs, replace(image, file=bytes(altered)))

    def test_extra_object_is_rejected(self):
        funcs, image = unit_link_reference(CHAIN)
        with self.assertRaises(Reject):
            verify_source_image(funcs, replace(image,
                objects=(*image.objects, SourceObject('intruder', b'\xc3'))))

    def test_real_x86_machine_execution_of_independent_fixture(self):
        if platform.system() != 'Linux' or platform.machine() not in {'x86_64', 'amd64'}:
            self.skipTest('Linux x86-64 required')
        _, link = unit_link_reference(CHAIN)
        with TemporaryDirectory() as folder:
            path = Path(folder) / 'unit-fixture'
            path.write_bytes(link.file)
            path.chmod(0o700)
            result = subprocess.run([str(path)], capture_output=True, timeout=5)
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_gnu_assembler_objects_and_source_ledger(self):
        if not shutil.which('as'):
            self.skipTest('GNU as unavailable')
        source, _ = lower_reference(CHAIN)
        with TemporaryDirectory() as folder:
            objs = []
            for fn in source:
                asm = Path(folder) / f'{fn.name}.s'
                obj = Path(folder) / f'{fn.name}.o'
                body = [f'.text\n.globl {fn.name}\n.type {fn.name}, @function\n{fn.name}:']
                for ins in fn.instructions:
                    body.append(f'  call {ins.callee}')
                body.extend(('  xorl %eax, %eax', '  ret'))
                asm.write_text('\n'.join(body) + '\n')
                subprocess.run(['as', '--64', '-o', str(obj), str(asm)],
                               check=True, capture_output=True)
                objs.append(parse_gnu_elf_object(obj, fn.name))
            linked = build_link(tuple(objs), 'main')
            self.assertTrue(verify_source_image(source, linked))
            self.assertEqual(len(linked.objects), 3)



from test_compiler_closed_execution_cycle17 import (
    Scalar, Function as RuntimeFunctionFixture, Block as RuntimeBlockFixture,
    run as closed_world_reference,
)


def closed_word_fixture(functions):
    """Adapt the narrow word reference model to Cycle 17's independent VM."""
    def operand(atom):
        return ('lit', atom.index) if atom.tag == 'const' else (
            'param', f'p{atom.index}') if atom.tag == 'param' else (
            'local', f'l{atom.index}')

    return tuple(RuntimeFunctionFixture(
        fn.name, ('Signed64',) * len(fn.params), 'Signed64',
        tuple((name, ('Signed64',) * arity, kind)
              for name, arity, kind in fn.imports),
        {0: RuntimeBlockFixture((), tuple(
            ('call', f'l{ins.binder}', ins.callee,
             tuple(operand(a) for a in ins.arguments))
            for ins in fn.instructions), ('return', operand(fn.ret)))})
        for fn in functions)


def check_source_derived_trace(functions, trace, entry='main'):
    """Independent post-hoc Unit event automaton, one visit per activation."""
    owners = {f.name: f for f in functions}
    if entry not in owners:
        raise Reject('missing trace entry')
    stack = []
    active = [entry, iter(ins.callee for ins in owners[entry].instructions), False]
    finished = False
    for event in trace:
        if finished:
            raise Reject('events after termination')
        if event[0] == 'block':
            _, owner, block, depth = event
            if owner != active[0] or block != 0 or depth != len(stack) or active[2]:
                raise Reject('forged entry visit')
            active[2] = True
        elif event[0] == 'call':
            _, caller, callee, depth, args = event
            if caller != active[0] or not active[2] or depth != len(stack) + 1:
                raise Reject('forged frame owner/depth')
            if next(active[1], None) != callee:
                raise Reject('lost/reordered call')
            if callee not in owners or len(args) != len(owners[callee].params):
                raise Reject('missing provider/ABI')
            if any(arg.kind != 'Signed64' or arg.value != 0 for arg in args):
                raise Reject('non-Unit argument')
            stack.append(active)
            active = [callee, iter(ins.callee for ins in owners[callee].instructions), False]
        elif event[0] == 'return':
            _, caller, callee, depth, result = event
            if not active[2] or callee != active[0] or not stack:
                raise Reject('forged returned function')
            if next(active[1], None) is not None:
                raise Reject('unconsumed calls')
            if result.kind != 'Signed64' or result.value != 0:
                raise Reject('not Unit on return')
            previous = stack.pop()
            if previous[0] != caller or depth != len(stack):
                raise Reject('forged continuation')
            active = previous
        elif event[0] == 'finished':
            _, owner, result = event
            if not active[2] or stack or owner != entry or owner != active[0]:
                raise Reject('forged program completion')
            if next(active[1], None) is not None:
                raise Reject('unfinished call schedule')
            if result.kind != 'Signed64' or result.value != 0:
                raise Reject('non-Unit result')
            finished = True
        else:
            raise Reject('traps or unsupported events fail closed')
    if not finished:
        raise Reject('trace prefix is not successful completion')
    return True


class UnitSourceTraceTests(unittest.TestCase):
    def setUp(self):
        self.functions, _ = lower_reference(NESTED)
        self.closed = closed_word_fixture(self.functions)
        self.outcome = closed_world_reference(self.closed, 'main', fuel=4000)

    def test_native_shape_has_genuine_callstack(self):
        self.assertTrue(check_source_derived_trace(self.functions, self.outcome.trace))
        self.assertEqual(self.outcome.returned, Scalar('Signed64', 0))

    def test_forged_call_owner_rejected(self):
        events = list(self.outcome.trace)
        i = next(i for i, e in enumerate(events) if e[0] == 'call')
        events[i] = ('call', 'stranger', *events[i][2:])
        with self.assertRaises(Reject):
            check_source_derived_trace(self.functions, events)

    def test_wrong_call_depth_rejected(self):
        events = list(self.outcome.trace)
        i = next(i for i, e in enumerate(events) if e[0] == 'call')
        e = events[i]
        events[i] = ('call', e[1], e[2], 99, e[4])
        with self.assertRaises(Reject):
            check_source_derived_trace(self.functions, events)

    def test_mutated_unit_argument_rejected(self):
        events = list(self.outcome.trace)
        i = next(i for i, e in enumerate(events) if e[0] == 'call' and e[4])
        e = events[i]
        events[i] = ('call', e[1], e[2], e[3],
                     (Scalar('Signed64', 1), *e[4][1:]))
        with self.assertRaises(Reject):
            check_source_derived_trace(self.functions, events)

    def test_omitted_return_rejected(self):
        events = tuple(e for e in self.outcome.trace if e[0] != 'return')
        with self.assertRaises(Reject):
            check_source_derived_trace(self.functions, events)

    def test_duplicate_visit_rejected(self):
        events = list(self.outcome.trace)
        events.insert(1, events[0])
        with self.assertRaises(Reject):
            check_source_derived_trace(self.functions, events)

    def test_missing_finish_rejected(self):
        with self.assertRaises(Reject):
            check_source_derived_trace(self.functions, self.outcome.trace[:-1])

    def test_nonzero_final_word_rejected(self):
        events = list(self.outcome.trace)
        events[-1] = ('finished', 'main', Scalar('Signed64', 1))
        with self.assertRaises(Reject):
            check_source_derived_trace(self.functions, events)


class MonadImplementationContracts(unittest.TestCase):
    def load(self, filename):
        self.assertTrue(filename.is_file(), filename)
        return filename.read_text()

    def test_no_kernel_object_cast_in_unit_executable(self):
        code = ''.join(f.read_text() for f in EXEC.glob('*.mon'))
        self.assertNotIn('KernelCompiledObject Σ Γ', code)
        self.assertNotIn('SourceLinkedExecutable ', code)
        self.assertIn('check-word-program', code)
        self.assertIn('admit-executable-readback', code)

    def test_full_binary_readback_is_used(self):
        code = self.load(EXEC / 'Driver.mon')
        self.assertIn('verify-unit-word-executable', code)
        self.assertIn('same-unit-image?', code)
        self.assertIn('replay-unit-image-provenance', code)

    def test_undecidable_theorems_are_not_claimed(self):
        code = self.load(PROOF / 'Refinement.mon')
        self.assertIn('open-refinement-goals', code)
        self.assertIn('build-unit-prefix-certificate', code)
        self.assertIn('verify-unit-prefix-certificate', code)
        self.assertNotIn('postulate', code)

    def test_agda_style_records_and_inductive_sums(self):
        self.assertIn('record UnitPrefixCertificate : Set where',
                      self.load(PROOF / 'Refinement.mon'))
        self.assertIn('record UnitWordExecutable : Set where',
                      self.load(EXEC / 'Model.mon'))
        self.assertIn('data UnitExpressionEvidence :: Set',
                      self.load(PROOF / 'Expression.mon'))

    def test_raw_source_and_object_count_are_both_checked(self):
        self.assertIn('verify-bootstrap-bundle', self.load(EXEC / 'Layout.mon'))
        self.assertIn('check-bootstrap-object', self.load(EXEC / 'Layout.mon'))
        self.assertIn('source-call-total', self.load(EXEC / 'Provenance.mon'))


if __name__ == '__main__':
    unittest.main()
