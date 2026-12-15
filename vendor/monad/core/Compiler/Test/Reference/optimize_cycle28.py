#!/usr/bin/env python3
"""Cycle 28: edge factoring and loop preparation reference model.

The producer groups predecessor families using the Cycle 27 natural-loop
solver. The audit compares original and candidate terminal slots; the
normal-form oracle counts actual incoming occurrences independently of
request selection. The evaluator checks return values and ordered calls.
These are executable models, not executions of the Monad source.
"""
from dataclasses import replace
from itertools import product
from random import Random

from optimize_cycle22 import Block, Function, Instruction, execute, targets, lit, reg, param
from optimize_cycle27 import Graph, produce, audit as audit_forest
from optimize_cycle25 import silent_diverges


def cfg(f):
    return Graph(f.entry, {b.name: tuple(t for t, _ in targets(b.terminal)) for b in f.blocks})


def factor(f, dest, owners):
    blocks = {b.name: b for b in f.blocks}
    new = max(blocks) + 1
    used = {i for b in f.blocks for i in (*b.binders, *(x.name for x in b.body))}
    start = max(used, default=-1) + 1
    binders = tuple(range(start, start + len(blocks[dest].binders)))

    def edit(b):
        def edge(t):
            return (new, t[1]) if b.name in owners and t[0] == dest else t
        t = b.terminal
        if t[0] == 'jump':
            t = ('jump', edge(t[1]))
        elif t[0] == 'branch':
            t = ('branch', t[1], edge(t[2]), edge(t[3]))
        return replace(b, terminal=t)

    adapter = Block(new, binders, (), ('jump', (dest, tuple(map(reg, binders)))))
    return replace(f, blocks=tuple(map(edit, f.blocks)) + (adapter,)), (dest, tuple(sorted(owners)), new)


def audit_factor(f, edit, g):
    dest, owners, new = edit
    blocks = {b.name: b for b in f.blocks}
    if (new in blocks or dest not in blocks or not owners
            or tuple(sorted(set(owners))) != owners or f.entry != g.entry
            or len(g.blocks) != len(f.blocks) + 1):
        return False
    if not set(owners) <= cfg(f).incoming(dest):
        return False
    for old, candidate in zip(f.blocks, g.blocks[:-1], strict=True):
        if (old.name, old.binders, old.body) != (candidate.name, candidate.binders, candidate.body):
            return False
        a, b = old.terminal, candidate.terminal
        if a[0] != b[0]:
            return False
        if a[0] not in ('jump', 'branch'):
            if a != b:
                return False
            continue
        if a[0] == 'branch' and a[1] != b[1]:
            return False
        for (target, args), (actual, values) in zip(targets(a), targets(b), strict=True):
            expected = new if old.name in owners and target == dest else target
            if expected != actual or args != values:
                return False
    adapter = g.blocks[-1]
    used = {i for b in f.blocks for i in (*b.binders, *(x.name for x in b.body))}
    return (adapter.name == new and not adapter.body
            and len(adapter.binders) == len(blocks[dest].binders)
            and len(set(adapter.binders)) == len(adapter.binders)
            and not used.intersection(adapter.binders)
            and adapter.terminal == ('jump', (dest, tuple(map(reg, adapter.binders)))))


def request(f):
    graph = cfg(f)
    cert = produce(graph)
    assert audit_forest(graph, cert)
    if cert.residual:
        return 'irreducible'
    if graph.entry in cert.loops:
        return 'entry'
    for h, (latches, members) in sorted(cert.loops.items(), key=lambda p: (len(p[1][1]), p[0])):
        outside = graph.incoming(h) - members
        if len(outside) != 1 or len(graph.edges[next(iter(outside))]) != 1:
            return h, outside
        if len(latches) > 1:
            return h, latches
        exits = {t for p in members for t in graph.edges[p]} - members
        for t in sorted(exits):
            incoming = graph.incoming(t)
            if incoming - members:
                return t, incoming & members
    return 'ready'


