#!/usr/bin/env python3
"""Executable reference model of scoped GVN, not a Monad execution test.

Forward projection and backward validation intentionally traverse argument
maps in opposite directions. The interpreter comes from Cycle 22. This
model is untyped; native canaries cover representation-aware keys and the
actual compiler API. No finite test set is a semantic preservation proof.
"""
from dataclasses import replace
from itertools import product
from random import Random
from optimize_cycle22 import (
    Block, Function, Instruction, execute, graph, project, sparse, targets,
    reg, lit, param, MASK,
)

TOTAL = {"add", "sub", "mul", "eq"}
COMMUTATIVE = {"add", "mul", "eq"}


def key(op, args):
    args = tuple(args)
    return op, tuple(sorted(args)) if op in COMMUTATIVE else args


def equation(i):
    return i.name, key(i.op, i.args)


def raw_exit(block, entry):
    return entry | {equation(i) for i in block.body if i.op in TOTAL}


def forward(facts, dest, args):
    carriers = {}
    for b, a in zip(dest.binders, args, strict=True):
        if a[0] == "r":
            carriers.setdefault(a[1], b)

    def move(atom):
        return reg(carriers[atom[1]]) if atom[0] == "r" else atom

    out = set()
    for result, (op, operands) in facts:
        try:
            out.add((carriers[result], key(op, map(move, operands))))
        except KeyError:
            pass
    return out


def solve(function):
    blocks = {b.name: b for b in function.blocks}
    state = {b: set() for b in blocks}
    for _ in blocks:
        following = {b: [] for b in blocks}
        for block in function.blocks:
            for dest, args in targets(block.terminal):
                following[dest].append(forward(raw_exit(block, state[block.name]), blocks[dest], args))
        new = {b: set.intersection(*tables) if tables and b != function.entry else set()
               for b, tables in following.items()}
        assert all(state[b] <= new[b] for b in blocks)
        if new == state:
            return new
        state = new
    return state


def verify_invariant(function, state):
    """Pull each claimed equation through every original edge independently."""
    blocks = {b.name: b for b in function.blocks}
    if state.keys() != blocks.keys() or state[function.entry]:
        return False
    for dest in function.blocks:
        for result, (op, args) in state[dest.name]:
            if op not in TOTAL or result not in dest.binders:
                return False
            if any(a[0] == "r" and a[1] not in dest.binders for a in args):
                return False
            seen = False
            for pred in function.blocks:
                for name, actual in targets(pred.terminal):
                    if name != dest.name:
                        continue
                    seen = True
                    slots = dict(zip(dest.binders, actual, strict=True))
                    pulled_result = slots[result]
                    if pulled_result[0] != "r":
                        return False
                    pulled = (pulled_result[1], key(op, [slots[a[1]] if a[0] == "r" else a for a in args]))
                    # Do not call forward or raw_exit here.
                    if pulled not in state[pred.name] and not any(
                        i.op in TOTAL and equation(i) == pulled for i in pred.body
                    ):
                        return False
            if not seen:
                return False
    return True


def substitute(term, rep):
    def edge(t):
        return t[0], tuple(map(rep, t[1]))
    match term[0]:
        case "return": return "return", rep(term[1])
        case "jump": return "jump", edge(term[1])
        case "branch": return "branch", rep(term[1]), edge(term[2]), edge(term[3])
        case _: return term


def rewrite(function, state):
    blocks = []
    for b in function.blocks:
        equations = sorted(state[b.name])
        aliases = {}
        rep = lambda a: aliases.get(a[1], a) if a[0] == "r" else a
        code = []
        for i in b.body:
            args = tuple(map(rep, i.args))
            if i.op == "copy":
                aliases[i.name] = args[0]
                code.append(replace(i, args=args))
                continue
            leader = next((rep(reg(n)) for n, (op, operands) in equations
                           if key(op, map(rep, operands)) == key(i.op, args)), None) if i.op in TOTAL else None
            if leader is not None:
                aliases[i.name] = leader
                code.append(Instruction(i.name, "copy", (leader,)))
            else:
                code.append(replace(i, args=args))
                if i.op in TOTAL:
                    equations.insert(0, (i.name, key(i.op, args)))
        blocks.append(replace(b, body=tuple(code), terminal=substitute(b.terminal, rep)))
    return replace(function, blocks=tuple(blocks))


def verify_rewrite(source, candidate, state):
    if source.entry != candidate.entry or len(source.blocks) != len(candidate.blocks):
        return False
    for before, after in zip(source.blocks, candidate.blocks):
        if (before.name, before.binders, len(before.body)) != (after.name, after.binders, len(after.body)):
            return False
        equations = set(state[before.name])
        aliases = {}
        def rep(a):
            return aliases.get(a[1], a) if a[0] == "r" else a
        for old, new in zip(before.body, after.body):
            if old.name != new.name:
                return False
            expected = tuple(map(rep, old.args))
            if new.op == old.op and new.args == expected:
                pass
            elif old.op in TOTAL and new.op == "copy" and len(new.args) == 1:
                if not any(rep(reg(n)) == new.args[0] and
                           key(op, map(rep, args)) == key(old.op, expected)
                           for n, (op, args) in equations):
                    return False
            else:
                return False
            if old.op in TOTAL:
                equations.add(equation(old))
            if new.op == "copy":
                aliases[new.name] = rep(new.args[0])
        if substitute(before.terminal, rep) != after.terminal:
            return False
    return True


