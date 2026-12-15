#!/usr/bin/env python3
"""Cycle 27: executable graph-theory reference, not a Monad source runner.

The producer uses descending dominator sets, predecessor closure and
zero-indegree peeling. The principal oracle enumerates simple entry paths
and separately checks residual cycles with DFS. The certificate checker
uses vertex deletion and forward reachability, as in the Monad design.
These three views deliberately do not share fixed-point scheduling.
"""
from dataclasses import dataclass
from itertools import combinations, product
from random import Random


@dataclass(frozen=True)
class Graph:
    entry: int
    edges: dict[int, tuple[int, ...]]

    @property
    def vertices(self):
        return set(self.edges)

    def incoming(self, target):
        return {p for p, succ in self.edges.items() if target in succ}


@dataclass
class Certificate:
    dom: dict[int, set[int]]
    idom: dict[int, int]
    loops: dict[int, tuple[set[int], set[int]]]
    prefix: list[int]
    residual: set[int]


def reachable(graph, start, forbidden=frozenset()):
    """Synchronous source scan: finite path semantics, not producer worklist."""
    seen = {start} - forbidden
    for _ in graph.vertices:
        after = seen | ({w for v in seen for w in graph.edges[v]} - forbidden)
        if seen == after:
            return seen
        seen = after
    return seen


def admitted(graph):
    return (graph.entry in graph.vertices
            and all(set(ws) <= graph.vertices for ws in graph.edges.values())
            and reachable(graph, graph.entry) == graph.vertices)


def produce(graph):
    assert admitted(graph)
    universe = graph.vertices
    dom = {v: ({v} if v == graph.entry else set(universe)) for v in universe}
    for _ in range(len(universe)**2 + 1):
        next_dom = {v: ({v} if v == graph.entry else
                       {v} | set.intersection(set(universe),
                                              *(dom[p] for p in graph.incoming(v))))
                    for v in universe}
        if next_dom == dom:
            break
        assert all(next_dom[v] <= dom[v] for v in universe)
        dom = next_dom
    else:
        raise AssertionError("descending height exhausted")
    idom = {}
    for v in universe - {graph.entry}:
        strict = dom[v] - {v}
        candidates = [p for p in strict if strict <= dom[p]]
        assert len(candidates) == 1
        idom[v] = candidates[0]
    loops = {}
    for h in universe:
        latches = {p for p in graph.incoming(h) if h in dom[p]}
        if not latches:
            continue
        seen = latches | {h}
        pending = list(latches - {h})
        while pending:
            fresh = graph.incoming(pending.pop()) - seen
            seen |= fresh
            pending.extend(fresh)
        loops[h] = latches, seen
    residual = set(universe)
    prefix = []
    while residual:
        roots = [v for v in residual
                 if not any(v not in dom[p] for p in graph.incoming(v) & residual)]
        if not roots:
            break
        v = min(roots)
        prefix.append(v)
        residual.remove(v)
    return Certificate(dom, idom, loops, prefix, residual)


def audit(graph, cert):
    if not admitted(graph) or set(cert.dom) != graph.vertices:
        return False
    if any(not ds <= graph.vertices for ds in cert.dom.values()):
        return False
    for d in graph.vertices:
        avoiding = reachable(graph, graph.entry, {d})
        if any((d in cert.dom[v]) == (v in avoiding) for v in graph.vertices):
            return False
    if set(cert.idom) != graph.vertices - {graph.entry}:
        return False
    for v, p in cert.idom.items():
        strict = cert.dom[v] - {v}
        if p not in strict or not strict <= cert.dom[p]:
            return False
    expected_headers = set()
    for h in graph.vertices:
        latches = {p for p, ws in graph.edges.items() if h in ws and h in cert.dom[p]}
        if latches:
            expected_headers.add(h)
            members = {h} | {v for v in graph.vertices
                             if reachable(graph, v, {h}) & latches}
            if cert.loops.get(h) != (latches, members):
                return False
            if any(h not in cert.dom[v] for v in members):
                return False
    if set(cert.loops) != expected_headers:
        return False
    for h, (_, a) in cert.loops.items():
        for k, (_, b) in cert.loops.items():
            if h != k and a & b and not (a < b or b < a):
                return False
    remaining = graph.vertices.copy()

    def has_input(v):
        return any(v in graph.edges[p] and v not in cert.dom[p] for p in remaining)

    for v in cert.prefix:
        if v not in remaining or has_input(v):
            return False
        remaining.remove(v)
    return remaining == cert.residual and all(has_input(v) for v in remaining)


def simple_paths(graph, start, finish, forbidden=frozenset()):
    if start in forbidden or finish in forbidden:
        return
    def walk(path):
        if path[-1] == finish:
            yield set(path)
        else:
            for w in set(graph.edges[path[-1]]) - set(path) - forbidden:
                yield from walk(path + [w])
    yield from walk([start])


def exact_path_dominators(graph):
    return {v: set.intersection(*simple_paths(graph, graph.entry, v))
            for v in graph.vertices}


