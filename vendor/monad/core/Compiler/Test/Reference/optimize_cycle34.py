#!/usr/bin/env python3
"""Independent executable model of Cycle 34's strict functional fragment.

This model is not a Monad interpreter, and cannot establish native parsing,
type checking, kernel replay, or ELF correctness.  It compares a backward
slice with an independently checked restriction and concrete evaluation of
both programs.  All words here have the same representation (signed 64).
"""
from dataclasses import dataclass, replace
from itertools import product
from random import Random

MASK = (1 << 64) - 1
TOTAL = {"copy", "add", "mul", "sub"}
ARITY = {"copy": 1, "add": 2, "mul": 2, "sub": 2, "quot": 2, "observe": 1}


def P(i): return ("p", i)
def L(i): return ("l", i)
def C(i): return ("c", i & MASK)


@dataclass(frozen=True)
class Instruction:
    name: int
    op: str
    args: tuple


@dataclass(frozen=True)
class Code:
    label: int
    captures: tuple
    arguments: tuple
    body: tuple
    returned: tuple


@dataclass(frozen=True)
class Construct:
    owner: int
    code: int
    actuals: tuple


@dataclass(frozen=True)
class Invoke:
    result: int
    owner: int
    actuals: tuple


@dataclass(frozen=True)
class Program:
    codes: tuple
    steps: tuple
    returned: tuple


def valid_atom(a, params, locals_):
    kind, i = a
    return kind == "c" or (kind == "p" and i in params) or (kind == "l" and i in locals_)


def valid_instruction(i, params, locals_):
    return (i.name not in locals_ and ARITY.get(i.op) == len(i.args)
            and all(valid_atom(a, params, locals_) for a in i.args))


def admitted(p):
    codes = {c.label: c for c in p.codes}
    if len(codes) != len(p.codes):
        return False
    for c in p.codes:
        params = c.captures + c.arguments
        locals_ = set()
        if len(set(params)) != len(params):
            return False
        for i in c.body:
            if not valid_instruction(i, params, locals_):
                return False
            locals_.add(i.name)
        if not valid_atom(c.returned, params, locals_):
            return False
    bound, locals_ = {}, set()
    for step in p.steps:
        if isinstance(step, Instruction):
            if not valid_instruction(step, (), locals_):
                return False
            locals_.add(step.name)
        elif isinstance(step, Construct):
            if step.owner in bound or step.code not in codes:
                return False
            if len(step.actuals) != len(codes[step.code].captures):
                return False
            if not all(valid_atom(a, (), locals_) for a in step.actuals):
                return False
            bound[step.owner] = step.code
        elif isinstance(step, Invoke):
            if step.owner not in bound or step.result in locals_:
                return False
            if len(step.actuals) != len(codes[bound[step.owner]].arguments):
                return False
            if not all(valid_atom(a, (), locals_) for a in step.actuals):
                return False
            locals_.add(step.result)
        else:
            return False
    return valid_atom(p.returned, (), locals_)


def exact_project(mask, xs):
    if len(mask) != len(xs):
        raise ValueError("arity")
    return tuple(x for keep, x in zip(mask, xs) if keep)


def slice_code(c):
    demand = {c.returned}
    body = []
    for i in reversed(c.body):
        if i.op not in TOTAL or L(i.name) in demand:
            body.append(i)
            demand.update(i.args)
    cm = tuple(P(i) in demand for i in c.captures)
    am = tuple(P(i) in demand for i in c.arguments)
    return replace(c, captures=exact_project(cm, c.captures),
                   arguments=exact_project(am, c.arguments), body=tuple(reversed(body))), cm, am


def propose(p):
    if not admitted(p):
        raise ValueError("original admission")
    plans = {c.label: slice_code(c) for c in p.codes}
    bound, steps = {}, []
    for s in p.steps:
        if isinstance(s, Construct):
            bound[s.owner] = s.code
            s = replace(s, actuals=exact_project(plans[s.code][1], s.actuals))
        elif isinstance(s, Invoke):
            s = replace(s, actuals=exact_project(plans[bound[s.owner]][2], s.actuals))
        steps.append(s)
    return Program(tuple(plans[c.label][0] for c in p.codes), tuple(steps), p.returned)


