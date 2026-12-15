#!/usr/bin/env python3
"""Independent executable reference model for Cycle 22.

This is deliberately not a Monad interpreter or a native compiler test.
The model checks the finite demand algorithm against graph reachability,
then checks observational equivalence on small word-level CFGs. The native
canaries in OptimizeCycle22.mon exercise the actual compiler implementation.
"""

from __future__ import annotations

from dataclasses import dataclass, replace
from itertools import product
from random import Random

MASK = (1 << 64) - 1


def sparse(rows: dict[int, set[int]], roots: set[int]) -> tuple[set[int], int]:
    if not roots <= rows.keys() or any(not xs <= rows.keys() for xs in rows.values()):
        raise ValueError("open demand graph")
    marked = set(roots)
    pending = sorted(roots)
    pops = 0
    while pending:
        value = pending.pop()
        fresh = rows[value] - marked
        marked.update(fresh)
        pending.extend(sorted(fresh))
        pops += 1
    assert pops == len(marked) <= len(rows)
    return marked, pops


def replay(rows: dict[int, set[int]], roots: set[int]) -> set[int]:
    previous: set[int] = set()
    for _ in range(len(rows) + 1):
        following = previous | roots | {
            operand for value, operands in rows.items()
            if value in previous for operand in operands
        }
        assert previous <= following <= rows.keys()
        if previous == following:
            return following
        previous = following
    raise AssertionError("finite bound exceeded")


def oracle(rows: dict[int, set[int]], roots: set[int]) -> set[int]:
    """Independent transitive closure via a Boolean reachability matrix."""
    names = list(rows)
    reach = {(a, b): a == b or b in rows[a] for a in names for b in names}
    for k in names:
        for a in names:
            for b in names:
                reach[a, b] |= reach[a, k] and reach[k, b]
    return {b for b in names if any(reach[a, b] for a in roots)}


def subsets(names: list[int]):
    for bits in product((False, True), repeat=len(names)):
        yield {name for name, keep in zip(names, bits) if keep}


def exhaustive_graphs() -> int:
    names = [7, 19, 103]
    possibilities = list(subsets(names))
    count = 0
    for dependencies in product(possibilities, repeat=len(names)):
        rows = dict(zip(names, dependencies))
        for roots in possibilities:
            live, _ = sparse(rows, roots)
            assert live == replay(rows, roots) == oracle(rows, roots)
            # The result lies inside every root-containing closed set.
            for candidate in possibilities:
                if roots <= candidate and all(rows[v] <= candidate for v in candidate):
                    assert live <= candidate
            count += 1
    return count


def randomized_graphs(rng: Random, count: int) -> None:
    for _ in range(count):
        names = rng.sample(range(10_000), rng.randrange(0, 24))
        rows = {v: {u for u in names if rng.random() < 0.15} for v in names}
        roots = {v for v in names if rng.random() < 0.2}
        live, _ = sparse(rows, roots)
        assert live == replay(rows, roots) == oracle(rows, roots)
        reduced = {v: rows[v] for v in live}
        assert sparse(reduced, roots)[0] == live
    for rows, roots in [({1: {2}}, set()), ({}, {1})]:
        try:
            sparse(rows, roots)
        except ValueError:
            pass
        else:
            raise AssertionError("open graph was accepted")


# Atoms are explicitly tagged so sparse nominal identifiers cannot be confused
# with literal words. A block's edges supply simultaneous arguments.
Atom = tuple[str, int]
Target = tuple[int, tuple[Atom, ...]]


def reg(n: int) -> Atom:
    return ("r", n)


def lit(n: int) -> Atom:
    return ("i", n)


def param(n: int) -> Atom:
    return ("p", n)


@dataclass(frozen=True)
class Instruction:
    name: int
    op: str
    args: tuple[Atom, ...]


@dataclass(frozen=True)
class Block:
    name: int
    binders: tuple[int, ...]
    body: tuple[Instruction, ...]
    terminal: tuple


@dataclass(frozen=True)
class Function:
    entry: int
    blocks: tuple[Block, ...]


def operands(atoms: tuple[Atom, ...]) -> set[int]:
    return {value for kind, value in atoms if kind == "r"}


def targets(terminal: tuple) -> tuple[Target, ...]:
    if terminal[0] == "jump":
        return (terminal[1],)
    if terminal[0] == "branch":
        return terminal[2:4]
    return ()


def graph(function: Function) -> tuple[dict[int, set[int]], set[int]]:
    blocks = {block.name: block for block in function.blocks}
    rows = {v: set() for b in function.blocks for v in b.binders}
    roots: set[int] = set()
    for block in function.blocks:
        for instruction in block.body:
            assert instruction.name not in rows
            rows[instruction.name] = operands(instruction.args)
            if instruction.op in ("call", "quot"):
                roots.add(instruction.name)
        terminal = block.terminal
        if terminal[0] in ("return", "branch"):
            roots |= operands((terminal[1],))
        for target, args in targets(terminal):
            binders = blocks[target].binders
            assert len(binders) == len(args)
            for binder, arg in zip(binders, args):
                rows[binder] |= operands((arg,))
    return rows, roots


