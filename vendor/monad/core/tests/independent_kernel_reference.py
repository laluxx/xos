"""Cycle 22: independently implemented CLOSED dependent proof-artifact reviewer.

This is a *second Python reference model*, NOT a trusted native kernel.
It deliberately does not import the Cycle 20 checker, Cycle 21 artifact parser,
any elaborator, or their term dataclasses. Distinct implementation strategies:
 - immutable tagged tuples, independently decoded from canonical UTF-8 bytes;
 - capture-avoiding explicit syntactic substitution and weak-head reduction;
 - full syntactic normal forms for conversion, rather than closure-based NbE;
 - independent bidirectional-ish synthesis and type validation.

Calculus: predicative noncumulative integer U, Pi/Sigma, intensional Id/J,
unit, let, annotations. No eta, equality reflection, axiom K or recursion.
UNKNOWN means resource exhaustion; REJECTED is a profile-specific failure.
No outcome constitutes theorem admission or native kernel certification.
"""
from __future__ import annotations

import hashlib
import json
from dataclasses import dataclass
from typing import Any

PROFILE = 'monad.closed-judgment/1'
ARITY = {'var':1, 'sort':1, 'pi':2, 'lam':2, 'app':2, 'sigma':2,
         'pair':3, 'fst':1, 'snd':1, 'unit':0, 'star':0,
         'id':3, 'refl':2, 'j':6, 'let':3, 'ann':2}
WIRE_LIMIT = 65536
NODE_LIMIT = 512
DEPTH_LIMIT = 48
LEVEL_LIMIT = 32

class BadJudgment(ValueError):
    pass

class Indeterminate(Exception):
    pass

class Work:
    def __init__(self, units: int):
        if type(units) is not int or units < 1:
            raise ValueError('work budget must be a positive integer')
        self.left = units

    def step(self):
        self.left -= 1
        if self.left < 0:
            raise Indeterminate('independent checker exceeded its work budget')

@dataclass(frozen=True)
class Review:
    status: str
    reason: str
    digest: str | None = None

@dataclass(frozen=True)
class Candidate:
    term: tuple
    goal: tuple
    digest: str


def _object(pairs):
    obj = {}
    for name, value in pairs:
        if name in obj:
            raise BadJudgment('repeated object member')
        obj[name] = value
    return obj


def _bad_constant(value):
    raise BadJudgment('non-finite/unsupported JSON constant')


def _parse_expr(src: Any, depth: int, quota: list[int], scope: int) -> tuple:
    if depth > DEPTH_LIMIT:
        raise BadJudgment('nesting depth over wire limit')
    quota[0] -= 1
    if quota[0] < 0:
        raise BadJudgment('node count over wire limit')
    if type(src) is not list or not src or type(src[0]) is not str:
        raise BadJudgment('term is not a tagged array')
    tag = src[0]
    if tag not in ARITY or len(src) != ARITY[tag] + 1:
        raise BadJudgment('unsupported constructor or arity')
    if tag in ('var', 'sort'):
        x = src[1]
        if type(x) is not int or x < 0:
            raise BadJudgment('invalid natural index / level')
        if tag == 'var' and x >= scope:
            raise BadJudgment('variable escapes binder scope')
        if tag == 'sort' and x > LEVEL_LIMIT:
            raise BadJudgment('universe outside wire profile')
        return (tag, x)
    fields = []
    for i, child in enumerate(src[1:]):
        extra = (2 if tag == 'j' and i == 2 else
                 1 if (tag in ('pi', 'sigma', 'lam') and i == 1)
                 or (tag == 'let' and i == 2) else 0)
        fields.append(_parse_expr(child, depth + 1, quota, scope + extra))
    return (tag, *fields)


