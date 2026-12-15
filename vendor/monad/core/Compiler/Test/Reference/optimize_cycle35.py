#!/usr/bin/env python3
"""Reference observations and validation-runner contracts for Cycle 35.

This is an executable specification, not an interpreter for Monad syntax.
The older Cycle 34 concrete evaluator provides a separate oracle. Quotient
is excluded here because it is outside the admitted native word fragment.
"""
from dataclasses import dataclass, replace
from itertools import product
from pathlib import Path
from random import Random
from tempfile import TemporaryDirectory
import importlib.util
import sys

from optimize_cycle34 import (
    MASK, C, L, P, Instruction, Code, Construct, Invoke, Program,
    admitted, execute, example, random_program, propose, audit,
)


@dataclass(frozen=True)
class DirectCall:
    result: int
    code: int
    owner: int
    actuals: tuple


def explicit_calls(source):
    """Reconstruct resolved calls from lexical declarations, in prefix order."""
    if not admitted(source):
        raise ValueError('source admission')
    owners, steps = {}, []
    for step in source.steps:
        if isinstance(step, Construct):
            owners[step.owner] = step.code
        elif isinstance(step, Invoke):
            step = DirectCall(step.result, owners[step.owner], step.owner, step.actuals)
        steps.append(step)
    return tuple(steps)


def flatten(source):
    """Independent alpha-renaming model; use a monotonically fresh namespace."""
    if not admitted(source):
        raise ValueError('source admission')
    codes = {code.label: code for code in source.codes}
    owners, flat = {}, []
    names = [s.name if isinstance(s, Instruction) else s.result
             for s in source.steps if isinstance(s, (Instruction, Invoke))]
    fresh = max(names, default=0) + 1
    for s in source.steps:
        if isinstance(s, Construct):
            owners[s.owner] = codes[s.code], s.actuals
        elif isinstance(s, Invoke):
            code, captures = owners[s.owner]
            formals = dict(zip(code.captures + code.arguments, captures + s.actuals, strict=True))
            local = {}

            def substitute(atom):
                kind, name = atom
                if kind == 'p':
                    return formals[name]
                if kind == 'l':
                    return L(local[name])
                return atom

            for instruction in code.body:
                flat.append(Instruction(fresh, instruction.op,
                                        tuple(map(substitute, instruction.args))))
                local[instruction.name] = fresh
                fresh += 1
            flat.append(Instruction(s.result, 'copy', (substitute(code.returned),)))
        else:
            flat.append(s)
    return Program((), tuple(flat), source.returned)


class Symbolic:
    """Free word-expression trees with ordered, site-indexed external events."""

    def __init__(self):
        self.events = []

    def instruction(self, op, xs):
        if op == 'observe':
            event = ('foreign', len(self.events), xs)
            self.events.append(event)
            return event
        if op == 'copy':
            return xs[0]
        if op not in ('add', 'sub', 'mul'):
            raise ValueError('unsupported operation')
        if all(isinstance(x, int) for x in xs):
            a, b = xs
            return {'add': a + b, 'sub': a - b, 'mul': a * b}[op] & MASK
        return op, xs


def symbolic_direct(source, steps):
    """Explicit-label interpreter with saved values and separate call frames."""
    sem = Symbolic()
    words, environments = {}, {}
    codes = {code.label: code for code in source.codes}

    def atom(a, formal, local):
        kind, name = a
        return name if kind == 'c' else (formal if kind == 'p' else local)[name]

    def run_instruction(i, formal, local):
        local[i.name] = sem.instruction(i.op, tuple(atom(a, formal, local) for a in i.args))

    for step in steps:
        if isinstance(step, Construct):
            if step.owner in environments:
                raise ValueError('duplicate environment')
            code = codes[step.code]
            values = tuple(atom(a, {}, words) for a in step.actuals)
            if len(values) != len(code.captures):
                raise ValueError('capture arity')
            environments[step.owner] = code, values
        elif isinstance(step, DirectCall):
            code, captures = environments[step.owner]
            if step.code != code.label:
                raise ValueError('code mismatch')
            actuals = tuple(atom(a, {}, words) for a in step.actuals)
            if len(actuals) != len(code.arguments):
                raise ValueError('argument arity')
            params = dict(zip(code.captures + code.arguments, captures + actuals, strict=True))
            local = {}
            for instruction in code.body:
                run_instruction(instruction, params, local)
            words[step.result] = atom(code.returned, params, local)
        else:
            run_instruction(step, {}, words)
    return atom(source.returned, {}, words), tuple(sem.events)


def instantiate_observation(observation):
    """Interpret symbolic trees under the old oracle's deterministic FFI."""
    value, events = observation
    results, concrete = {}, []

    def evaluate(t):
        if isinstance(t, int):
            return t
        op, *xs = t
        if op == 'foreign':
            return results[xs[0]]
        a, b = map(evaluate, xs[0])
        return {'add': a + b, 'sub': a - b, 'mul': a * b}[op] & MASK

    for _, site, args in events:
        (argument,) = map(evaluate, args)
        assert site == len(concrete)
        concrete.append(('observe', argument))
        results[site] = (argument + site + 1) & MASK
    return 'return', evaluate(value), tuple(concrete)


