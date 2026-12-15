#!/usr/bin/env python3
"""Cycle 31: finite residue classes, signed intervals and loop progress.

This is an executable reference specification, not a Monad interpreter.
The producer mirrors bit cancellation and ranking discovery. Independent
oracles use enumeration, gcd/inversion, signed integer iteration, and DFS.
"""
from itertools import combinations, product
from math import gcd
from random import Random

from optimize_cycle22 import Block, Function, Instruction, execute, lit, reg, targets
from optimize_cycle29 import region
from optimize_cycle30 import discover, audit, abstract


def odd_root(bits, modulus, d, r):
    if not bits:
        return 0
    b = r % 2
    return 2 * odd_root(bits - 1, modulus // 2, d,
                        ((r - b * d) % modulus) // 2) + b


def solve(bits, d, r):
    modulus, factor = 1 << bits, 1
    if not (0 <= d < modulus and 0 <= r < modulus):
        return None
    while bits:
        if d % 2:
            return 'root', odd_root(bits, modulus, d, r), modulus
        if r % 2:
            return 'obstruction', 2 * factor
        d, r, modulus, factor, bits = d // 2, r // 2, modulus // 2, 2 * factor, bits - 1
    return 'root', 0, 1


def congruence_ok(bits, d, r, claim):
    m = 1 << bits
    if not (0 <= d < m and 0 <= r < m):
        return False
    if claim[0] == 'obstruction':
        _, g = claim
        return g > 0 and m % g == d % g == 0 and r % g != 0
    _, n, p = claim
    if p <= 0 or m % p or not 0 <= n < p or d*n % m != r:
        return False
    g = m // p
    return d == 0 if p == 1 else d % g == 0 and (d // g) % 2 == 1


def number_theory(bits, d, r):
    m = 1 << bits
    g = gcd(d, m)
    if r % g:
        return None
    p = m // g
    return (0, 1) if p == 1 else ((r // g * pow(d // g, -1, p)) % p, p)


def check_congruence(bits, d, r, enumerate_orbit=False):
    c = solve(bits, d, r)
    assert c is not None and congruence_ok(bits, d, r, c)
    independent = number_theory(bits, d, r)
    if independent is None:
        assert c[0] == 'obstruction'
    else:
        assert c == ('root', *independent)
    if enumerate_orbit:
        m = 1 << bits
        observed = [n for n in range(m) if d*n % m == r]
        predicted = [] if c[0] == 'obstruction' else list(range(c[1], m, c[2]))
        assert observed == predicted


def signed(n, bits):
    m = 1 << bits
    return n if n < m//2 else n-m


def ordered_ok(bits, wanted, start, step, bound, claim):
    m = 1 << bits
    x, d, b = signed(start, bits), signed(step, bits), signed(bound, bits)
    if claim == 'never':
        return d == 0 and (x < b) != wanted
    if not isinstance(claim, int) or claim < 0:
        return False
    end = x + claim*d
    return (-m//2 <= end < m//2 and (end < b) == wanted and
            (claim == 0 or ((end-d) < b) != wanted))


def solve_ordered(bits, wanted, start, step, bound):
    m = 1 << bits
    x, b = (start+m//2)%m, (bound+m//2)%m
    d = signed(step, bits)
    if (x < b) == wanted:
        return 0
    if not d:
        return 'never'
    if wanted and d < 0:
        candidate = (x-b)//(-d)+1
    elif not wanted and d > 0:
        q, r = divmod(b-x, d)
        candidate = q + bool(r)
    else:
        return None
    return candidate if ordered_ok(bits, wanted, start, step, bound, candidate) else None


def brute_ordered(bits, wanted, start, step, bound):
    """Stop at the first signed wrap, even if a later wrapped orbit hits."""
    x, d, b = signed(start, bits), signed(step, bits), signed(bound, bits)
    n, half = 0, 1 << (bits-1)
    while -half <= x < half:
        if (x < b) == wanted:
            return n
        if not d:
            return 'never'
        x, n = x+d, n+1
    return None


def discover_order(header, graph, total=True):
    if not total:
        return None
    pending, order = set(graph), []
    while pending:
        next_vertex = next((v for v in sorted(pending) if graph[v] and
                            set(graph[v]) <= {header, *order}), None)
        if next_vertex is None:
            return None
        pending.remove(next_vertex)
        order.append(next_vertex)
    return tuple(order)


def rank_ok(header, graph, order, total=True):
    if not total or set(order) != set(graph) or len(order) != len(graph):
        return False
    prior = {header}
    for vertex in order:
        if vertex in prior or not graph[vertex] or not set(graph[vertex]) <= prior:
            return False
        prior.add(vertex)
    return True


def dfs_progress(header, graph):
    """Reject any path that ends away from the header or revisits a vertex."""
    def visit(vertex, path):
        if vertex == header:
            return True
        if vertex in path or vertex not in graph or not graph[vertex]:
            return False
        return all(visit(dest, path | {vertex}) for dest in graph[vertex])
    return all(visit(v, set()) for v in graph)


def loop_fixture(start, stride, bound, with_call=False, with_exit=False):
    body = (Instruction(111, 'add', (reg(110), lit(stride))),)
    if with_call:
        body += (Instruction(112, 'call', (reg(110),)),)
    if with_exit:
        body += (Instruction(113, 'eq', (reg(110), lit(start))),)
    terminal = ('jump', (10, (reg(111),)))
    if with_exit:
        terminal = ('branch', reg(113), (90, (reg(110),)), (10, (reg(111),)))
    return Function(0, (
        Block(0, (), (), ('jump', (10, (lit(start),)))),
        Block(10, (100,), (Instruction(101, 'eq', (reg(100), lit(bound))),),
              ('branch', reg(101), (90, (reg(100),)), (20, (reg(100),)))),
        Block(20, (110,), body, terminal),
        Block(90, (120,), (), ('return', reg(120))),
    ))


def inspect_fixture(f):
    witness = discover(f, 10, 100)
    assert witness is not None and audit(f, witness)
    members, _, _ = region(f, 10)
    by_name = {b.name: b for b in f.blocks}
    header = by_name[10]
    assert header.terminal[0] == 'branch' and witness.initial[0] == 'i'
    condition = next(i for i in header.body if ('r', i.name) == header.terminal[1])
    assert condition.op == 'eq'
    left, right = (abstract(a, dict(witness.facts)) for a in condition.args)
    init, m = witness.initial[1], 1 << 64
    start = (left.at(init)-right.at(init)) % m
    step = (left.a-right.a)*witness.stride % m
    claim = solve(64, step, -start % m)
    assert congruence_ok(64, step, -start % m, claim)
    graph = {b.name: tuple(t for t, _ in targets(b.terminal)) for b in f.blocks
             if b.name in members and b.name != 10}
    total = all(i.op in {'add', 'sub', 'mul', 'eq', 'copy', 'neg'}
                for b in f.blocks if b.name in members for i in b.body)
    order = discover_order(10, graph, total)
    if order is not None:
        assert rank_ok(10, graph, order, total)
    return claim, order


def main():
    rng = Random(31)
    modular = 0
    for bits in range(8):
        for d, r in product(range(1 << bits), repeat=2):
            check_congruence(bits, d, r, True)
            modular += 1
    print('exhaustive congruences:', modular)
    m = 1 << 64
    for _ in range(2500):
        d, r = rng.randrange(m), rng.randrange(m)
        check_congruence(64, d, r)
    # Include every possible 2-adic valuation and both soluble and
    # insoluble equations, plus the full-period boundary.
    boundary = 0
    for v in range(65):
        d = (1 << v) % m
        for r in (0, 1, d, (-d) % m, m-1):
            check_congruence(64, d, r)
            boundary += 1
    print('64-bit congruences:', 2500+boundary)
    ordered = 0
    for start, step, bound, wanted in product(range(16), range(16), range(16), (False, True)):
        got = solve_ordered(4, wanted, start, step, bound)
        assert got == brute_ordered(4, wanted, start, step, bound)
        if got is not None:
            assert ordered_ok(4, wanted, start, step, bound, got)
            if isinstance(got, int):
                assert not ordered_ok(4, wanted, start, step, bound, got+1)
        ordered += 1
    print('exhaustive signed crossings:', ordered)
    for _ in range(1000):
        # Bounded excursions near signed endpoints and a random stride.
        start, step, bound = (rng.randrange(m) for _ in range(3))
        wanted = bool(rng.randrange(2))
        got = solve_ordered(64, wanted, start, step, bound)
        if got is not None:
            assert ordered_ok(64, wanted, start, step, bound, got)
    assert solve_ordered(64, False, 0, 1, (1 << 63)-1) == (1 << 63)-1
    assert solve_ordered(64, True, (1 << 63)-1, 1, 0) is None
    assert solve_ordered(64, True, 0, 1 << 63, 0) == 1
    print('64-bit signed cases:', 1003)
    options = [(), *((i,) for i in range(5)), *combinations(range(5), 2)]
    graph_cases = 0
    for edges in product(options, repeat=3):
        graph = dict(zip((1, 2, 3), edges))
        order = discover_order(0, graph)
        assert (order is not None) == dfs_progress(0, graph)
        if order is not None:
            assert rank_ok(0, graph, order)
            assert not rank_ok(0, graph, order[:-1])
            assert not rank_ok(0, graph, order, False)
        graph_cases += 1
    print('progress graphs:', graph_cases)
    cfg_cases = 0
    for initial, stride, n, call, bypass in product(range(-2, 3), (-3, -1, 1, 2),
                                                     range(6), (False, True), (False, True)):
        f = loop_fixture(initial, stride, initial+n*stride, call, bypass)
        c, order = inspect_fixture(f)
        assert c[0:2] == ('root', n)
        assert (order is not None) == (not call and not bypass)
        result, _, path = execute(f, {}, limit=64)
        assert result == ((initial if bypass and n else initial+n*stride) % m)
        if order is not None:
            assert path.count(10) == n+1
        cfg_cases += 1
    print('integrated CFG observations:', cfg_cases)
    # A nonzero exit has only three possible answers: 0, 1, or never.
    different_cases = 0
    for start, step in product(range(16), repeat=2):
        predicted = 0 if start else 1 if step else None
        observed = next((n for n in range(16) if (start+n*step) % 16), None)
        assert predicted == observed
        different_cases += 1
    print('false-equality orbits:', different_cases)
    # Equality of two derived affine forms becomes a congruence of
    # their difference. Observe the original two computations directly.
    derived_cases = 0
    for _ in range(1000):
        a,b,c,d,start,step = (rng.randrange(16) for _ in range(6))
        claim = solve(4, ((a-c)*step)%16, -((a-c)*start+b-d)%16)
        assert congruence_ok(4, ((a-c)*step)%16, -((a-c)*start+b-d)%16, claim)
        observed = next((n for n in range(16)
                         if (a*(start+n*step)+b)%16 == (c*(start+n*step)+d)%16), None)
        assert observed == (claim[1] if claim[0] == 'root' else None)
        derived_cases += 1
    print('derived equality orbits:', derived_cases)
    forged = [
        (4, 6, 10, ('root', 15, 16)),
        (4, 6, 10, ('root', 15, 8)),
        (4, 6, 10, ('root', 7, 0)),
        (4, 0, 0, ('root', 0, 2)),
        (4, 6, 5, ('obstruction', 0)),
        (4, 6, 10, ('obstruction', 2)),
        (4, 6, 5, ('obstruction', 3)),
        (4, 16, 0, ('root', 0, 1)),
    ]
    assert all(not congruence_ok(*case) for case in forged)
    assert not rank_ok(0, {1:(2,), 2:(0,)}, (1,2))
    assert not rank_ok(0, {1:(2,), 2:(0,)}, (2,1,1))
    assert not rank_ok(0, {1:(1,)}, (1,))
    assert not rank_ok(0, {1:(0,4)}, (1,))
    print('targeted forged witnesses:', len(forged)+4)
    print('TOTAL', modular+2500+boundary+ordered+1003+graph_cases+cfg_cases+different_cases+derived_cases+len(forged)+4)


if __name__ == '__main__':
    main()