def residual_has_cycle(graph, dom):
    gray, black = set(), set()
    def visit(v):
        if v in gray:
            return True
        if v in black:
            return False
        gray.add(v)
        for w in graph.edges[v]:
            if w not in dom[v] and visit(w):
                return True
        gray.remove(v)
        black.add(v)
        return False
    return any(visit(v) for v in graph.vertices if v not in black)


def frontier(graph, dom, x):
    return {y for p, ws in graph.edges.items() if x in dom[p]
            for y in ws if x == y or x not in dom[y]}


def preheader(graph, h, body):
    entries = [(p, w) for p, ws in graph.edges.items() if p not in body
               for w in ws if w in body]
    if h != graph.entry and len(entries) == 1:
        p, w = entries[0]
        if w == h and len(graph.edges[p]) == 1:
            return p
    return None


def check_graph(graph):
    cert = produce(graph)
    assert audit(graph, cert), (graph, cert)
    oracle = exact_path_dominators(graph)
    assert cert.dom == oracle
    assert bool(cert.residual) == residual_has_cycle(graph, oracle)
    for h, (latches, body) in cert.loops.items():
        expected = {h} | {v for v in graph.vertices
                          if any(next(simple_paths(graph, v, latch, {h}), None)
                                 is not None for latch in latches)}
        assert body == expected
    for v, p in cert.idom.items():
        assert oracle[p] == oracle[v] - {v}
    return cert


def exhaustive():
    count = 0
    # Exhaust all simple directed graphs of size 1 through 4 whose
    # outdegree is at most two, then retain reachable graphs. Parallel
    # occurrences are exercised separately by randomized/targeted cases.
    for n in range(1, 5):
        labels = (3, 11, 80, 107)[:n]
        rows = [row for k in range(min(n, 2) + 1)
                for row in combinations(labels, k)]
        for selection in product(rows, repeat=n):
            graph = Graph(labels[0], dict(zip(labels, selection)))
            if admitted(graph):
                check_graph(graph)
                count += 1
    return count


def randomized():
    rng = Random(2701)
    for _ in range(1500):
        n = rng.randrange(1, 11)
        labels = rng.sample(range(1, 20000), n)
        edges = {}
        # Guarantee reachability independently of nominal label order;
        # random second arcs include repeated destinations and self-loops.
        for i, v in enumerate(labels):
            row = [labels[i+1]] if i+1 < n else []
            if rng.randrange(4) != 0:
                row.append(rng.choice(labels))
            rng.shuffle(row)
            edges[v] = tuple(row)
        pairs = list(edges.items())
        rng.shuffle(pairs)
        graph = Graph(labels[0], dict(pairs))
        check_graph(graph)
    return 1500


def adversarial():
    from copy import deepcopy
    nested = Graph(0, {40:(10,50), 0:(10,), 30:(20,40), 50:(), 10:(20,), 20:(30,)})
    c = check_graph(nested)
    assert c.loops == {10:({40},{10,20,30,40}), 20:({30},{20,30})}
    assert frontier(nested, c.dom, 20) == {10,20}
    assert preheader(nested, 10, c.loops[10][1]) == 0
    assert preheader(nested, 20, c.loops[20][1]) == 10
    irr = Graph(0, {0:(10,20),10:(20,),20:(10,30),30:()})
    ic = check_graph(irr)
    assert not ic.loops and ic.residual == {10,20,30}
    parallel = Graph(0, {0:(10,10),10:(10,20),20:()})
    pc = check_graph(parallel)
    assert preheader(parallel, 10, pc.loops[10][1]) is None
    multi = Graph(0, {0:(10,),10:(20,30),20:(10,),30:(10,)})
    mc = check_graph(multi)
    assert mc.loops == {10:({20,30},{10,20,30})}
    assert not admitted(Graph(0, {0:(),1:(1,)}))
    assert not admitted(Graph(0, {0:(7,)}))
    assert not admitted(Graph(5, {}))
    # Wrong and missing dominance facts, parent, latch/body and order.
    mutations = [lambda x: x.dom[30].remove(20),
                 lambda x: x.dom[10].add(30),
                 lambda x: x.idom.__setitem__(30,10),
                 lambda x: x.loops.pop(20),
                 lambda x: x.loops[20][0].add(40),
                 lambda x: x.loops[20][1].add(40),
                 lambda x: x.prefix.insert(0, x.prefix[0]),
                 lambda x: x.residual.add(0)]
    for mutate in mutations:
        forged = deepcopy(c)
        mutate(forged)
        assert not audit(nested, forged)
    assert not audit(irr, Certificate(ic.dom, ic.idom, {}, [0,10,20,30], set()))
    assert not audit(irr, c)
    return 4, 3, len(mutations)+2


if __name__ == '__main__':
    a, b = exhaustive(), randomized()
    fixtures, malformed, forged = adversarial()
    print(f'PASS exhaustive reachable graphs: {a}')
    print(f'PASS seeded randomized graphs: {b}')
    print(f'PASS targeted graph fixtures: {fixtures}')
    print(f'PASS malformed graph rejections: {malformed}')
    print(f'PASS forged certificate rejections: {forged}')
    print(f'PASS total cases: {a+b+fixtures+malformed+forged}')
