#!/usr/bin/env python3
"""Scalar evolution reference laws (not a Monad interpreter).

The sparse producer uses affine coefficient propagation. The independent
checker walks lexical definitions and argument slots, without the producer's
predecessor index. A concrete execution oracle checks every claimed local
against its activation's observed header value and initial recurrence.
"""
from dataclasses import dataclass, replace
from itertools import product
from random import Random

from optimize_cycle22 import Block, Function, Instruction, MASK, lit, reg, param, targets
from optimize_cycle29 import region


@dataclass(frozen=True)
class Form:
    a: int
    b: int

    def at(self, x, mask=MASK):
        return (self.a*x + self.b) & mask

    def compose(self, g, mask=MASK):
        return Form(self.a*g.a & mask, (self.a*g.b+self.b) & mask)


X = Form(1, 0)


def transfer(op, xs, mask=MASK):
    if any(x is None for x in xs):
        return None
    if op == 'copy' and len(xs) == 1:
        return xs[0]
    if op == 'neg' and len(xs) == 1:
        x, = xs
        return Form(-x.a & mask, -x.b & mask)
    if len(xs) != 2:
        return None
    x, y = xs
    if op == 'add':
        return Form((x.a+y.a) & mask, (x.b+y.b) & mask)
    if op == 'sub':
        return Form((x.a-y.a) & mask, (x.b-y.b) & mask)
    if op == 'mul' and (x.a*y.a & mask) == 0:
        return Form((x.a*y.b+x.b*y.a) & mask, x.b*y.b & mask)
    return None


def abstract(atom, facts):
    kind, value = atom
    if kind == 'i':
        return Form(0, value & MASK)
    return facts.get(value) if kind == 'r' else None


def unanimous(forms):
    if forms and forms[0] is not None and all(v == forms[0] for v in forms):
        return forms[0]
    return None


@dataclass(frozen=True)
class Witness:
    header: int
    pre: int
    seed: int
    initial: tuple
    stride: int
    facts: tuple


def discover(f, header, seed):
    shape = region(f, header)
    if shape is None:
        return None
    members, pre, initial = shape
    by_name = {b.name: b for b in f.blocks}
    if seed not in by_name[header].binders:
        return None
    index = {b.name: [] for b in f.blocks}
    for b in f.blocks:
        for dest, actuals in targets(b.terminal):
            index[dest].append((b.name, actuals))
    facts = {seed: X}
    bound = sum(len(b.binders)+len(b.body) for b in f.blocks)+1
    for _ in range(bound):
        before = len(facts)
        for b in f.blocks:
            if b.name not in members:
                continue
            if b.name != header and all(owner in members for owner, _ in index[b.name]):
                for slot, formal in enumerate(b.binders):
                    v = unanimous([abstract(args[slot], facts) for _, args in index[b.name]])
                    if v is not None:
                        facts.setdefault(formal, v)
            for ins in b.body:
                v = transfer(ins.op, tuple(abstract(a, facts) for a in ins.args))
                if v is not None:
                    facts.setdefault(ins.name, v)
        if len(facts) == before:
            break
    else:
        raise AssertionError('finite propagation bound exceeded')
    slot = by_name[header].binders.index(seed)
    step = unanimous([abstract(args[slot], facts)
                      for owner, args in index[header] if owner in members])
    if step is None or step.a != 1:
        return None
    return Witness(header, pre, seed, initial[slot], step.b, tuple(facts.items()))