def canonical(f):
    """Count incoming occurrences in original terminal syntax, not requests."""
    graph = cfg(f)
    forest = produce(graph)
    if forest.residual or graph.entry in forest.loops:
        return False
    edges = [(b.name, t) for b in f.blocks for t, _ in targets(b.terminal)]
    for h, (_, body) in forest.loops.items():
        external = [p for p, t in edges if t == h and p not in body]
        internal = [p for p, t in edges if t == h and p in body]
        if len(external) != 1 or len(internal) != 1:
            return False
        if sum(p == external[0] for p, _ in edges) != 1:
            return False
        for p, t in edges:
            if p in body and t not in body and any(v == t and q not in body for q, v in edges):
                return False
    return True


def prepare(f, budget):
    history = []
    for _ in range(budget + 1):
        action = request(f)
        if isinstance(action, str):
            assert (action == 'ready') == canonical(f)
            return f, history, action
        if len(history) == budget:
            return f, history, 'limit'
        g, edit = factor(f, *action)
        assert audit_factor(f, edit, g)
        assert len(g.blocks) == len(f.blocks) + 1
        history.append((edit, g))
        f = g
    raise AssertionError('budget error')


def fixture(n, m, x, y):
    # Distinct paths choose initial values; each iteration swaps carried
    # payloads and observes one call. A bypass enters the shared exit.
    return Function(0, (
        Block(0, (), (), ('branch', param(0), (10, ()), (20, ()))),
        Block(10, (), (), ('branch', param(1), (40, (lit(n), lit(x), lit(y))), (90, (lit(99), lit(y), lit(x))))),
        Block(20, (), (), ('jump', (40, (lit(m), lit(y), lit(x))))),
        Block(40, (100, 101, 102), (Instruction(103, 'eq', (reg(100), lit(0))),),
              ('branch', reg(103), (90, (reg(100), reg(101), reg(102))), (50, (reg(100), reg(101), reg(102))))),
        Block(50, (104, 105, 106), (Instruction(107, 'call', (reg(105), reg(106))),),
              ('branch', param(0), (60, (reg(104), reg(105), reg(106))), (70, (reg(104), reg(105), reg(106))))),
        Block(60, (108, 109, 110), (Instruction(111, 'sub', (reg(108), lit(1))),),
              ('jump', (40, (reg(111), reg(110), reg(109))))),
        Block(70, (112, 113, 114), (Instruction(115, 'sub', (reg(112), lit(1))),),
              ('jump', (40, (reg(115), reg(114), reg(113))))),
        Block(90, (116, 117, 118), (Instruction(119, 'sub', (reg(117), reg(118))),), ('return', reg(119))),
    ))


def observations():
    count = 0
    for n, m, x, y in product(range(4), range(4), (-1, 0, 7), (0, 1, 99)):
        f = fixture(n, m, x, y)
        g, hist, stop = prepare(f, 3)
        assert stop == 'ready' and len(hist) == 3
        assert prepare(g, 0) == (g, [], 'ready')
        for a, b in product((0, 1), repeat=2):
            before = execute(f, {0: a, 1: b}, 1000)[:2]
            after = execute(g, {0: a, 1: b}, 1000)[:2]
            assert before == after and before[0] != 'fuel'
            count += 1
        for budget in range(3):
            _, partial, reason = prepare(f, budget)
            assert len(partial) == budget and reason == 'limit'
    return count


def graph_cases():
    rng = Random(28028)
    counts = {'ready': 0, 'limit': 0, 'irreducible': 0, 'entry': 0}
    for _ in range(1000):
        # A reachable spine and arbitrary alternate edges; no parallel arms.
        labels = rng.sample(range(1, 1000), rng.randint(2, 10))
        blocks = []
        for i, name in enumerate(labels):
            successor = labels[i + 1] if i + 1 < len(labels) else None
            alternate = rng.choice(labels)
            if successor is None:
                term = ('return', lit(1)) if rng.random() < .5 else ('jump', (alternate, ()))
            elif successor == alternate or rng.random() < .25:
                term = ('jump', (successor, ()))
            else:
                term = ('branch', param(i), (successor, ()), (alternate, ()))
            blocks.append(Block(name, (), (), term))
        f = Function(labels[0], tuple(blocks))
        g, hist, stop = prepare(f, 24)
        assert len(g.blocks) == len(f.blocks) + len(hist)
        if stop == 'ready':
            assert canonical(g) and prepare(g, 0) == (g, [], 'ready')
        counts[stop] += 1
    assert counts['ready'] > 0 and counts['irreducible'] > 0 and counts['entry'] > 0
    print('Random graph outcomes:', counts)
    return sum(counts.values())


