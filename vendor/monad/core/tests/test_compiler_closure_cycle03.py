"""Cycle 03: independent Python operational model and source-contract checks.

These are NOT Monad compiler tests and do not establish the correctness of a
native compiler. They challenge the concrete transformation specification and
check the existence and wiring of the *Monad* source implementation.

The producer, structural auditor, interpreter of closures and interpreter of
RuntimeHIR are separate Python implementations. The only shared operation
semantics are 64-bit arithmetic and the deliberately observable FFI oracle.
"""
from __future__ import annotations
from dataclasses import dataclass, replace
from pathlib import Path
import random
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
MODULES = (
    'Compiler.IR.Closure',
    'Compiler.Analysis.Closure.Scope',
    'Compiler.Pass.Closure.Convert',
    'Compiler.Pass.Closure.Audit',
    'Compiler.Driver.Closure',
    'Compiler.Driver.Pipeline',
    'Compiler.Test.ClosureCycle03',
)
MASK = 2**64-1


def source(name: str) -> str:
    return (ROOT / (name.replace('.', '/') + '.mon')).read_text()


def w64(n: int) -> int:
    n &= MASK
    return n-2**64 if n >= 2**63 else n


@dataclass(frozen=True)
class A:
    kind: str
    n: int


def l(n): return A('literal', n)
def v(n): return A('local', n)
def p(n): return A('param', n)


@dataclass(frozen=True)
class I:
    out: int
    op: str
    args: tuple[A, ...]
    foreign: bool = False


@dataclass(frozen=True)
class Code:
    name: int
    captures: tuple[int, ...]
    parameters: tuple[int, ...]
    body: tuple[I, ...]
    returns: A


@dataclass(frozen=True)
class Step:
    tag: str
    identity: int
    code_or_op: int | str
    args: tuple[A, ...] = ()


@dataclass(frozen=True)
class Program:
    code: tuple[Code, ...]
    steps: tuple[Step, ...]
    result: A


def resolve(a: A, local: dict[int, int], param: dict[int, int]) -> int:
    if a.kind == 'literal': return a.n
    if a.kind == 'local': return local[a.n]
    if a.kind == 'param': return param[a.n]
    raise AssertionError(a)


def perform(op: str, xs: tuple[int, ...]) -> int:
    if op == 'Copy': return xs[0]
    if op == 'Add': return w64(xs[0] + xs[1])
    if op == 'Sub': return w64(xs[0] - xs[1])
    if op == 'Mul': return w64(xs[0] * xs[1])
    if op == 'Negate': return w64(-xs[0])
    if op == 'BitXor': return w64(xs[0] ^ xs[1])
    raise ValueError(op)


def foreign(name: str, xs: tuple[int, ...], events: list) -> int:
    events.append((name, xs))
    # Deliberately depend on event ordinal; reordered effects change values.
    return w64(163 * len(events) - 17 + 3*sum(xs))


def execute_closure(program: Program) -> tuple[int, tuple]:
    """Direct lexical semantics. No flattened instructions or fresh IDs."""
    code = {d.name:d for d in program.code}
    locals_: dict[int, int] = {}
    closures: dict[int, tuple[int, tuple[int, ...]]] = {}
    events: list = []
    for s in program.steps:
        xs = tuple(resolve(x, locals_, {}) for x in s.args)
        if s.tag == 'closure':
            closures[s.identity] = (s.code_or_op, xs)
        elif s.tag == 'primitive':
            locals_[s.identity] = perform(s.code_or_op, xs)
        elif s.tag == 'foreign':
            locals_[s.identity] = foreign(s.code_or_op, xs, events)
        elif s.tag == 'invoke':
            cid, captured = closures[s.code_or_op]
            definition = code[cid]
            params = dict(zip(definition.captures + definition.parameters,
                              captured + xs))
            frame: dict[int,int] = {}
            for instruction in definition.body:
                arguments = tuple(resolve(a, frame, params) for a in instruction.args)
                frame[instruction.out] = (foreign(instruction.op, arguments, events)
                    if instruction.foreign else perform(instruction.op, arguments))
            locals_[s.identity] = resolve(definition.returns, frame, params)
        else:
            raise AssertionError(s.tag)
    return resolve(program.result, locals_, {}), tuple(events)


