#!/usr/bin/env python3
"""Reference LICM: lexical transport, inductive invariance, and observations.

This model exercises the mathematical contract independently of the native
Monad implementation. The producer discovers backward obligations; the audit
checks each claimed equality directly at all source edge occurrences.
"""
from dataclasses import dataclass, replace
from itertools import product
from random import Random

from optimize_cycle22 import Block, Function, Instruction, execute, targets, lit, reg, param
from optimize_cycle28 import cfg
from optimize_cycle27 import produce, audit as audit_forest
from optimize_cycle22 import MASK

SAFE = frozenset({'add', 'sub', 'mul', 'eq'})


@dataclass(frozen=True)
class Edit:
    header: int
    preheader: int
    old: int
    fresh: int
    origins: tuple
    carries: tuple


def incoming(f, dest):
    return [(b.name, args) for b in f.blocks for t, args in targets(b.terminal) if t == dest]


def region(f, header):
    graph = cfg(f)
    forest = produce(graph)
    assert audit_forest(graph, forest)
    if forest.residual or header not in forest.loops:
        return None
    _, members = forest.loops[header]
    entries = [(b.name, t, args) for b in f.blocks if b.name not in members
               for t, args in targets(b.terminal) if t in members]
    if len(entries) != 1 or entries[0][1] != header:
        return None
    pre = next(b for b in f.blocks if b.name == entries[0][0])
    if pre.terminal[0] != 'jump':
        return None
    return members, pre.name, entries[0][2]


def closure(f, members, header, seed):
    owners = {x: (b, i) for b in f.blocks for i, x in enumerate(b.binders)}
    pending, seen = [seed], set()
    while pending:
        name = pending.pop()
        if name in seen:
            continue
        if name not in owners:
            return None
        b, slot = owners[name]
        if b.name not in members or (b.name == header and name != seed):
            return None
        seen.add(name)
        for owner, actuals in incoming(f, b.name):
            if owner in members:
                kind, value = actuals[slot]
                if kind != 'r':
                    return None
                pending.append(value)
    return frozenset(seen)


def support_ok(f, members, header, seed, support):
    blocks = {b.name: b for b in f.blocks}
    domain = {x for b in f.blocks if b.name in members for x in b.binders}
    if (seed not in support or not support <= domain
            or support.intersection(blocks[header].binders) != {seed}):
        return False
    for b in f.blocks:
        if b.name not in members:
            continue
        for dest, args in targets(b.terminal):
            if dest not in members:
                continue
            for x, atom in zip(blocks[dest].binders, args, strict=True):
                if x in support and (atom[0] != 'r' or atom[1] not in support):
                    return False
    return True


def extend_terminal(t, members, name):
    def extend(edge):
        dest, args = edge
        return dest, args + (reg(name),) if dest in members else args
    if t[0] == 'jump':
        return 'jump', extend(t[1])
    if t[0] == 'branch':
        return 'branch', t[1], extend(t[2]), extend(t[3])
    return t


def propose(f, header):
    r = region(f, header)
    if r is None:
        return None
    members, pre, actuals = r
    h = next(b for b in f.blocks if b.name == header)
    bindings = dict(zip(h.binders, actuals, strict=True))
    for ins in h.body:
        if ins.op not in SAFE:
            continue
        origins = []
        for atom in ins.args:
            if atom[0] != 'r':
                origins.append((atom, frozenset()))
            elif atom[1] in bindings:
                support = closure(f, members, header, atom[1])
                if support is None:
                    break
                origins.append((bindings[atom[1]], support))
            else:
                break
        else:
            used = {x for b in f.blocks for x in (*b.binders, *(i.name for i in b.body))}
            fresh = max(used, default=-1) + 1
            carries = {owner: ins.name if owner == header else fresh + 1 + k
                       for k, owner in enumerate(sorted(members))}
            moved = Instruction(fresh, ins.op, tuple(atom for atom, _ in origins))
            blocks = []
            for b in f.blocks:
                if b.name == pre:
                    blocks.append(replace(b, body=b.body + (moved,),
                                          terminal=extend_terminal(b.terminal, members, fresh)))
                elif b.name in members:
                    slot = carries[b.name]
                    blocks.append(replace(b, binders=b.binders + (slot,),
                                          body=tuple(i for i in b.body if i.name != ins.name),
                                          terminal=extend_terminal(b.terminal, members, slot)))
                else:
                    blocks.append(b)
            return Edit(header, pre, ins.name, fresh, tuple(origins), tuple(carries.items())), replace(f, blocks=tuple(blocks))
    return None


