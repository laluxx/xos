#!/usr/bin/env python3
"""Independent executable model of audited CFG normalization.

The producer materializes a simultaneous substitution; the verifier compares
individual argument slots and instruction prefixes.  The Cycle 22 evaluator
is used for terminating observations, deliberately ignoring visited labels.
A finite evaluation budget is not a proof of divergence: silent cycles are
also checked by an independent exact repeated-state detector.

This file does not parse, type-check or execute Monad source.
"""
from dataclasses import replace
from itertools import product
from random import Random

from optimize_cycle22 import Block, Function, Instruction, execute, targets, reg, lit, param, MASK


def block_map(function):
    return {block.name: block for block in function.blocks}


def rewrite_term(term, atom, edge):
    match term[0]:
        case "jump":
            return "jump", edge(term[1])
        case "branch":
            return "branch", atom(term[1]), edge(term[2]), edge(term[3])
        case "return":
            return "return", atom(term[1])
        case "trap":
            return term
    raise ValueError(term)


def tunnel(function, removed):
    block = block_map(function)[removed]
    if removed == function.entry or block.body or block.terminal[0] != "jump":
        return None
    destination, outgoing = block.terminal[1]
    if destination == removed:
        return None

    def redirect(edge):
        label, args = edge
        if label != removed:
            return edge
        table = dict(zip(block.binders, args, strict=True))
        return destination, tuple(table[a[1]] if a[0] == "r" else a for a in outgoing)

    result = []
    for original in function.blocks:
        if original.name == removed:
            continue
        terminal = rewrite_term(original.terminal, lambda a: a, redirect)
        if terminal[0] == "branch" and terminal[2][0] == terminal[3][0]:
            if terminal[2] != terminal[3]:
                return None
            terminal = "jump", terminal[2]
        result.append(replace(original, terminal=terminal))
    return replace(function, blocks=tuple(result))


def fuse(function, predecessor):
    source = block_map(function)[predecessor]
    if source.terminal[0] != "jump":
        return None
    removed, actuals = source.terminal[1]
    if removed in (function.entry, predecessor):
        return None
    if sum(t[0] == removed for b in function.blocks for t in targets(b.terminal)) != 1:
        return None
    successor = block_map(function)[removed]
    bindings = dict(zip(successor.binders, actuals, strict=True))
    atom = lambda a: bindings.get(a[1], a) if a[0] == "r" else a
    edge = lambda t: (t[0], tuple(map(atom, t[1])))
    suffix = tuple(replace(i, args=tuple(map(atom, i.args))) for i in successor.body)
    merged = replace(source, body=source.body + suffix,
                     terminal=rewrite_term(successor.terminal, atom, edge))
    return replace(function, blocks=tuple(merged if b.name == predecessor else b
                                          for b in function.blocks if b.name != removed))


def admitted(function):
    """Structural analogue of the native typed admission, without word types."""
    blocks = block_map(function)
    if len(blocks) != len(function.blocks) or function.entry not in blocks:
        return False
    if blocks[function.entry].binders:
        return False
    definitions = set()
    for block in function.blocks:
        local = set(block.binders)
        if len(local) != len(block.binders) or definitions & local:
            return False
        definitions.update(local)
        def in_scope(atom):
            return atom[0] != "r" or atom[1] in local
        for instruction in block.body:
            if instruction.name in definitions or not all(map(in_scope, instruction.args)):
                return False
            local.add(instruction.name)
            definitions.add(instruction.name)
        term = block.terminal
        if term[0] in ("return", "branch") and not in_scope(term[1]):
            return False
        edges = targets(term)
        if len({t[0] for t in edges}) != len(edges):
            return False
        if any(name not in blocks or len(args) != len(blocks[name].binders)
               or not all(map(in_scope, args)) for name, args in edges):
            return False
    # The actual EffectSSA admission also requires every block to be reachable
    # in the syntactic CFG, independently of conditional feasibility.
    return reachable(function) == set(blocks)


def reachable(function):
    blocks = block_map(function)
    seen = set()
    pending = [function.entry]
    while pending:
        name = pending.pop()
        if name not in seen:
            seen.add(name)
            pending.extend(t[0] for t in targets(blocks[name].terminal))
    return seen


