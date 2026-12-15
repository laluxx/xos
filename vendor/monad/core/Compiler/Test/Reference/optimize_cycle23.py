#!/usr/bin/env python3
"""Executable reference models, NOT a native Monad test runner.

The sparse solver pushes incoming facts along edges; the dense oracle pulls
phi facts from previously enabled predecessors. Both are independent of
Monad execution. The previous cycle's interpreter and DCE model let us compare
complete bounded observations before and after both transformations.
"""
from dataclasses import replace
from itertools import product
from random import Random
from optimize_cycle22 import (
    Block, Function, Instruction, execute, graph, project, sparse, targets,
    operands, reg, lit, param, MASK,
)

BOTTOM, TOP = None, "varying"


def join(a, b):
    if a is BOTTOM:
        return b
    if b is BOTTOM or a == b:
        return a
    return TOP


def fact(atom, values):
    kind, value = atom
    return values.get(value) if kind == "r" else TOP if kind == "p" else value & MASK


def transfer(instruction, values):
    if instruction.op == "call":
        return TOP
    args = tuple(fact(a, values) for a in instruction.args)
    if BOTTOM in args:
        return BOTTOM
    if TOP in args:
        return TOP
    match instruction.op:
        case "copy": return args[0]
        case "add": return (args[0] + args[1]) & MASK
        case "sub": return (args[0] - args[1]) & MASK
        case "mul": return (args[0] * args[1]) & MASK
        case "eq": return int(args[0] == args[1])
        case _: return TOP


def feasible(term, values):
    if term[0] != "branch":
        return targets(term)
    test = fact(term[1], values)
    if test is BOTTOM:
        return ()
    if test == TOP:
        return targets(term)
    assert test in (0, 1)
    return (term[2 if test else 3],)


def raise_value(values, name, value):
    combined = join(values.get(name), value)
    if combined is not BOTTOM:
        values[name] = combined


def read_set(block):
    reads = set().union(*(operands(i.args) for i in block.body))
    if block.terminal[0] in ("branch", "return"):
        reads |= operands((block.terminal[1],))
    for _, args in targets(block.terminal):
        reads |= operands(args)
    return reads


def sparse_flow(function):
    blocks = {b.name: b for b in function.blocks}
    subscriptions = {b.name: read_set(b) for b in function.blocks}
    values, active, edges = {}, {function.entry}, set()
    pending, visits = {function.entry}, 0
    height = 2 * len(graph(function)[0]) + 3 * len(blocks)
    while pending:
        name = min(pending)
        pending.remove(name)
        visits += 1
        assert visits <= 1 + height * len(blocks)
        before, old_active = values.copy(), active.copy()
        block = blocks[name]
        for instruction in block.body:
            raise_value(values, instruction.name, transfer(instruction, before))
        for target, args in feasible(block.terminal, before):
            active.add(target)
            edges.add((name, target))
            for binder, arg in zip(blocks[target].binders, args, strict=True):
                raise_value(values, binder, fact(arg, before))
        changed = {v for v in values if before.get(v) != values[v]}
        pending |= active - old_active
        pending |= {b for b in active if subscriptions[b] & changed}
    return values, active, edges, visits


def dense_oracle(function):
    """Pull equations: phi operands are read only on previously active edges."""
    values, active, edges = {}, {function.entry}, set()
    incoming = {b.name: [] for b in function.blocks}
    for block in function.blocks:
        for target, args in targets(block.terminal):
            incoming[target].append((block.name, args))
    height = 2 * len(graph(function)[0]) + 3 * len(function.blocks)
    for _ in range(height + 1):
        following, live, executable = values.copy(), active.copy(), edges.copy()
        for block in function.blocks:
            if block.name not in active:
                continue
            for pred, args in incoming[block.name]:
                if (pred, block.name) in edges:
                    for name, atom in zip(block.binders, args, strict=True):
                        raise_value(following, name, fact(atom, values))
            for i in block.body:
                raise_value(following, i.name, transfer(i, values))
            for target, _ in feasible(block.terminal, values):
                executable.add((block.name, target))
                live.add(target)
        if (following, live, executable) == (values, active, edges):
            return values, active, edges
        values, active, edges = following, live, executable
    raise AssertionError("dense convergence bound exceeded")