def audit(f, edit, g):
    r = region(f, edit.header)
    if r is None or f.entry != g.entry or len(f.blocks) != len(g.blocks):
        return False
    members, pre, actuals = r
    if pre != edit.preheader:
        return False
    h = next(b for b in f.blocks if b.name == edit.header)
    matches = [i for i in h.body if i.name == edit.old]
    if len(matches) != 1 or matches[0].op not in SAFE:
        return False
    ins = matches[0]
    if len(ins.args) != len(edit.origins):
        return False
    initial = dict(zip(h.binders, actuals, strict=True))
    for old, (atom, support) in zip(ins.args, edit.origins, strict=True):
        if old[0] == 'r':
            if old[1] not in initial or initial[old[1]] != atom:
                return False
            if not support_ok(f, members, h.name, old[1], support):
                return False
        elif old != atom or support:
            return False
    used = {x for b in f.blocks for x in (*b.binders, *(i.name for i in b.body))}
    slots = dict(edit.carries)
    if (len(slots) != len(edit.carries) or slots.keys() != members
            or slots[h.name] != ins.name or len(set(slots.values())) != len(slots)
            or edit.fresh in used or edit.fresh in slots.values()
            or any(x in used for owner, x in slots.items() if owner != h.name)):
        return False
    for a, b in zip(f.blocks, g.blocks, strict=True):
        if a.name != b.name:
            return False
        carry = edit.fresh if a.name == pre else slots.get(a.name)
        if a.name == pre:
            if a.binders != b.binders or b.body[:-1] != a.body or not b.body:
                return False
            moved = b.body[-1]
            if (moved.name, moved.op, moved.args) != (edit.fresh, ins.op, tuple(x[0] for x in edit.origins)):
                return False
        elif a.name in members:
            if b.binders[:-1] != a.binders or b.binders[-1:] != (carry,):
                return False
            if b.body != tuple(i for i in a.body if i.name != edit.old):
                return False
        elif a != b:
            return False
        if carry is None:
            continue
        if a.terminal[0] != b.terminal[0]:
            return False
        if a.terminal[0] not in ('jump', 'branch'):
            if a.terminal != b.terminal:
                return False
            continue
        if a.terminal[0] == 'branch' and a.terminal[1] != b.terminal[1]:
            return False
        for (dest, args), (actual, values) in zip(targets(a.terminal), targets(b.terminal), strict=True):
            if dest != actual:
                return False
            if dest in members:
                if values[:-1] != args or values[-1:] != (reg(carry),):
                    return False
            elif values != args:
                return False
    return True


def fixture(vary=False, op='add', chain=True, call=True):
    body = ([Instruction(102, 'call', (reg(101),))] if call else []) + [
        Instruction(103, op, (reg(101), lit(7) if op != 'quot' else lit(0))),
    ]
    if chain:
        body.append(Instruction(104, 'mul', (reg(103), lit(3))))
    result = 104 if chain else 103
    body.append(Instruction(105, 'eq', (reg(100), lit(0))))
    latch = [Instruction(112, 'sub', (reg(110), lit(1)))]
    if vary:
        latch.append(Instruction(113, 'add', (reg(111), lit(1))))
    return Function(0, (
        Block(0, (), (), ('jump', (10, (param(0), param(1))))),
        Block(10, (100, 101), tuple(body), ('branch', reg(105), (90, (reg(result),)), (20, (reg(100), reg(101))))),
        Block(20, (110, 111), tuple(latch), ('jump', (10, (reg(112), reg(113 if vary else 111))))),
        Block(90, (120,), (), ('return', reg(120))),
    ))


def optimize(f, header, budget=8):
    current = f
    steps = []
    for _ in range(budget):
        result = propose(current, header)
        if result is None:
            break
        edit, candidate = result
        assert audit(current, edit, candidate)
        steps.append((edit, candidate))
        current = candidate
    return current, steps



def silent_diverges(f, inputs):
    """Exact recurrence detection in the total, call-free word fragment."""
    blocks = {b.name: b for b in f.blocks}
    state = (f.entry, ())
    seen = set()
    while state not in seen:
        seen.add(state)
        label, values = state
        block = blocks[label]
        env = dict(zip(block.binders, values, strict=True))

        def read(a):
            kind, value = a
            return (env[value] if kind == 'r' else inputs[value] if kind == 'p' else value) & MASK

        for ins in block.body:
            a, b = map(read, ins.args)
            assert ins.op in SAFE
            result = {'add': a+b, 'sub': a-b, 'mul': a*b, 'eq': int(a == b)}[ins.op]
            env[ins.name] = result & MASK
        term = block.terminal
        if term[0] in ('return', 'trap'):
            return False
        target, args = term[1] if term[0] == 'jump' else term[2 if read(term[1]) else 3]
        state = (target, tuple(map(read, args)))
    return True