def subsequence_indices(xs, ys):
    """Independent index selection; source formal/binder identities are unique."""
    cursor, positions = 0, []
    for y in ys:
        try:
            index = xs.index(y, cursor)
        except ValueError:
            return None
        positions.append(index)
        cursor = index + 1
    return positions


def audit(a, b):
    if not admitted(a) or not admitted(b) or a.returned != b.returned:
        return False
    if len(a.codes) != len(b.codes) or len(a.steps) != len(b.steps):
        return False
    plans = {}
    for x, y in zip(a.codes, b.codes):
        if x.label != y.label or x.returned != y.returned:
            return False
        cs = subsequence_indices(x.captures, y.captures)
        args = subsequence_indices(x.arguments, y.arguments)
        body = subsequence_indices(x.body, y.body)
        if cs is None or args is None or body is None:
            return False
        if any(i.op not in TOTAL for n, i in enumerate(x.body) if n not in body):
            return False
        plans[x.label] = cs, args
    bound = {}
    for x, y in zip(a.steps, b.steps):
        if type(x) is not type(y):
            return False
        if isinstance(x, Construct):
            if (x.owner, x.code) != (y.owner, y.code):
                return False
            bound[x.owner] = x.code
            if tuple(x.actuals[i] for i in plans[x.code][0]) != y.actuals:
                return False
        elif isinstance(x, Invoke):
            if (x.owner, x.result) != (y.owner, y.result):
                return False
            if tuple(x.actuals[i] for i in plans[bound[x.owner]][1]) != y.actuals:
                return False
        elif x != y:
            return False
    return True


class Trap(Exception):
    pass