def rewrite(function, values, active):
    def atom(a):
        v = fact(a, values)
        return lit(v) if a[0] == "r" and isinstance(v, int) else a

    def edge(t):
        return t[0], tuple(map(atom, t[1]))

    def term(t):
        match t[0]:
            case "branch":
                selected = feasible(t, values)
                assert selected
                if len(selected) == 1:
                    return "jump", edge(selected[0])
                return "branch", atom(t[1]), edge(t[2]), edge(t[3])
            case "jump": return "jump", edge(t[1])
            case "return": return "return", atom(t[1])
            case _: return t

    def inst(i):
        v = values.get(i.name)
        if i.op != "call" and isinstance(v, int):
            return Instruction(i.name, "copy", (lit(v),))
        return replace(i, args=tuple(map(atom, i.args)))

    return replace(function, blocks=tuple(
        replace(b, body=tuple(map(inst, b.body)), terminal=term(b.terminal))
        for b in function.blocks if b.name in active))


def optimize(function):
    values, active, edges, _ = sparse_flow(function)
    assert (values, active, edges) == dense_oracle(function)
    for b in function.blocks:
        if b.name in active:
            assert all(v in values for v in (*b.binders, *(i.name for i in b.body)))
    candidate = rewrite(function, values, active)
    live, _ = sparse(*graph(candidate))
    return project(candidate, live)


def diamond(test, a, b, operation, reverse=False):
    blocks = (
        Block(10, (), (), ("branch", test, (20, ()), (30, ()))),
        Block(20, (), (Instruction(200, "copy", (lit(a),)),), ("jump", (40, (reg(200),)))),
        Block(30, (), (Instruction(300, "call", (lit(b),)),), ("jump", (40, (reg(300),)))),
        Block(40, (401,), (Instruction(402, operation, (reg(401), lit(2))),), ("return", reg(402))),
    )
    return Function(10, blocks[::-1] if reverse else blocks)


def loop(start, invariant, reverse=False):
    blocks = (
        Block(0, (), (), ("jump", (9, (lit(start), lit(invariant))))),
        Block(9, (100, 101), (
            Instruction(102, "sub", (reg(100), lit(1))),
            Instruction(103, "eq", (reg(100), lit(0))),
            Instruction(104, "add", (reg(101), lit(0))),
        ), ("branch", reg(103), (20, (reg(101),)), (9, (reg(102), reg(104))))),
        Block(20, (200,), (), ("return", reg(200))),
    )
    return Function(0, blocks[::-1] if reverse else blocks)


def check(function, parameters):
    reduced = optimize(function)
    assert execute(function, parameters) == execute(reduced, parameters)
    assert optimize(reduced) == reduced
    return reduced


def main():
    lattice = (BOTTOM, 0, 1, MASK, TOP)
    for a, b, c in product(lattice, repeat=3):
        assert join(a, a) == a and join(a, b) == join(b, a)
        assert join(join(a, b), c) == join(a, join(b, c))
    print("PASS 125 lattice triples (idempotence, commutativity, associativity)")
    count = 0
    for test, a, b, op, reverse in product(
        (lit(0), lit(1), param(0)), (0, 1, MASK, 2**63), (0, 3, MASK),
        ("add", "sub", "mul", "eq"), (False, True),
    ):
        for condition in (0, 1):
            check(diamond(test, a, b, op, reverse), {0: condition})
            count += 1
    print(f"PASS {count} diamond observations, including wraparound and foreign effects")
    rng = Random(23)
    for i in range(600):
        start = rng.randrange(12)
        invariant = rng.getrandbits(64)
        f = loop(start, invariant, bool(i % 2))
        values, active, edges, _ = sparse_flow(f)
        assert values[101] == invariant
        if start:
            assert values[100] == TOP and (9, 9) in edges and (9, 20) in edges
        check(f, {})
    print("PASS 600 loop observations; backedge widening and invariant phi propagation")
    for i in range(600):
        check(diamond(rng.choice((lit(0), lit(1), param(0))),
                      rng.getrandbits(64), rng.getrandbits(64),
                      rng.choice(("add", "sub", "mul", "eq")), bool(i % 2)),
              {0: rng.randrange(2)})
    print("PASS 600 seeded randomized diamond observations")
    trap = Function(0, (Block(0, (), (), ("branch", lit(1), (1, ()), (2, ()))),
                        Block(1, (), (), ("return", lit(7))),
                        Block(2, (), (), ("trap",))))
    assert len(check(trap, {}).blocks) == 2
    print("PASS unreachable trap elimination")
    print("Reference models only; no Monad modules executed.")


if __name__ == "__main__":
    main()