def check():
    f = fixture()
    g, steps = optimize(f, 10)
    assert len(steps) == 2 and propose(g, 10) is None
    assert len(g.blocks[0].body) == 2
    count = 0
    for n, value in product(range(17), [-2**63, -17, -1, 0, 1, 7, 2**63-1]):
        assert execute(f, {0: n, 1: value}) == execute(g, {0: n, 1: value})
        count += 1
    print(f'finite loop / chain observations: {count}')
    rng = Random(29)
    for _ in range(1000):
        variant = rng.choice([True, False])
        op = rng.choice(['add', 'sub', 'mul', 'quot'])
        chain = rng.choice([True, False])
        source = fixture(variant, op, chain, rng.choice([True, False]))
        final, history = optimize(source, 10)
        assert len(history) == (0 if variant or op == 'quot' else 2 if chain else 1)
        params = {0: rng.randrange(24), 1: rng.randrange(-2**63, 2**63)}
        assert execute(source, params) == execute(final, params)
    print('randomized variant, trap and call observations: 1000')
    edit, candidate = steps[0]
    forged = [replace(edit, origins=((param(1), frozenset({101})), (lit(7), frozenset()))),
              replace(edit, origins=((param(0), frozenset({101, 111})), (lit(7), frozenset()))),
              replace(edit, fresh=101), replace(edit, carries=((10, 103),)),
              replace(edit, carries=((10, 103), (20, 103))), replace(edit, preheader=20)]
    for witness in forged:
        assert not audit(f, witness, candidate)
    assert not audit(f, edit, f)
    bad = replace(candidate, blocks=tuple(replace(b, terminal=('jump', (10, (reg(112), reg(111), reg(111)))))
                                         if b.name == 20 else b for b in candidate.blocks))
    assert not audit(f, edit, bad)
    print('forged witness / candidate rejections: 8')
    # Enumerate all subsets of a small support universe and independently
    # verify that the backward closure is contained in every valid witness.
    members = {10, 20}
    names = [100, 101, 110, 111]
    tested = 0
    for vary, seed in product([False, True], [100, 101]):
        source = fixture(vary)
        minimal = closure(source, members, 10, seed)
        for bits in product([False, True], repeat=len(names)):
            support = {n for n, bit in zip(names, bits) if bit}
            valid = support_ok(source, members, 10, seed, support)
            if valid:
                assert minimal is not None and minimal <= support
            tested += 1
        if minimal is not None:
            assert support_ok(source, members, 10, seed, minimal)
    print(f'exhaustive transport subsets: {tested}')
    # An infinite self-loop retains its exact repeated-state divergence.
    source = Function(0, (
        Block(0, (), (), ('jump', (10, (param(0),)))),
        Block(10, (100,), (Instruction(101, 'add', (reg(100), lit(7))),),
              ('jump', (10, (reg(100),)))),
    ))
    final, history = optimize(source, 10)
    assert len(history) == 1
    for n in range(64):
        assert silent_diverges(source, {0: n}) and silent_diverges(final, {0: n})
    print('exact silent-cycle checks: 64')
    # The inner preheader is the outer header. Hoisting across the inner
    # boundary must not make a value globally available without proof.
    nested = Function(0, (
        Block(0, (), (), ('jump', (10, (param(0),)))),
        Block(10, (100,), (), ('jump', (20, (param(1), reg(100))))),
        Block(20, (200, 201), (
            Instruction(202, 'add', (reg(201), lit(7))),
            Instruction(203, 'eq', (reg(200), lit(0))),
        ), ('branch', reg(203), (30, (reg(201), reg(202))), (25, (reg(200), reg(201))))),
        Block(25, (250, 251), (Instruction(252, 'sub', (reg(250), lit(1))),),
              ('jump', (20, (reg(252), reg(251))))),
        Block(30, (300, 301), (Instruction(302, 'eq', (reg(300), lit(0))),),
              ('branch', reg(302), (90, (reg(301),)), (40, (reg(300),)))),
        Block(40, (400,), (Instruction(401, 'sub', (reg(400), lit(1))),),
              ('jump', (10, (reg(401),)))),
        Block(90, (900,), (), ('return', reg(900))),
    ))
    nested_final, nested_steps = optimize(nested, 20)
    assert len(nested_steps) == 1
    # The moved expression depends on the varying outer counter. It is
    # invariant for an inner activation but not across outer activations.
    assert propose(nested_final, 10) is None
    for outer, inner in product(range(8), repeat=2):
        inputs = {0: outer, 1: inner}
        assert execute(nested, inputs, limit=1024) == execute(nested_final, inputs, limit=1024)
    print('nested loop activation observations: 64')
    print(f'Cycle 29 reference model: {count + 1000 + 8 + tested + 128} checks passed')


if __name__ == '__main__':
    check()