def audit(source, edit, candidate):
    """Check the supplied candidate; never invoke the producer or its maps."""
    if not admitted(source) or not admitted(candidate) or source.entry != candidate.entry:
        return False
    kind, predecessor, removed = edit
    blocks = block_map(source)
    if removed == source.entry or removed not in blocks:
        return False
    old = blocks[removed]
    remaining = [b for b in source.blocks if b.name != removed]
    if [b.name for b in remaining] != [b.name for b in candidate.blocks]:
        return False

    def operands_agree(formals, actuals, original, proposed, strict):
        if len(formals) != len(actuals) or len(original) != len(proposed):
            return False
        for a, b in zip(original, proposed):
            if a[0] == "r" and a[1] in formals:
                if actuals[formals.index(a[1])] != b:
                    return False
            elif (strict and a[0] == "r") or a != b:
                return False
        return True

    if kind == "tunnel":
        if old.body or old.terminal[0] != "jump" or old.terminal[1][0] == removed:
            return False
        destination, outgoing = old.terminal[1]
        def edge_agrees(a, b):
            return (a == b if a[0] != removed else b[0] == destination and
                    operands_agree(old.binders, a[1], outgoing, b[1], True))
        for a, b in zip(remaining, candidate.blocks):
            if (a.binders, a.body) != (b.binders, b.body):
                return False
            x, y = a.terminal, b.terminal
            if x[0] == "jump" and y[0] == "jump":
                if not edge_agrees(x[1], y[1]):
                    return False
            elif x[0] == "branch" and y[0] == "jump":
                if not all(edge_agrees(t, y[1]) for t in x[2:]):
                    return False
            elif x[0] == y[0] == "branch":
                if x[1] != y[1] or not all(edge_agrees(t, u) for t, u in zip(x[2:], y[2:])):
                    return False
            elif x[0] not in ("return", "trap") or x != y:
                return False
        return True

    if kind != "fuse" or predecessor == removed or predecessor not in blocks:
        return False
    p = blocks[predecessor]
    if p.terminal[0] != "jump" or p.terminal[1][0] != removed:
        return False
    if any(t[0] == removed for b in source.blocks if b.name != predecessor for t in targets(b.terminal)):
        return False
    actuals = p.terminal[1][1]
    def agrees(xs, ys):
        return operands_agree(old.binders, actuals, xs, ys, False)
    for a, b in zip(remaining, candidate.blocks):
        if a.name != predecessor:
            if a != b:
                return False
            continue
        if a.binders != b.binders or b.body[:len(a.body)] != a.body:
            return False
        tail = b.body[len(a.body):]
        if len(tail) != len(old.body):
            return False
        for x, y in zip(old.body, tail):
            if (x.name, x.op) != (y.name, y.op) or not agrees(x.args, y.args):
                return False
        x, y = old.terminal, b.terminal
        if x[0] != y[0]:
            return False
        if x[0] in ("return", "branch") and not agrees((x[1],), (y[1],)):
            return False
        if x[0] == "trap" and x != y:
            return False
        if not all(t[0] == u[0] and agrees(t[1], u[1]) for t, u in zip(targets(x), targets(y))):
            return False
    return True


def normalize(function):
    assert admitted(function)
    initial = function
    edits = []
    for _ in range(len(initial.blocks) + 1):
        found = None
        for b in function.blocks:
            candidate = tunnel(function, b.name)
            if candidate is not None:
                found = ("tunnel", None, b.name), candidate
                break
        if found is None:
            for b in function.blocks:
                candidate = fuse(function, b.name)
                if candidate is not None:
                    found = ("fuse", b.name, b.terminal[1][0]), candidate
                    break
        if found is None:
            return function, edits
        edit, candidate = found
        assert audit(function, edit, candidate), (function, edit, candidate)
        assert len(candidate.blocks) + 1 == len(function.blocks)
        edits.append(edit)
        function = candidate
    raise AssertionError("structural bound exceeded")


def observation(function, inputs):
    result, calls, _path = execute(function, inputs, limit=1024)
    assert result != "fuel", "finite fixture exceeded budget"
    return result, calls


def equivalent(function, inputs):
    reduced, edits = normalize(function)
    assert observation(function, inputs) == observation(reduced, inputs)
    assert normalize(reduced) == (reduced, [])
    assert len(function.blocks) - len(reduced.blocks) == len(edits)
    return reduced


def edge_fixtures():
    count = 0
    for x, y, choice in product(range(8), range(8), range(2)):
        f = Function(0, (
            Block(0, (), (), ("branch", param(2), (7, (param(0), param(1))), (9, (param(1), param(0), param(1))))),
            Block(7, (70, 71), (), ("jump", (9, (reg(71), reg(70), reg(71))))),
            Block(9, (90, 91, 92), (Instruction(93, "sub", (reg(90), reg(91))),
                                    Instruction(94, "add", (reg(93), reg(92)))), ("return", reg(94))),
        ))
        reduced = equivalent(f, {0: x, 1: y, 2: choice})
        assert len(reduced.blocks) == 1
        count += 1
        # Changing one payload forbids the branch collapse, even if x == y
        conflict = replace(f, blocks=(replace(f.blocks[0], terminal=("branch", param(2),
                           (7, (param(0), param(1))), (9, (param(0), param(1), param(0))))), *f.blocks[1:]))
        assert equivalent(conflict, {0: x, 1: y, 2: choice}) == conflict
        count += 1
    return count