def execute(p):
    """Concrete strict semantics; observe returns a trace-dependent word."""
    assert admitted(p)
    events = []
    codes = {c.label: c for c in p.codes}
    bound, main = {}, {}

    def atom(a, params, locals_):
        kind, i = a
        return i if kind == "c" else (params if kind == "p" else locals_)[i]

    def signed(x):
        return x if x < (1 << 63) else x - (1 << 64)

    def evaluate(i, params, locals_):
        xs = [atom(a, params, locals_) for a in i.args]
        if i.op == "observe":
            events.append(("observe", xs[0]))
            v = xs[0] + len(events)
        elif i.op == "copy":
            v = xs[0]
        elif i.op == "add":
            v = xs[0] + xs[1]
        elif i.op == "sub":
            v = xs[0] - xs[1]
        elif i.op == "mul":
            v = xs[0] * xs[1]
        elif i.op == "quot":
            x, y = map(signed, xs)
            if y == 0 or (x == -(1 << 63) and y == -1):
                raise Trap("quotient")
            v = (abs(x) // abs(y)) * (-1 if (x < 0) != (y < 0) else 1)
        else:
            raise AssertionError(i.op)
        locals_[i.name] = v & MASK

    try:
        for s in p.steps:
            if isinstance(s, Construct):
                bound[s.owner] = (codes[s.code], tuple(atom(a, {}, main) for a in s.actuals))
            elif isinstance(s, Invoke):
                c, captures = bound[s.owner]
                values = captures + tuple(atom(a, {}, main) for a in s.actuals)
                params = dict(zip(c.captures + c.arguments, values))
                local = {}
                for i in c.body:
                    evaluate(i, params, local)
                main[s.result] = atom(c.returned, params, local)
            else:
                evaluate(s, {}, main)
        return ("return", atom(p.returned, {}, main), tuple(events))
    except Trap as err:
        return ("trap", str(err), tuple(events))


def example(a, b, c, d, trap=False):
    code = Code(40, (10, 11), (12, 13), (
        Instruction(10, "add", (P(11), P(13))),
        Instruction(21, "mul", (L(10), P(13))),
        Instruction(22, "observe", (P(12),)),
        Instruction(23, "add", (P(10), C(1))),
    ) + ((Instruction(24, "quot", (P(13), C(0))),) if trap else ()), L(23))
    return Program((code,), (
        Instruction(1, "observe", (C(b),)),
        Construct(70, 40, (C(a), L(1))),
        Invoke(2, 70, (C(c), C(d))),
        Invoke(3, 70, (C(d), L(1))),
        Instruction(4, "add", (L(2), L(3))),
    ), L(4))


def assert_observation(p):
    q = propose(p)
    assert audit(p, q)
    assert audit(p, p)
    assert execute(p) == execute(q)
    assert propose(q) == q
    return q


def random_program(rng):
    codes = []
    for label in (40, 41):
        params = tuple(range(rng.randrange(0, 8)))
        split = rng.randrange(len(params) + 1)
        available = [P(i) for i in params] + [C(0), C(1), C(rng.getrandbits(64))]
        body = []
        for name in range(rng.randrange(0, 15)):
            op = rng.choice(tuple(ARITY))
            body.append(Instruction(name, op, tuple(rng.choice(available) for _ in range(ARITY[op]))))
            available.append(L(name))
        codes.append(Code(label, params[:split], params[split:], tuple(body), rng.choice(available)))
    main = [Instruction(0, "observe", (C(rng.getrandbits(64)),))]
    available = [L(0), C(0), C(1), C(rng.getrandbits(64))]
    for owner, c in enumerate(codes):
        main.append(Construct(owner, c.label, tuple(rng.choice(available) for _ in c.captures)))
    for name in range(1, 6):
        owner = rng.randrange(2)
        main.append(Invoke(name, owner, tuple(rng.choice(available) for _ in codes[owner].arguments)))
        available.append(L(name))
    return Program(tuple(codes), tuple(main), rng.choice(available))


def main():
    counts = {}
    count = 0
    for n in range(9):
        xs = tuple(range(n))
        for mask in product((False, True), repeat=n):
            assert exact_project(mask, xs) == tuple(i for i in xs if mask[i])
            for malformed in (xs + (n,), xs[:-1]) if n else (xs + (n,),):
                try:
                    exact_project(mask, malformed)
                except ValueError:
                    pass
                else:
                    raise AssertionError("accepted wrong arity")
            count += 1
    counts["exact positional projections"] = count
    count = 0
    for a, b, c, d in product((0, 1, 7, MASK, 1 << 63), repeat=4):
        for trap in (False, True):
            p = example(a, b, c, d, trap)
            q = assert_observation(p)
            assert q.codes[0].captures == (10,)
            assert q.codes[0].arguments == ((12, 13) if trap else (12,))
            assert q.steps[0] == p.steps[0]
            count += 1
    counts["strict trace and trap observations"] = count
    rng = Random(340034)
    for _ in range(2000):
        assert_observation(random_program(rng))
    counts["randomized multi-code observations"] = 2000
    p = example(5, 99, 7, 8)
    q = propose(p)
    code = q.codes[0]
    candidates = [
        replace(q, steps=q.steps[1:]),
        replace(q, steps=(q.steps[0], replace(q.steps[1], actuals=(C(6),))) + q.steps[2:]),
        replace(q, steps=q.steps[:2] + (replace(q.steps[2], actuals=(C(8),)),) + q.steps[3:]),
        replace(q, codes=(replace(code, body=code.body[1:]),)),
        replace(q, codes=(replace(code, body=tuple(reversed(code.body))),)),
        replace(q, codes=(replace(code, returned=C(6)),)),
        replace(q, codes=(replace(code, body=(replace(code.body[0], args=(C(0),)),) + code.body[1:]),)),
    ]
    for bad in candidates:
        assert admitted(bad)
        assert not audit(p, bad)
    bad_source = replace(p, steps=(p.steps[0], replace(p.steps[1], actuals=(C(5), L(999)))) + p.steps[2:])
    assert not admitted(bad_source) and not audit(bad_source, q)
    try:
        propose(bad_source)
    except ValueError:
        pass
    else:
        raise AssertionError("laundered invalid original")
    counts["forged candidates and original admission"] = len(candidates) + 1
    for label, n in counts.items():
        print(f"PASS {label}: {n:,}")
    print(f"PASS Cycle 34 reference cases: {sum(counts.values()):,}")


if __name__ == "__main__":
    main()