def checked(function):
    state = solve(function)
    assert verify_invariant(function, state)
    result = rewrite(function, state)
    assert verify_rewrite(function, result, state)
    rows, roots = graph(result)
    return project(result, sparse(rows, roots)[0])


def diamond(a, b, swapped=False):
    return Function(0, (
        Block(3, (30, 31), (Instruction(32, "add", (reg(30), lit(7))),), ("return", reg(32))),
        Block(2, (), (Instruction(20, "copy", (param(1),)),
                      Instruction(21, b, (lit(7), reg(20)) if swapped else (reg(20), lit(7)))),
              ("jump", (3, (reg(20), reg(21))))),
        Block(1, (), (Instruction(10, "copy", (param(1),)),
                      Instruction(11, a, (reg(10), lit(7)))), ("jump", (3, (reg(10), reg(11))))),
        Block(0, (), (), ("branch", param(0), (1, ()), (2, ()))),
    ))


def chain(length):
    blocks = [Block(0, (), (Instruction(1, "mul", (param(0), lit(3))),), ("jump", (1, (reg(1),))))]
    for n in range(1, length):
        blocks.append(Block(n, (n * 10,), (), ("jump", (n + 1, (reg(n * 10),)))))
    blocks.append(Block(length, (length * 10,), (Instruction(length * 10 + 1, "mul", (lit(3), param(0))),),
                        ("return", reg(length * 10 + 1))))
    return Function(0, tuple(reversed(blocks)))


def loop(preserve):
    return Function(0, (
        Block(0, (), (Instruction(1, "add", (param(0), lit(1))),), ("jump", (1, (reg(1), param(0))))),
        Block(1, (10, 11), (Instruction(12, "add", (param(0), lit(1))),
                           Instruction(13, "eq", (reg(11), lit(0))),
                           Instruction(14, "sub", (reg(11), lit(1)))),
              ("branch", reg(13), (2, (reg(12),)), (1, (reg(12 if preserve else 14), reg(14))))),
        Block(2, (20,), (), ("return", reg(20))),
    ))


def compare(source, args):
    reduced = checked(source)
    assert execute(source, args) == execute(reduced, args)
    return reduced


def main():
    count = 0
    for a, b, swapped, branch, value in product(TOTAL, TOTAL, (False, True), (0, 1), range(16)):
        f = diamond(a, b, swapped)
        result = compare(f, {0: branch, 1: value})
        assert bool(result.blocks[0].body) == (a != "add" or b != "add")
        count += 1
    print(f"diamond observations: {count}")
    for n in range(1, 33):
        f = chain(n)
        for value in (0, 1, 2, MASK, 1 << 63):
            result = compare(f, {0: value})
            assert result.blocks[0].body == ()
    print("multihop observations: 160")
    for preserve, n in product((False, True), range(32)):
        f = loop(preserve)
        result = compare(f, {0: n})
        assert any(i.name == 12 for i in result.blocks[1].body) == (not preserve)
    print("loop observations: 64")
    rng = Random(24024)
    for _ in range(1000):
        code = []
        atoms = [param(0), lit(0), lit(1), lit(MASK)]
        for n in range(1, rng.randrange(4, 25)):
            op = rng.choice(["add", "sub", "mul", "eq", "copy", "call", "quot"])
            args = (rng.choice(atoms),) if op == "copy" else tuple(rng.choices(atoms, k=2))
            code.append(Instruction(n, op, args))
            atoms.append(reg(n))
        f = Function(0, (Block(0, (), tuple(code), ("return", atoms[-1])),))
        compare(f, {0: rng.getrandbits(64)})
    print("randomized effect/trap observations: 1000")
    f = diamond("add", "sub")
    forged = solve(f)
    forged[3].add((31, key("add", (reg(30), lit(7)))))
    assert not verify_invariant(f, forged)
    f = loop(False)
    forged = solve(f)
    forged[1].add((10, key("add", (param(0), lit(1)))))
    assert not verify_invariant(f, forged)
    f = chain(3)
    state = solve(f)
    candidate = rewrite(f, state)
    bad = replace(candidate.blocks[0], body=(Instruction(31, "copy", (param(0),)),), terminal=("return", param(0)))
    assert not verify_rewrite(f, replace(candidate, blocks=(bad,) + candidate.blocks[1:]), state)
    forged = solve(f)
    forged[0].add((1, key("mul", (param(0), lit(3)))))
    assert not verify_invariant(f, forged)
    print("forged-certificate/replacement rejections: 4")
    print("Cycle 24 reference model: PASS")


if __name__ == "__main__":
    main()