def decode(blob: bytes) -> Candidate:
    if type(blob) is not bytes or not (0 < len(blob) <= WIRE_LIMIT):
        raise BadJudgment('invalid byte extent')
    try:
        root = json.loads(blob.decode('utf-8', errors='strict'),
                          object_pairs_hook=_object, parse_constant=_bad_constant)
        if type(root) is not dict or set(root) != {'context','format','term','type'}:
            raise BadJudgment('unexpected envelope fields')
        if type(root['format']) is not str or root['format'] != PROFILE:
            raise BadJudgment('unknown protocol version')
        if type(root['context']) is not list or root['context'] != []:
            raise BadJudgment('not a closed theorem candidate')
        recoded = json.dumps(root, sort_keys=True, separators=(',', ':'),
                             ensure_ascii=True, allow_nan=False).encode('utf-8')
        if recoded != blob:
            raise BadJudgment('noncanonical bytes')
        quota = [NODE_LIMIT]
        term = _parse_expr(root['term'], 0, quota, 0)
        goal = _parse_expr(root['type'], 0, quota, 0)
        return Candidate(term, goal, hashlib.sha256(blob).hexdigest())
    except (UnicodeError, json.JSONDecodeError, RecursionError, OverflowError, TypeError) as ex:
        raise BadJudgment('malformed canonical artifact') from ex


def _map(term: tuple, depth: int, variable, work: Work) -> tuple:
    work.step()
    op = term[0]
    if op == 'var':
        return variable(term[1], depth)
    if op in ('sort', 'unit', 'star'):
        return term
    result = [op]
    for i, child in enumerate(term[1:]):
        extra = 2 if op == 'j' and i == 2 else (
            1 if (op in ('pi', 'sigma', 'lam') and i == 1)
            or (op == 'let' and i == 2) else 0)
        result.append(_map(child, depth + extra, variable, work))
    return tuple(result)


def lift(term: tuple, distance: int, work: Work, floor: int=0) -> tuple:
    """Shift only FREE indices; binder variables retain their positions."""
    def move(index, depth):
        if index < floor + depth:
            return ('var', index)
        result = index + distance
        if result < depth or result < 0:
            raise BadJudgment('shift captures a variable')
        return ('var', result)
    return _map(term, 0, move, work)


def plug(term: tuple, values: tuple[tuple,...], work: Work) -> tuple:
    """Simultaneous substitution: #0 ← values[0], #1 ← values[1], ... ."""
    count = len(values)
    def replace(index, depth):
        if index < depth:
            return ('var', index)
        outside = index - depth
        if outside < count:
            return lift(values[outside], depth, work)
        return ('var', index - count)
    return _map(term, 0, replace, work)


def head(term: tuple, work: Work) -> tuple:
    """Independent weak-head evaluation with explicit substitution."""
    while True:
        work.step()
        op = term[0]
        if op == 'ann':
            term = term[1]
        elif op == 'let':
            term = plug(term[3], (term[2],), work)
        elif op == 'app':
            fn = head(term[1], work)
            if fn[0] == 'lam':
                term = plug(fn[2], (term[2],), work)
            else:
                return ('app', fn, term[2])
        elif op in ('fst', 'snd'):
            pair = head(term[1], work)
            if pair[0] == 'pair':
                term = pair[1] if op == 'fst' else pair[2]
            else:
                return (op, pair)
        elif op == 'j':
            path = head(term[6], work)
            if path[0] == 'refl':
                # Check the raw J endpoints even when reduction is demanded
                # outside the typechecker. Never blindly reduce a forged J.
                if not equal(term[2], path[2], work) or not equal(term[5], path[2], work):
                    raise BadJudgment('malformed J reflexivity endpoint')
                term = term[4]
            else:
                return (*term[:6], path)
        else:
            return term


def normal(term: tuple, work: Work) -> tuple:
    """Normal-order syntactic normalization, distinct from NbE semantics."""
    outer = head(term, work)
    work.step()
    if outer[0] in ('var', 'sort', 'unit', 'star'):
        return outer
    return (outer[0], *(normal(child, work) for child in outer[1:]))


def equal(a: tuple, b: tuple, work: Work) -> bool:
    work.step()
    return normal(a, work) == normal(b, work)


def _sort(ctx: tuple[tuple,...], expr: tuple, work: Work) -> int:
    ty = infer(ctx, expr, work)
    shape = head(ty, work)
    if shape[0] != 'sort':
        raise BadJudgment('expected a universe-inhabiting type')
    return shape[1]


def _extend(ctx: tuple[tuple,...], ty: tuple, work: Work) -> tuple[tuple,...]:
    _sort(ctx, ty, work)
    return ctx + (ty,)


def verify_context(ctx: tuple[tuple,...], work: Work) -> None:
    for i, entry in enumerate(ctx):
        _sort(ctx[:i], entry, work)