def to_flat(program: Program) -> tuple[I, ...]:
    """Python stand-in for Monad's Convert; not used by the audit model."""
    declared = [s.identity for s in program.steps if s.tag != 'closure']
    fresh = 1 + max([0, *declared])
    code = {d.name:d for d in program.code}
    captures: dict[int, tuple[int,tuple[A, ...]]] = {}
    emitted: list[I] = []
    for step in program.steps:
        if step.tag == 'closure':
            captures[step.identity] = step.code_or_op, step.args
        elif step.tag in ('primitive', 'foreign'):
            emitted.append(I(step.identity, step.code_or_op, step.args,
                             step.tag == 'foreign'))
        elif step.tag == 'invoke':
            target, frozen = captures[step.code_or_op]
            definition = code[target]
            formals = dict(zip(definition.captures + definition.parameters,
                               frozen + step.args))
            renaming = {}
            def rewritten(a):
                if a.kind == 'param': return formals[a.n]
                if a.kind == 'local': return v(renaming[a.n])
                return a
            for instr in definition.body:
                emitted.append(I(fresh, instr.op,
                                 tuple(rewritten(a) for a in instr.args),
                                 instr.foreign))
                renaming[instr.out] = fresh
                fresh += 1
            emitted.append(I(step.identity, 'Copy',
                             (rewritten(definition.returns),)))
        else:
            raise AssertionError(step.tag)
    return tuple(emitted)


def independently_audit(program: Program, candidate: tuple[I, ...]) -> bool:
    """Source-directed cursor, independent of to_flat's construction path."""
    definitions = {d.name: d for d in program.code}
    closures = {}
    next_unused = max([0] + [s.identity for s in program.steps
                             if s.tag != 'closure']) + 1
    offset = 0
    def check(expected):
        nonlocal offset
        if offset >= len(candidate) or candidate[offset] != expected:
            raise ValueError('unexpected candidate instruction')
        offset += 1
    try:
        for step in program.steps:
            if step.tag == 'closure':
                closures[step.identity] = (step.code_or_op, step.args)
            elif step.tag == 'primitive':
                check(I(step.identity, step.code_or_op, step.args))
            elif step.tag == 'foreign':
                check(I(step.identity, step.code_or_op, step.args, True))
            elif step.tag == 'invoke':
                code_id, captured = closures[step.code_or_op]
                code = definitions[code_id]
                subst = dict(zip(code.captures + code.parameters,
                                 captured + step.args))
                seen = {}
                def audit_atom(a):
                    if a.kind == 'param': return subst[a.n]
                    if a.kind == 'local': return v(seen[a.n])
                    return a
                for instruction in code.body:
                    expected = I(next_unused, instruction.op,
                                 tuple(audit_atom(a) for a in instruction.args),
                                 instruction.foreign)
                    check(expected)
                    seen[instruction.out] = next_unused
                    next_unused += 1
                check(I(step.identity, 'Copy', (audit_atom(code.returns),)))
            else:
                return False
        return offset == len(candidate)
    except (KeyError, ValueError, TypeError):
        return False


def execute_flat(instructions: tuple[I, ...], result: A) -> tuple[int, tuple]:
    local = {}
    events = []
    for instr in instructions:
        args = tuple(resolve(x, local, {}) for x in instr.args)
        local[instr.out] = (foreign(instr.op, args, events)
                            if instr.foreign else perform(instr.op, args))
    return resolve(result, local, {}), tuple(events)