def check_observations(source):
    direct = symbolic_direct(source, explicit_calls(source))
    flat = flatten(source)
    assert admitted(flat)
    assert symbolic_direct(flat, flat.steps) == direct
    assert instantiate_observation(direct) == execute(source) == execute(flat)
    restricted = propose(source)
    assert audit(source, restricted)
    assert symbolic_direct(restricted, explicit_calls(restricted)) == direct
    return direct


def word_fragment(source):
    def supported(i):
        return replace(i, op='sub') if i.op == 'quot' else i
    return replace(source, codes=tuple(replace(c, body=tuple(map(supported, c.body)))
                                       for c in source.codes))


def load_runner():
    path = Path(__file__).resolve().parents[1] / 'Integration' / 'check.py'
    spec = importlib.util.spec_from_file_location('cycle35_runner', path)
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


def runner_contracts():
    runner = load_runner()
    with TemporaryDirectory(prefix='monad validation ') as directory:
        root = Path(directory)

        def write(name, body):
            path = root / Path(*name.split('.')).with_suffix('.mon')
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(body, encoding='utf-8')
            return path

        a = write('Compiler.A', 'import Compiler.B\nimport Compiler.C\nmodule Compiler.A where\n')
        write('Compiler.B', 'import Compiler.A\nimport Compiler.Absent\nmodule Compiler.B [ f ]\n')
        write('Compiler.C', 'import Compiler.B\nimport Builtin.Nat\nmodule Compiler.C where\n')
        inv = runner.Inventory([root])
        c = inv.closure('Compiler.A')
        assert set(c.modules) == {'Compiler.A', 'Compiler.B', 'Compiler.C'}
        assert c.missing['Compiler.Absent'] == ('Compiler.A', 'Compiler.B', 'Compiler.Absent')
        assert c.external['Builtin.Nat'] == ('Compiler.A', 'Compiler.C', 'Builtin.Nat')
        assert not c.declarations
        assert inv.missing_internal() == {'Compiler.Absent': ['Compiler.B']}
        write('Compiler.Absent', 'module Compiler.Other where\n')
        fresh = runner.Inventory([root])
        assert not fresh.closure('Compiler.A').missing
        assert fresh.closure('Compiler.A').declarations == {'Compiler.Absent': 'Compiler.Other'}
        write('Compiler.Absent', 'module Compiler.Absent where\n')
        assert not runner.Inventory([root]).closure('Compiler.A').declarations
        write('Builtin.Nat', 'import Compiler.MissingViaHost\nmodule Builtin.Nat where\n')
        c = runner.Inventory([root]).closure('Compiler.A')
        assert not c.external and 'Compiler.MissingViaHost' in c.missing
        assert runner.host_arguments('host "{file}" {assertion}', root=root,
                                     module='Compiler.A', file=a, assertion='law?') == [
                                         'host', str(a), 'law?']
        # These are intentionally fake adapters: the test is the runner's
        # status logic, not evidence that a Monad program has executed.
        for output, exit_code, expected in [('True', 0, 'PASS'), ('False', 0, 'FAIL'),
                                             ('True\nnoise', 0, 'FAIL'), ('True', 1, 'FAIL'),
                                             ('', 0, 'FAIL')]:
            adapter = root / 'adapter.py'
            adapter.write_text(f'import sys\nprint({output!r})\nsys.exit({exit_code})\n')
            template = f'"{sys.executable}" "{adapter}" {{module}} {{assertion}}'
            result = runner.evaluate_law(template, root, 'Compiler.A', a, 'law?', 5)
            assert result['status'] == expected
        assert runner.run_command([str(root / 'absent-executable')], root, 1)['status'] == 'FAIL'
        assert runner.run_command([sys.executable, '-c', 'import time; time.sleep(1)'],
                                  root, 0.05)['status'] == 'FAIL'
    return 17


def main():
    n = 0
    for a, b, c, d in product((0, 1, 7, MASK, 1 << 63), repeat=4):
        check_observations(example(a, b, c, d))
        n += 1
    print(f'PASS three-way and strict-usage boundary observations: {n}')
    rng = Random(350035)
    for _ in range(1500):
        check_observations(word_fragment(random_program(rng)))
    print('PASS randomized multi-code / overlapping local identities: 1500')
    source = example(5, 99, 7, 8)
    steps = explicit_calls(source)
    original = symbolic_direct(source, steps)
    bad = (steps[:2] + (replace(steps[2], code=41),) + steps[3:],
           steps[:2] + (replace(steps[2], actuals=(C(7),)),) + steps[3:],
           steps[:1] + (replace(steps[1], actuals=(C(5),)),) + steps[2:])
    for malformed in bad:
        try:
            symbolic_direct(source, malformed)
        except (KeyError, ValueError):
            pass
        else:
            raise AssertionError('malformed call accepted')
    altered = steps[:2] + (replace(steps[2], actuals=(C(19), C(8))),) + steps[3:]
    assert symbolic_direct(source, altered) != original
    assert not admitted(replace(source, steps=(steps[0], source.steps[2], source.steps[1]) + source.steps[3:]))
    print('PASS adversarial call frames and event observations: 5')
    cases = runner_contracts()
    print(f'PASS validation runner contracts (synthetic host adapters): {cases}')
    print(f'PASS Cycle 35 reference cases: {n + 1500 + 5 + cases}')


if __name__ == '__main__':
    main()