def audit(f, w):
    """Pull claims through source syntax, not through discovery's index."""
    shape = region(f, w.header)
    if shape is None:
        return False
    members, pre, _ = shape
    blocks = {b.name: b for b in f.blocks}
    facts = dict(w.facts)
    header = blocks[w.header]
    domain = {n for b in f.blocks if b.name in members
              for n in (*b.binders, *(i.name for i in b.body if i.op in
                                     ('copy', 'neg', 'add', 'sub', 'mul')))}
    if (w.pre != pre or w.seed not in header.binders or facts.get(w.seed) != X
            or len(facts) != len(w.facts) or not facts.keys() <= domain
            or any(x in facts for x in header.binders if x != w.seed)
            or not 0 <= w.stride <= MASK
            or any(not (0 <= v.a <= MASK and 0 <= v.b <= MASK) for v in facts.values())):
        return False
    # Direct polynomial coefficients are independent of transfer().
    for b in f.blocks:
        if b.name in members:
            for ins in b.body:
                if ins.name not in facts:
                    continue
                args = [abstract(a, facts) for a in ins.args]
                if any(a is None for a in args):
                    return False
                if ins.op == 'copy' and len(args) == 1:
                    coeff = (args[0].b, args[0].a, 0)
                elif ins.op == 'neg' and len(args) == 1:
                    coeff = (-args[0].b, -args[0].a, 0)
                elif ins.op in ('add', 'sub', 'mul') and len(args) == 2:
                    x, y = args
                    p, q = (x.b, x.a), (y.b, y.a)
                    if ins.op == 'mul':
                        coeff = tuple(sum(p[i]*q[j] for i in range(2) for j in range(2)
                                          if i+j == k) for k in range(3))
                    else:
                        sign = 1 if ins.op == 'add' else -1
                        coeff = (p[0]+sign*q[0], p[1]+sign*q[1], 0)
                else:
                    return False
                b0, a0, q0 = (c & MASK for c in coeff)
                if q0 or facts[ins.name] != Form(a0, b0):
                    return False
        for dest, actuals in targets(b.terminal):
            if dest not in members:
                continue
            formals = blocks[dest].binders
            if len(formals) != len(actuals):
                return False
            for formal, actual in zip(formals, actuals):
                if dest == w.header:
                    if formal != w.seed:
                        continue
                    if b.name in members:
                        if abstract(actual, facts) != Form(1, w.stride):
                            return False
                    elif b.name != w.pre or actual != w.initial:
                        return False
                elif b.name not in members or (formal in facts and
                                                abstract(actual, facts) != facts[formal]):
                    return False
    return True


def observe(f, w, params, steps=100):
    """Concrete trace oracle. A bounded prefix is not a termination proof."""
    members, _, _ = region(f, w.header)
    blocks = {b.name: b for b in f.blocks}
    facts = dict(w.facts)
    b, actuals = blocks[f.entry], ()
    initial = x = None
    iteration = -1
    calls = 0
    checked = 0
    for _ in range(steps):
        env = dict(zip(b.binders, actuals, strict=True))

        def read(a):
            kind, n = a
            return (env[n] if kind == 'r' else params[n] if kind == 'p' else n) & MASK

        if b.name == w.header:
            x = env[w.seed]
            iteration += 1
            if iteration == 0:
                assert x == initial
            assert x == (initial + iteration*w.stride) & MASK
        if b.name in members:
            for n, v in env.items():
                if n in facts:
                    assert v == facts[n].at(x)
                    assert v == (facts[n].at(initial) + iteration*facts[n].a*w.stride) & MASK
                    checked += 1
        for ins in b.body:
            args = tuple(map(read, ins.args))
            match ins.op:
                case 'copy': v = args[0]
                case 'neg': v = -args[0]
                case 'add': v = args[0]+args[1]
                case 'sub': v = args[0]-args[1]
                case 'mul': v = args[0]*args[1]
                case 'eq': v = int(args[0] == args[1])
                case 'call':
                    calls += 1
                    v = sum(args)+calls
                case _: raise AssertionError(ins.op)
            env[ins.name] = v & MASK
            if b.name in members and ins.name in facts:
                assert env[ins.name] == facts[ins.name].at(x)
                assert env[ins.name] == (facts[ins.name].at(initial) +
                                          iteration*facts[ins.name].a*w.stride) & MASK
                checked += 1
        if b.name == w.pre:
            initial = read(w.initial)
            iteration = -1
        t = b.terminal
        if t[0] in ('return', 'trap'):
            break
        dest, args = t[1] if t[0] == 'jump' else t[2 if read(t[1]) else 3]
        b, actuals = blocks[dest], tuple(map(read, args))
    assert checked > 0
    return checked


def fixture(a=3, b=7, d=1, right=None, nonlinear=False, global_step=False):
    """Two latches, lexical transport, a derived value, and observable calls."""
    right = d if right is None else right
    return Function(0, (
        Block(0, (), (), ('jump', (10, (param(0), param(2))))),
        Block(10, (100, 101), (
            Instruction(102, 'mul', (reg(100), reg(100) if nonlinear else lit(a))),
            Instruction(103, 'add', (reg(102), lit(b))),
            Instruction(104, 'call', (reg(103),)),
            Instruction(105, 'eq', (reg(100), lit(0))),
        ), ('branch', reg(105), (90, (reg(103),)), (20, (reg(100), reg(101))))),
        Block(20, (110, 111), (), ('branch', param(1),
                                   (30, (reg(110), reg(111))), (40, (reg(110), reg(111))))),
        Block(30, (120, 122), (
            Instruction(121, 'add', (reg(120), param(2) if global_step else lit(d))),
        ), ('jump', (10, (reg(121), reg(122))))),
        Block(40, (130, 132), (
            Instruction(131, 'add', (reg(130), lit(right))),
        ), ('jump', (10, (reg(131), reg(132))))),
        Block(90, (140,), (), ('return', reg(140))),
    ))


