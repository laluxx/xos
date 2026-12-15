#!/usr/bin/env python3
"""Reference model of revision-scoped incidence and bounded round composition.

The individual transformations come from the preceding executable models;
this file exercises their composition, not the Monad implementation. The
model deliberately distinguishes a complete round from a single rewrite and
checks source continuity independently of the scheduler's termination logic.
"""
from dataclasses import dataclass, replace
from itertools import product
from random import Random

from optimize_cycle22 import Block, Function, Instruction, graph, project, sparse, targets, param, reg, lit
from optimize_cycle23 import sparse_flow, dense_oracle, rewrite as rewrite_constants
from optimize_cycle24 import solve, verify_invariant, rewrite as rewrite_values, verify_rewrite
from optimize_cycle25 import normalize, admitted, observation


def occurrences(function):
    for b in function.blocks:
        arms = {"jump": ("jump",), "branch": ("true", "false")}.get(b.terminal[0], ())
        for arm, (dest, args) in zip(arms, targets(b.terminal), strict=True):
            yield dest, (b.name, arm, args)


def index(function):
    rows = {}
    for dest, edge in occurrences(function):
        rows.setdefault(dest, []).append(edge)
    return tuple((dest, tuple(edges)) for dest, edges in sorted(rows.items()))


def verify_index(function, rows):
    # Pull each destination's inverse image directly from source terminals.
    # This checker neither invokes index nor uses occurrences.
    previous, count = -1, 0
    for dest, proposed in rows:
        if dest <= previous or not proposed:
            return False
        previous = dest
        expected = []
        for b in function.blocks:
            t = b.terminal
            if t[0] == "jump" and t[1][0] == dest:
                expected.append((b.name, "jump", t[1][1]))
            if t[0] == "branch":
                if t[2][0] == dest:
                    expected.append((b.name, "true", t[2][1]))
                if t[3][0] == dest:
                    expected.append((b.name, "false", t[3][1]))
        if tuple(expected) != proposed:
            return False
        count += len(proposed)
    return count == sum({"jump": 1, "branch": 2}.get(b.terminal[0], 0) for b in function.blocks)


def shape(function):
    return function.entry, tuple((b.name, tuple(t[0] for t in targets(b.terminal)),
                                   b.terminal[0] if targets(b.terminal) else None) for b in function.blocks)


def incidence(function):
    return shape(function), tuple(occurrences(function))


def refresh(old, rows, new):
    return rows if incidence(old) == incidence(new) and verify_index(old, rows) else index(new)


def size(f):
    return (len(f.blocks), sum(len(b.body) for b in f.blocks),
            sum(len(b.binders) + len(b.body) for b in f.blocks),
            sum(len(targets(b.terminal)) for b in f.blocks))


@dataclass(frozen=True)
class Round:
    source: Function
    stages: tuple[tuple[Function, Function], ...]

    @property
    def target(self):
        return self.stages[-1][1]


def round_once(source):
    assert admitted(source)
    values, blocks, edges, _ = sparse_flow(source)
    assert (values, blocks, edges) == dense_oracle(source)
    constant = rewrite_constants(source, values, blocks)
    state = solve(constant)
    assert verify_invariant(constant, state)
    numbered = rewrite_values(constant, state)
    assert verify_rewrite(constant, numbered, state)
    demand = project(numbered, sparse(*graph(numbered))[0])
    normalized, _ = normalize(demand)
    return Round(source, ((source, constant), (constant, numbered),
                          (numbered, demand), (demand, normalized)))


def decide(before, after, history, remaining):
    if before == after:
        return "stable"
    if after in history:
        return "repeated"
    return "limit" if remaining == 0 else None


def schedule(source, budget, run=round_once):
    if budget <= 0:
        raise ValueError("no admission")
    history, rounds, current = [], [], source
    for remaining in reversed(range(budget)):
        r = run(current)
        assert r.source == current
        assert all(a >= b for a, b in zip(size(current), size(r.target), strict=True))
        rounds.append(r)
        stop = decide(current, r.target, history, remaining)
        if stop is not None:
            return tuple(rounds), stop
        history.append(current)
        current = r.target
    raise AssertionError("unreachable")


def trace_agrees(source, budget, rounds, stop):
    # Independent characterization of the earliest stopping boundary.
    if not 0 < len(rounds) <= budget:
        return False
    visited = [source]
    for position, r in enumerate(rounds):
        if r.source != visited[-1] or len(r.stages) != 4:
            return False
        cursor = r.source
        for before, after in r.stages:
            if cursor != before:
                return False
            cursor = after
        if any(a < b for a, b in zip(size(r.source), size(cursor), strict=True)):
            return False
        last = position + 1 == len(rounds)
        if cursor in visited:
            expected = "stable" if cursor == visited[-1] else "repeated"
            return last and expected == stop
        visited.append(cursor)
        if last:
            return position + 1 == budget and stop == "limit"
    return False


def feedback(k, op="add"):
    return Function(0, (
        Block(0, (), (Instruction(1, op, (param(0), lit(k))),
                      Instruction(2, "call", (reg(1),))), ("jump", (91, ()))),
        Block(91, (), (Instruction(92, op, (param(0), lit(k))),), ("return", reg(92))),
    ))