def verify(ctx: tuple[tuple,...], term: tuple, ty: tuple, work: Work) -> None:
    inferred = infer(ctx, term, work)
    if not equal(inferred, ty, work):
        raise BadJudgment('inferred type is not convertible to declared type')


def infer(ctx: tuple[tuple,...], t: tuple, work: Work) -> tuple:
    work.step()
    op = t[0]
    if op == 'var':
        i = t[1]
        if type(i) is not int or i < 0 or i >= len(ctx):
            raise BadJudgment('unbound de Bruijn index')
        return lift(ctx[-1 - i], i + 1, work)
    if op == 'sort':
        level = t[1]
        if type(level) is not int or level < 0 or level > 1024:
            raise BadJudgment('invalid sort level')
        return ('sort', level + 1)
    if op == 'unit':
        return ('sort', 0)
    if op == 'star':
        return ('unit',)
    if op in ('pi','sigma'):
        left = _sort(ctx, t[1], work)
        right = _sort(_extend(ctx, t[1], work), t[2], work)
        return ('sort', max(left, right))
    if op == 'lam':
        _sort(ctx, t[1], work)
        codomain = infer(ctx+(t[1],), t[2], work)
        return ('pi', t[1], codomain)
    if op == 'app':
        function_type = head(infer(ctx, t[1], work), work)
        if function_type[0] != 'pi':
            raise BadJudgment('application of a non-function')
        verify(ctx, t[2], function_type[1], work)
        return plug(function_type[2], (t[2],), work)
    if op == 'pair':
        _sort(ctx, t[3], work)
        sigma_type = head(t[3], work)
        if sigma_type[0] != 'sigma':
            raise BadJudgment('pair annotation is not Sigma')
        verify(ctx, t[1], sigma_type[1], work)
        verify(ctx, t[2], plug(sigma_type[2], (t[1],), work), work)
        return t[3]
    if op in ('fst','snd'):
        sigma_type = head(infer(ctx, t[1], work), work)
        if sigma_type[0] != 'sigma':
            raise BadJudgment('projection of non-Sigma')
        if op == 'fst':
            return sigma_type[1]
        return plug(sigma_type[2], (('fst', t[1]),), work)
    if op == 'id':
        level = _sort(ctx, t[1], work)
        verify(ctx, t[2], t[1], work)
        verify(ctx, t[3], t[1], work)
        return ('sort', level)
    if op == 'refl':
        _sort(ctx, t[1], work)
        verify(ctx, t[2], t[1], work)
        return ('id', t[1], t[2], t[2])
    if op == 'j':
        A, anchor, motive, base, target, path = t[1:]
        _sort(ctx, A, work)
        verify(ctx, anchor, A, work)
        gamma_y = _extend(ctx, A, work)
        p_type = ('id', lift(A,1,work), lift(anchor,1,work), ('var',0))
        gamma_yp = _extend(gamma_y, p_type, work)
        _sort(gamma_yp, motive, work)
        expected_base = plug(motive, (('refl',A,anchor), anchor), work)
        verify(ctx, base, expected_base, work)
        verify(ctx, target, A, work)
        verify(ctx, path, ('id', A, anchor, target), work)
        return plug(motive, (path,target), work)
    if op == 'let':
        _sort(ctx, t[1], work)
        verify(ctx, t[2], t[1], work)
        return plug(infer(ctx+(t[1],), t[3], work), (t[2],), work)
    if op == 'ann':
        _sort(ctx, t[2], work)
        verify(ctx, t[1], t[2], work)
        return t[2]
    raise BadJudgment('unknown intrinsic inference case')


def review(blob: bytes, *, budget: int=100000) -> Review:
    try:
        req = decode(blob)
    except BadJudgment as ex:
        return Review('REJECTED', str(ex))
    try:
        work = Work(budget)
        _sort((), req.goal, work)
        verify((), req.term, req.goal, work)
    except (Indeterminate, RecursionError, MemoryError) as ex:
        return Review('UNKNOWN', str(ex) or 'recursion / memory budget', req.digest)
    except BadJudgment as ex:
        return Review('REJECTED', str(ex), req.digest)
    return Review('REFERENCE_CHECKED', 'second independent Python reference recheck; NOT a native certificate', req.digest)