def example(rng: random.Random, with_effects=True, count=2):
    """Construct valid fresh-locals, repeated calls, captured lexical values."""
    base = rng.randint(-200000, 200000)
    data = Code(7, (300,), (301,),
                (I(12, 'Add', (p(300), p(301))),
                 I(13, 'tick' if with_effects else 'Negate',
                   (v(12),), foreign=with_effects),
                 I(14, 'Add', (v(12), v(13)))), v(14))
    steps = [Step('primitive', 1, 'Copy', (l(base),)),
             Step('closure', 900, 7, (v(1),))]
    last = 1
    for index in range(count):
        last = 2 + index
        steps.append(Step('invoke', last, 900,
                          (l(rng.randint(-100000, 100000)),)))
    return Program((data,), tuple(steps), v(last))


class TestSourceContract(unittest.TestCase):
    def test_modules_present(self):
        for module in MODULES:
            with self.subTest(module=module):
                self.assertTrue((ROOT / (module.replace('.', '/') + '.mon')).is_file())

    def test_module_declared_name_matches_path(self):
        for module in MODULES:
            self.assertIn(f'module {module} where', source(module))

    def test_no_triple_pipe_in_delta(self):
        for module in MODULES:
            self.assertNotIn('|||', source(module))

    def test_audit_does_not_import_producer(self):
        audit = source('Compiler.Pass.Closure.Audit')
        self.assertNotIn('import Compiler.Pass.Closure.Convert', audit)
        self.assertIn('verify-closure-conversion', audit)
        self.assertIn('expect-exact', audit)
        self.assertIn('check-body-instructions', audit)

    def test_validation_is_before_backend(self):
        # Cycle 04 introduces the required first-order intermediate stage.
        # Audit against the original must still precede the ELF backend.
        driver = source('Compiler.Driver.Closure')
        staged = source('Compiler.Driver.FirstOrder')
        self.assertLess(driver.index('propose-representation source'),
                        driver.index('compile-first-order-object fuel source'))
        self.assertLess(staged.index('verify-representation original proposed'),
                        staged.index('verify-closure-conversion original '))
        self.assertLess(staged.index('verify-closure-conversion original '),
                        staged.index('compile-optimized-runtime fuel '))

    def test_canonical_pipeline_wiring(self):
        pipeline = source('Compiler.Driver.Pipeline')
        for needle in ('CompileClosureSource', 'ClosedFunctionalObject',
                       'ClosurePipelineFailed', 'compiled-bytes (ClosedFunctionalObject',
                       'closed-functional-accepted?'):
            self.assertIn(needle, pipeline)

    def test_checker_explicitly_rejects_scope_faults(self):
        s = source('Compiler.Analysis.Closure.Scope')
        for needle in ('closure-binders-unique?', 'closure-program-static-valid?',
                       'runtime-atoms-have-types?', 'runtime-instructions-valid?',
                       'check-closure-steps', 'find-bound identity'):
            self.assertIn(needle, s)

    def test_conversion_does_not_allocate_fake_heap_closures(self):
        prod = source('Compiler.Pass.Closure.Convert')
        self.assertIn('HPrimitive binder Copy [value]', prod)
        self.assertNotIn('malloc', prod.lower())
        self.assertNotIn('indirectCall', prod)

    def test_canaries_have_corruption_cases(self):
        test = source('Compiler.Test.ClosureCycle03')
        for needle in ('clock-capture-forgery-rejected?',
                       'clock-effect-order-rejected?',
                       'forward-capture-rejected?',
                       'unknown-closure-rejected?',
                       'unsupported-operation-rejected?'):
            self.assertIn(needle, test)

    def test_delta_reuses_runtimehir_not_parallel_backend(self):
        imports = source('Compiler.Driver.Closure')
        self.assertIn('Compiler.Driver.OptimizedRuntime', imports)
        self.assertNotIn('Compiler.Format.ELF64.Write', imports)

    def test_code_emission_cannot_precede_proof(self):
        driver = source('Compiler.Driver.Closure')
        staged = source('Compiler.Driver.FirstOrder')
        self.assertIn('compile-optimized-runtime fuel (audited-closure-runtime audited)', staged)
        self.assertIn('representation-audit-accepts? original', driver)
        self.assertIn('readback-closure-object', driver)