def algebra_cases():
    count = 0
    # Exhaustively test the modular ring of four bits, including products
    # of nonconstant forms with zero-divisor leading coefficients.
    mask = 15
    forms = [Form(a, b) for a, b in product(range(16), repeat=2)]
    for f, g in product(forms, repeat=2):
        for op, fn in [('add', lambda x,y:x+y), ('sub', lambda x,y:x-y),
                       ('mul', lambda x,y:x*y)]:
            h = transfer(op, (f, g), mask)
            if h is not None:
                assert all(h.at(x, mask) == fn(f.at(x,mask),g.at(x,mask)) & mask
                           for x in range(16))
        h = f.compose(g, mask)
        assert all(h.at(x, mask) == f.at(g.at(x, mask), mask) for x in range(16))
        count += 1
    return count


def word_cases(rng):
    for _ in range(2000):
        a, b, d, n, x = (rng.getrandbits(64) for _ in range(5))
        f = Form(a, b)
        value = (x+n*d) & MASK
        assert f.at(value) == (f.at(x)+n*(a*d & MASK)) & MASK
        assert (x+(n+1)*d) & MASK == (value+d) & MASK
    return 2000


def graph_cases(rng):
    checks = 0
    for _ in range(500):
        a, b, d = (rng.choice([0, 1, -1, 3, -7, 1<<62, rng.randrange(-99, 100)])
                   for _ in range(3))
        f = fixture(a, b, d)
        # Reverse the lexical block storage order to exercise repeated sweeps.
        if rng.randrange(2):
            f = replace(f, blocks=tuple(reversed(f.blocks)))
        w = discover(f, 10, 100)
        assert w and audit(f, w) and w.stride == d & MASK
        assert dict(w.facts)[103] == Form(a & MASK, b & MASK)
        invariant = discover(f, 10, 101)
        assert invariant and invariant.stride == 0 and audit(f, invariant)
        for arm in (0, 1):
            params = {0: rng.choice([1, 2, MASK, MASK-1, rng.getrandbits(64)]),
                      1: arm, 2: rng.getrandbits(64)}
            observe(f, w, params)
            observe(f, invariant, params)
            checks += 2
        assert discover(fixture(a,b,d,right=d+1),10,100) is None
        assert discover(fixture(a,b,d,global_step=True),10,100) is None
        checks += 2
    return checks


def mutations():
    f = fixture(d=3)
    w = discover(f, 10, 100)
    assert w and audit(f,w)
    rows = dict(w.facts)
    cases = [replace(w, stride=4), replace(w, initial=lit(0)), replace(w, pre=20),
             replace(w, seed=101), replace(w, facts=w.facts+((999, X),)),
             replace(w, facts=w.facts+((100, X),)),
             replace(w, facts=w.facts+((101, X),)),
             replace(w, facts=w.facts+((104, X),)),
             replace(w, facts=tuple((n,v) for n,v in w.facts if n != 121)),
             replace(w, facts=tuple((n,Form(2,0) if n==100 else v) for n,v in w.facts)),
             replace(w, facts=tuple((n,Form(1<<64,0) if n==102 else v) for n,v in w.facts))]
    assert all(not audit(f, bad) for bad in cases)
    assert not audit(fixture(d=3,right=4), w)
    # An omitted leaf is allowed, but never an omitted dependency.
    assert audit(f, replace(w, facts=tuple((n,v) for n,v in w.facts if n != 103)))
    nonlin = discover(fixture(nonlinear=True),10,100)
    assert nonlin and 102 not in dict(nonlin.facts)
    assert rows[103] == Form(3,7)
    return len(cases)+4


def main():
    rng = Random(30)
    results = {'exhaustive affine form pairs (4-bit ring)': algebra_cases(),
               'random 64-bit recurrence identities': word_cases(rng),
               'CFG observations and unsupported recurrences': graph_cases(rng),
               'adversarial and sparse-certificate cases': mutations()}
    for name,count in results.items():
        print(f'PASS  {name}: {count:,}')
    print(f'PASS  cycle 30 reference cases: {sum(results.values()):,}')


if __name__ == '__main__':
    main()