def mutations():
    f = fixture(2, 3, 7, 9)
    g, edit = factor(f, 40, {10, 20})
    assert audit_factor(f, edit, g)
    d, owners, new = edit
    adapter = g.blocks[-1]
    variants = [
        ((d, (10, 90), new), g),
        ((d, (10, 10, 20), new), g),
        ((d, (), new), g),
        ((d, owners, 40), g),
        (edit, f),
        (edit, replace(g, blocks=g.blocks[:-1] + (replace(adapter, terminal=('jump', (d, tuple(map(reg, reversed(adapter.binders)))))),))),
        (edit, replace(g, blocks=g.blocks[:-1] + (replace(adapter, body=(Instruction(999, 'call', ()),)),))),
        (edit, replace(g, blocks=g.blocks[:-1] + (replace(adapter, binders=(100, *adapter.binders[1:])),))),
        (edit, replace(g, blocks=(replace(g.blocks[0], terminal=('branch', lit(0), (10, ()), (20, ()))), *g.blocks[1:]))),
    ]
    for claim, candidate in variants:
        assert not audit_factor(f, claim, candidate)
    return len(variants)


def divergence():
    count = 0
    for x, y in product(range(8), repeat=2):
        f = Function(0, (Block(0, (), (), ('jump', (1, (lit(x), lit(y))))),
                         Block(1, (10, 11), (), ('jump', (1, (reg(11), reg(10)))))))
        g, edit = factor(f, 1, {1})
        assert audit_factor(f, edit, g) and silent_diverges(f, {}) and silent_diverges(g, {})
        count += 1
    return count


def nested_cases():
    # Both natural loops have a conditional entrance and a shared exit.
    # The inner exit adapter becomes part of the outer loop: the forest
    # must be recomputed rather than treating it as an immutable region.
    f = Function(0, (
        Block(0, (), (), ('branch', param(0), (10, ()), (90, ()))),
        Block(10, (), (), ('branch', param(1), (15, ()), (90, ()))),
        Block(15, (), (), ('branch', param(2), (20, ()), (40, ()))),
        Block(20, (), (), ('branch', param(3), (30, ()), (40, ()))),
        Block(30, (), (), ('jump', (20, ()))),
        Block(40, (), (), ('jump', (10, ()))),
        Block(90, (), (), ('return', lit(9))),
    ))
    g, history, stop = prepare(f, 8)
    assert stop == 'ready' and len(history) == 4 and canonical(g)
    forest = produce(cfg(g))
    assert set(forest.loops) == {10, 20}
    inner_exit = history[1][0][2]
    assert inner_exit in forest.loops[10][1] and inner_exit not in forest.loops[20][1]

    def outcome(function, inputs):
        blocks = {b.name: b for b in function.blocks}
        cursor, seen = function.entry, set()
        while cursor not in seen:
            seen.add(cursor)
            term = blocks[cursor].terminal
            if term[0] == 'return':
                return term[1]
            cursor = term[1][0] if term[0] == 'jump' else term[2 if inputs[term[1][1]] else 3][0]
        return 'diverges'

    for values in product((0, 1), repeat=4):
        assert outcome(f, values) == outcome(g, values)
    return 16


if __name__ == '__main__':
    counts = {'observations': observations(), 'random graphs': graph_cases(),
              'forged edits rejected': mutations(), 'exact divergence cases': divergence(), 'nested-loop outcomes': nested_cases()}
    print('Cycle 28 reference:', counts, 'total', sum(counts.values()))