class TestOperationalRefinement(unittest.TestCase):
    def test_known_two_calls(self):
        src = example(random.Random(0), count=2)
        flat = to_flat(src)
        self.assertTrue(independently_audit(src, flat))
        self.assertEqual(execute_closure(src), execute_flat(flat, src.result))
        self.assertEqual(sum(i.foreign for i in flat), 2)
        self.assertEqual(len({i.out for i in flat}), len(flat))

    def test_pure_lexical_calls(self):
        for seed in range(150):
            src = example(random.Random(seed), with_effects=False, count=1+seed%5)
            lowered = to_flat(src)
            self.assertTrue(independently_audit(src, lowered))
            self.assertEqual(execute_closure(src), execute_flat(lowered, src.result))

    def test_randomized_effect_trace_and_return(self):
        for seed in range(1800):
            src = example(random.Random(seed+991), with_effects=True,
                          count=1+(seed%7))
            lowered = to_flat(src)
            self.assertTrue(independently_audit(src, lowered), seed)
            self.assertEqual(execute_closure(src), execute_flat(lowered, src.result), seed)
            ids = [i.out for i in lowered]
            self.assertEqual(len(ids), len(set(ids)), seed)

    def test_capture_is_fixed_at_construction(self):
        original = example(random.Random(41), count=1)
        emitted = to_flat(original)
        self.assertTrue(any(v(1) in i.args for i in emitted))
        self.assertEqual(execute_closure(original), execute_flat(emitted, original.result))

    def test_reject_capture_misrouting(self):
        src = example(random.Random(10))
        output = list(to_flat(src))
        target = next(n for n, i in enumerate(output) if i.foreign)
        output[target] = replace(output[target], args=(l(17),))
        self.assertFalse(independently_audit(src, tuple(output)))

    def test_reject_missing_or_duplicate_foreign(self):
        src = example(random.Random(13))
        output = to_flat(src)
        self.assertFalse(independently_audit(src,
            tuple(i for i in output if not i.foreign)))
        self.assertFalse(independently_audit(src, output + (output[0],)))

    def test_reject_reordering_effect(self):
        src = example(random.Random(7))
        output = list(to_flat(src))
        foreign_at = next(n for n, i in enumerate(output) if i.foreign)
        output[foreign_at], output[foreign_at+1] = output[foreign_at+1], output[foreign_at]
        self.assertFalse(independently_audit(src, tuple(output)))

    def test_reject_fresh_name_alias(self):
        src = example(random.Random(7))
        output = list(to_flat(src))
        k = next(n for n, i in enumerate(output) if i.foreign)
        output[k] = replace(output[k], out=output[0].out)
        self.assertFalse(independently_audit(src, tuple(output)))

    def test_reject_changed_return_copy(self):
        src = example(random.Random(17))
        output = list(to_flat(src))
        call_result = next(n for n, i in enumerate(output) if i.op == 'Copy' and i.out >= 2)
        output[call_result] = replace(output[call_result], args=(l(0),))
        self.assertFalse(independently_audit(src, tuple(output)))

    def test_reject_forged_function_code(self):
        src = example(random.Random(33))
        output = list(to_flat(src))
        k = next(n for n, i in enumerate(output) if i.op == 'Add')
        output[k] = replace(output[k], op='Sub')
        self.assertFalse(independently_audit(src, tuple(output)))

    def test_reject_trailing_instructions(self):
        src = example(random.Random(7))
        out = to_flat(src)
        self.assertFalse(independently_audit(src,
            out + (I(1000, 'Copy', (l(42),)),)))

    def test_deterministic_lowering(self):
        src = example(random.Random(929), count=3)
        self.assertEqual(to_flat(src), to_flat(src))


if __name__ == '__main__':
    unittest.main()