def feedback_checks():
    count = 0
    for k, value, op in product((0, 1, 7, 2**63, 2**64 - 1),
                                (0, 1, 3, 2**63, 2**64 - 1), ("add", "mul", "sub")):
        source = feedback(k, op)
        rounds, stop = schedule(source, 8)
        assert stop == "stable" and len(rounds) == 3
        assert size(rounds[0].target)[1] == 3 and size(rounds[-1].target)[1] == 2
        assert trace_agrees(source, 8, rounds, stop)
        assert observation(source, {0: value}) == observation(rounds[-1].target, {0: value})
        for r in rounds:
            for before, after in r.stages:
                assert observation(before, {0: value}) == observation(after, {0: value})
        limited, why = schedule(source, 1)
        assert why == "limit" and trace_agrees(source, 1, limited, why)
        assert not trace_agrees(source, 8, limited, why)
        assert not trace_agrees(source, 1, limited, "stable")
        assert not trace_agrees(source, 8, (rounds[0], rounds[0]), "stable")
        count += 1
    return count


def index_checks(rng, count):
    for _ in range(count):
        labels = rng.sample(range(10**7), rng.randrange(1, 24))
        blocks = []
        for label in labels:
            a, b = rng.choice(labels), rng.choice(labels)
            # Parallel arms are deliberate, and need not satisfy HIR admission.
            terminal = rng.choice((("jump", (a, (lit(7),))),
                                   ("branch", param(0), (a, (lit(7),)), (b, (lit(9),))),
                                   ("return", lit(0))))
            blocks.append(Block(label, (), (), terminal))
        f = Function(labels[0], tuple(blocks))
        rows = index(f)
        assert verify_index(f, rows)
        if rows:
            assert not verify_index(f, rows[:-1])
            assert not verify_index(f, (rows[0],) + rows)
            dest, edges = rows[0]
            assert not verify_index(f, ((dest, edges[:-1]),) + rows[1:])
        assert verify_index(f, refresh(f, (), f))
        # Changing a payload leaves the topology unchanged but invalidates
        # an incidence snapshot. A condition-only edit does not.
        for j, block in enumerate(f.blocks):
            if block.terminal[0] == "branch":
                t = block.terminal
                changed = replace(block, terminal=("branch", t[1], (t[2][0], (lit(11),)), t[3]))
                g = replace(f, blocks=f.blocks[:j] + (changed,) + f.blocks[j+1:])
                assert shape(f) == shape(g) and incidence(f) != incidence(g)
                assert not verify_index(g, rows) and verify_index(g, refresh(f, rows, g))
                condition = replace(block, terminal=("branch", lit(1), t[2], t[3]))
                h = replace(f, blocks=f.blocks[:j] + (condition,) + f.blocks[j+1:])
                assert incidence(f) == incidence(h) and refresh(f, rows, h) is rows
                break
    return count


def recurrence_checks():
    # Synthetic reducer with equal-sized revisions tests the scheduling
    # policy in isolation, without claiming these edits preserve semantics.
    a = feedback(1)
    b = feedback(2)
    c = feedback(3)
    def fake(f, target):
        return Round(f, ((f, target), (target, target), (target, target), (target, target)))
    cases = 0
    for mapping in product((a, b, c), repeat=3):
        table = dict(zip((a, b, c), mapping, strict=True))
        for budget in range(1, 6):
            rounds, stop = schedule(a, budget, lambda f: fake(f, table[f]))
            assert trace_agrees(a, budget, rounds, stop)
            for other in ("stable", "limit", "repeated"):
                if other != stop:
                    assert not trace_agrees(a, budget, rounds, other)
            cases += 1
    return cases


def randomized_composition(rng, count):
    for _ in range(count):
        source = feedback(rng.randrange(2**64), rng.choice(("add", "sub", "mul")))
        # Introduce a chain of silent lexical scopes and extra dead code.
        head, tail = source.blocks
        labels = rng.sample(range(100, 2000), rng.randrange(0, 8))
        chain = [Block(label, (), (), ("jump", (following, ())))
                 for label, following in zip(labels, labels[1:] + [tail.name])]
        if labels:
            head = replace(head, terminal=("jump", (labels[0], ())))
        head = replace(head, body=head.body + (Instruction(7000, "add", (lit(2), lit(3))),))
        blocks = [head, *chain, tail]
        rng.shuffle(blocks)
        source = replace(source, blocks=tuple(blocks))
        args = {0: rng.randrange(2**64)}
        rounds, stop = schedule(source, 8)
        assert stop == "stable" and trace_agrees(source, 8, rounds, stop)
        assert observation(source, args) == observation(rounds[-1].target, args)
        for r in rounds:
            assert observation(r.source, args) == observation(r.target, args)
    return count


if __name__ == "__main__":
    print(f"PASS  phase-ordering feedback observations: {feedback_checks()}")
    print(f"PASS  incidence/revision adversarial fixtures: {index_checks(Random(0x26CFA), 1200)}")
    print(f"PASS  exhaustive synthetic schedule policies: {recurrence_checks()}")
    print(f"PASS  randomized composed optimizer observations: {randomized_composition(Random(0x26C0), 600)}")
    print("NOTE  executable reference model only; no native Monad type checking or execution.")