def random_dags(rng, count):
    for _ in range(count):
        labels = rng.sample(range(1, 10000), rng.randrange(2, 15))
        blocks = []
        for index, name in enumerate(labels):
            binders = () if index == 0 else (name * 10, name * 10 + 1)
            pool = [param(0), param(1), lit(0), lit(MASK), *(reg(n) for n in binders)]
            body = []
            for ordinal in range(rng.randrange(0, 4)):
                op = rng.choice(("add", "sub", "mul", "eq", "call", "quot"))
                n = name * 10 + ordinal + 2
                args = tuple(rng.choice(pool) for _ in range(1 if op == "call" else 2))
                body.append(Instruction(n, op, args))
                pool.append(reg(n))
            def target(dest):
                return dest, tuple(rng.choice(pool) for _ in range(2))
            later = labels[index + 1:]
            if len(later) >= 2 and rng.random() < .5:
                a, b = rng.sample(later, 2)
                term = "branch", rng.choice(pool), target(a), target(b)
            elif later and rng.random() < .85:
                term = "jump", target(rng.choice(later))
            else:
                term = ("trap",) if rng.random() < .1 else ("return", rng.choice(pool))
            blocks.append(Block(name, binders, tuple(body), term))
        rng.shuffle(blocks)
        function = Function(labels[0], tuple(blocks))
        visited = reachable(function)
        function = replace(function, blocks=tuple(b for b in blocks if b.name in visited))
        equivalent(function, {0: rng.randrange(1 << 64), 1: rng.randrange(1 << 64)})
    return count


def finite_loops():
    for n in range(1, 129):
        f = Function(0, (
            Block(0, (), (), ("jump", (1, (param(0), lit(3))))),
            Block(1, (10, 11), (), ("jump", (2, (reg(11), reg(10))))),
            Block(2, (20, 21), (Instruction(22, "sub", (reg(21), lit(1))),
                                 Instruction(23, "eq", (reg(22), lit(0))),
                                 Instruction(24, "call", (reg(20),))),
                  ("branch", reg(23), (3, (reg(24),)), (1, (reg(22), reg(24))))),
            Block(3, (30,), (), ("return", reg(30))),
        ))
        equivalent(f, {0: n})
    return 128


def silent_diverges(function, inputs):
    """Exact cycle detection on the silent transfer fragment (no instructions)."""
    blocks = block_map(function)
    name, actuals = function.entry, ()
    seen = set()
    while (name, actuals) not in seen:
        seen.add((name, actuals))
        block = blocks[name]
        assert not block.body
        env = dict(zip(block.binders, actuals, strict=True))
        def read(a):
            return (env[a[1]] if a[0] == "r" else inputs[a[1]] if a[0] == "p" else a[1]) & MASK
        if block.terminal[0] != "jump":
            return False
        name, atoms = block.terminal[1]
        actuals = tuple(map(read, atoms))
    return True


def cycles():
    count = 0
    for size in range(1, 33):
        for swap in (False, True):
            blocks = [Block(0, (), (), ("jump", (1, (lit(3), lit(7)))))]
            for i in range(1, size + 1):
                a, b = reg(i * 10), reg(i * 10 + 1)
                blocks.append(Block(i, (a[1], b[1]), (),
                                    ("jump", (i % size + 1, (b, a) if swap else (a, b)))))
            f = Function(0, tuple(blocks))
            reduced, _ = normalize(f)
            assert silent_diverges(f, {}) and silent_diverges(reduced, {})
            assert len(reduced.blocks) == 2
            assert normalize(reduced) == (reduced, [])
            count += 1
    return count


def mutations():
    f = Function(0, (
        Block(0, (), (), ("jump", (1, (param(0), param(1))))),
        Block(1, (10, 11), (), ("jump", (2, (reg(11), reg(10))))),
        Block(2, (20, 21), (Instruction(22, "call", (reg(20),)),), ("return", reg(22))),
    ))
    tunneled = tunnel(f, 1)
    assert audit(f, ("tunnel", None, 1), tunneled)
    wrong = replace(tunneled, blocks=(replace(tunneled.blocks[0], terminal=("jump", (2, (param(0), param(1))))), tunneled.blocks[1]))
    assert not audit(f, ("tunnel", None, 1), wrong)
    merged = fuse(tunneled, 0)
    assert audit(tunneled, ("fuse", 0, 2), merged)
    block = merged.blocks[0]
    assert not audit(tunneled, ("fuse", 0, 2), replace(merged, blocks=(replace(block, body=(), terminal=("return", lit(0))),)))
    assert not audit(tunneled, ("fuse", 0, 2), replace(merged, blocks=(replace(block, body=(Instruction(22, "call", (param(0),)),)),)))
    assert not audit(f, ("tunnel", None, 0), tunneled)
    assert not audit(f, ("fuse", 2, 1), tunneled)
    return 5


if __name__ == "__main__":
    print(f"PASS  simultaneous/competing-edge observations: {edge_fixtures()}")
    print(f"PASS  randomized DAG observations (effects and traps): {random_dags(Random(0x25CF6), 1800)}")
    print(f"PASS  finite loop observations (ordered calls): {finite_loops()}")
    print(f"PASS  exact silent-cycle divergence checks: {cycles()}")
    print(f"PASS  forged edit/replacement rejections: {mutations()}")
    print("NOTE  executable reference model only; native Monad code was not executed.")