def project(function: Function, live: set[int]) -> Function:
    blocks = {block.name: block for block in function.blocks}

    def edge(target: Target) -> Target:
        name, args = target
        binders = blocks[name].binders
        assert len(binders) == len(args)
        return name, tuple(a for b, a in zip(binders, args) if b in live)

    def terminal(term: tuple) -> tuple:
        if term[0] == "jump":
            return ("jump", edge(term[1]))
        if term[0] == "branch":
            return ("branch", term[1], edge(term[2]), edge(term[3]))
        return term

    return replace(function, blocks=tuple(
        replace(block, binders=tuple(v for v in block.binders if v in live),
                body=tuple(i for i in block.body if i.name in live),
                terminal=terminal(block.terminal))
        for block in function.blocks))


def execute(function: Function, parameters: dict[int, int], limit: int = 128):
    blocks = {block.name: block for block in function.blocks}
    block = blocks[function.entry]
    incoming: tuple[int, ...] = ()
    calls: list[tuple[int, ...]] = []
    path: list[int] = []
    for _ in range(limit):
        path.append(block.name)
        assert len(block.binders) == len(incoming)
        env = dict(zip(block.binders, incoming))

        def read(atom: Atom) -> int:
            kind, value = atom
            return (env[value] if kind == "r" else parameters[value] if kind == "p" else value) & MASK

        for instruction in block.body:
            args = tuple(map(read, instruction.args))
            match instruction.op:
                case "copy": result = args[0]
                case "add": result = args[0] + args[1]
                case "sub": result = args[0] - args[1]
                case "mul": result = args[0] * args[1]
                case "eq": result = int(args[0] == args[1])
                case "call":
                    calls.append(args)
                    result = sum(args) + len(calls)
                case "quot":
                    if args[1] == 0:
                        return ("trap", tuple(calls), tuple(path))
                    result = args[0] // args[1]
                case _: raise AssertionError(instruction.op)
            env[instruction.name] = result & MASK
        terminal = block.terminal
        if terminal[0] == "return":
            return (read(terminal[1]), tuple(calls), tuple(path))
        if terminal[0] == "trap":
            return ("trap", tuple(calls), tuple(path))
        target = terminal[1] if terminal[0] == "jump" else terminal[2 if read(terminal[1]) else 3]
        name, args = target
        incoming = tuple(map(read, args))
        block = blocks[name]
    return ("fuel", tuple(calls), tuple(path))


def check_function(function: Function, parameters: dict[int, int]) -> set[int]:
    rows, roots = graph(function)
    live, _ = sparse(rows, roots)
    assert live == replay(rows, roots) == oracle(rows, roots)
    reduced = project(function, live)
    assert graph(reduced)[0].keys() == live
    assert execute(function, parameters) == execute(reduced, parameters)
    assert project(reduced, sparse(*graph(reduced))[0]) == reduced
    return live


def fixtures(rng: Random) -> int:
    # The dead loop-carried SCC consists of 21 and 23.
    loop = Function(9, (
        Block(40, (50,), (), ("return", reg(50))),
        Block(20, (21, 22), (
            Instruction(23, "add", (reg(21), lit(1))),
            Instruction(24, "sub", (reg(22), lit(1))),
            Instruction(25, "eq", (reg(24), lit(0))),
        ), ("branch", reg(25), (40, (reg(24),)), (20, (reg(23), reg(24))))),
        Block(9, (), (), ("jump", (20, (lit(5), param(0))))),
    ))
    for n in range(1, 33):
        assert check_function(loop, {0: n}) == {22, 24, 25, 50}
    diamond = Function(3, (
        Block(30, (51, 52, 53), (Instruction(60, "add", (reg(51), reg(53))),), ("return", reg(60))),
        Block(10, (), (), ("jump", (30, (lit(1), lit(2), lit(3))))),
        Block(20, (), (), ("jump", (30, (lit(4), lit(5), lit(6))))),
        Block(3, (), (), ("branch", param(0), (10, ()), (20, ()))),
    ))
    for choice in (0, 1):
        assert check_function(diamond, {0: choice}) == {51, 53, 60}
    # Test the conservative policy on a future potentially trapping primitive.
    trap = Function(0, (Block(0, (), (Instruction(1, "quot", (lit(1), lit(0))),), ("return", lit(9))),))
    assert check_function(trap, {}) == {1}
    for _ in range(500):
        body: list[Instruction] = []
        names = rng.sample(range(1, 10_000), rng.randrange(1, 25))
        available = [param(0), lit(0), lit(MASK), lit(3)]
        for name in names:
            op = rng.choice(("copy", "add", "sub", "mul", "eq", "call"))
            arity = 1 if op in ("copy", "call") else 2
            body.append(Instruction(name, op, tuple(rng.choice(available) for _ in range(arity))))
            available.append(reg(name))
        function = Function(5, (Block(5, (), tuple(body), ("return", rng.choice(available))),))
        check_function(function, {0: rng.randrange(1 << 64)})
    return 535


def main() -> None:
    rng = Random(0x22DCE)
    print(f"PASS  exhaustive finite demand cases: {exhaustive_graphs():,}")
    randomized_graphs(rng, 1500)
    print("PASS  seeded random demand graphs: 1,500; malformed graph rejections: 2")
    print(f"PASS  bounded word-CFG observational comparisons: {fixtures(rng)}")
    print("NOTE  Python reference model only; no Monad source was executed.")


if __name__ == "__main__":
    main()
