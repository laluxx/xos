"""Independent *reference* model of CbC derivations, NOT a proof kernel.

Bibliography: B. Liesnikov and J. Cockx, APLAS 2024,
https://jesper.sikanda.be/files/building-a-cbc-type-checker.pdf

Models only STLC with scoped de Bruijn terms and explicit annotation.
The produced derivation is replayed by a structurally different algorithm.
A REFERENCE_DERIVATION status is never a Monad theorem certificate.
"""
from __future__ import annotations
from dataclasses import dataclass
from typing import Any, Optional


class BadSyntax(ValueError):
    pass


class NoDerivation(ValueError):
    pass


class OutOfFuel(RuntimeError):
    pass


@dataclass(frozen=True)
class Ty:
    tag: str
    domain: Optional['Ty'] = None
    codomain: Optional['Ty'] = None

    def __post_init__(self):
        if self.tag == 'ι':
            if self.domain is not None or self.codomain is not None:
                raise BadSyntax('base type cannot have children')
        elif self.tag == '⇒':
            if not isinstance(self.domain, Ty) or not isinstance(self.codomain, Ty):
                raise BadSyntax('arrow requires two types')
        else:
            raise BadSyntax('unsupported type constructor')

BASE = Ty('ι')


def Arrow(a: Ty, b: Ty) -> Ty:
    return Ty('⇒', a, b)


@dataclass(frozen=True)
class Term:
    tag: str
    operands: tuple[Any, ...]


@dataclass(frozen=True)
class Derivation:
    rule: str
    ctx: tuple[Ty, ...]  # oldest to newest
    term: Term
    ty: Ty
    premises: tuple['Derivation', ...] = ()


@dataclass(frozen=True)
class Review:
    status: str  # REFERENCE_DERIVATION / REJECTED / UNKNOWN
    derivation: Optional[Derivation] = None
    reason: str = ''


class Budget:
    def __init__(self, fuel: int):
        if type(fuel) is not int or fuel < 0:
            raise BadSyntax('fuel must be a non-negative integer')
        self.fuel = fuel

    def spend(self):
        if self.fuel == 0:
            raise OutOfFuel('insufficient work budget')
        self.fuel -= 1


def _object(obj: Any, allowed: set[str], required: set[str]):
    if type(obj) is not dict or set(obj) != required or not set(obj) <= allowed:
        raise BadSyntax('noncanonical object keys')


def parse_type(obj: Any, budget: Budget) -> Ty:
    budget.spend()
    if type(obj) is not dict or 'tag' not in obj:
        raise BadSyntax('type must be tagged')
    if obj['tag'] == 'ι':
        _object(obj, {'tag'}, {'tag'})
        return BASE
    if obj['tag'] == '⇒':
        _object(obj, {'tag', 'domain', 'codomain'}, {'tag', 'domain', 'codomain'})
        return Arrow(parse_type(obj['domain'], budget), parse_type(obj['codomain'], budget))
    raise BadSyntax('unsupported type')


def parse_term(obj: Any, budget: Budget) -> Term:
    budget.spend()
    if type(obj) is not dict or 'tag' not in obj:
        raise BadSyntax('term must be tagged')
    tag = obj['tag']
    if tag == 'var':
        _object(obj, {'tag', 'index'}, {'tag', 'index'})
        i = obj['index']
        if type(i) is not int or i < 0:
            raise BadSyntax('de Bruijn index must be natural')
        return Term(tag, (i,))
    if tag == 'lam':
        _object(obj, {'tag', 'body'}, {'tag', 'body'})
        return Term(tag, (parse_term(obj['body'], budget),))
    if tag == 'app':
        _object(obj, {'tag', 'function', 'argument'}, {'tag', 'function', 'argument'})
        return Term(tag, (parse_term(obj['function'], budget), parse_term(obj['argument'], budget)))
    if tag == 'annotate':
        _object(obj, {'tag', 'term', 'type'}, {'tag', 'term', 'type'})
        return Term(tag, (parse_term(obj['term'], budget), parse_type(obj['type'], budget)))
    raise BadSyntax('unsupported term')


def _lookup(ctx: tuple[Ty, ...], i: int) -> Ty:
    if i >= len(ctx):
        raise NoDerivation(f'escaped de Bruijn index {i} in context {len(ctx)}')
    return ctx[-1-i]


def infer(ctx: tuple[Ty, ...], term: Term, budget: Budget) -> Derivation:
    budget.spend()
    if term.tag == 'var':
        return Derivation('variable', ctx, term, _lookup(ctx, term.operands[0]))
    if term.tag == 'lam':
        raise NoDerivation('unannotated lambda requires expected arrow type')
    if term.tag == 'annotate':
        inner, t = term.operands
        p = check(ctx, inner, t, budget)
        return Derivation('annotation', ctx, term, t, (p,))
    if term.tag == 'app':
        fn, arg = term.operands
        fp = infer(ctx, fn, budget)
        if fp.ty.tag != '⇒':
            raise NoDerivation('application head not an arrow')
        ap = check(ctx, arg, fp.ty.domain, budget)
        return Derivation('application', ctx, term, fp.ty.codomain, (fp, ap))
    raise BadSyntax('unrecognized term in infer')


def check(ctx: tuple[Ty, ...], term: Term, ty: Ty, budget: Budget) -> Derivation:
    budget.spend()
    if term.tag == 'lam':
        if ty.tag != '⇒':
            raise NoDerivation('lambda requires arrow type')
        body = term.operands[0]
        premise = check(ctx + (ty.domain,), body, ty.codomain, budget)
        return Derivation('abstraction', ctx, term, ty, (premise,))
    inferred = infer(ctx, term, budget)
    if inferred.ty != ty:
        raise NoDerivation('type mismatch')
    return inferred


def replay(proof: Derivation, budget: Budget) -> bool:
    """Independently rechecks each rule's precise conclusion and premises."""
    budget.spend()
    if type(proof) is not Derivation or not isinstance(proof.term, Term):
        return False
    rule, ctx, term, ty, ps = (proof.rule, proof.ctx, proof.term, proof.ty, proof.premises)
    if type(ctx) is not tuple or type(ps) is not tuple or not all(isinstance(x, Ty) for x in ctx):
        return False
    if rule == 'variable':
        return term.tag == 'var' and not ps and type(term.operands[0]) is int and 0 <= term.operands[0] < len(ctx) and ty == ctx[-1-term.operands[0]]
    if rule == 'abstraction':
        return (term.tag == 'lam' and ty.tag == '⇒' and len(ps) == 1
                and ps[0].ctx == ctx + (ty.domain,) and ps[0].term == term.operands[0]
                and ps[0].ty == ty.codomain and replay(ps[0], budget))
    if rule == 'application':
        return (term.tag == 'app' and len(ps) == 2 and ps[0].ctx == ctx and ps[1].ctx == ctx
                and ps[0].term == term.operands[0] and ps[1].term == term.operands[1]
                and ps[0].ty.tag == '⇒' and ps[0].ty.domain == ps[1].ty
                and ps[0].ty.codomain == ty
                and replay(ps[0], budget) and replay(ps[1], budget))
    if rule == 'annotation':
        return (term.tag == 'annotate' and len(ps) == 1 and ps[0].ctx == ctx
                and term.operands[1] == ty and ps[0].term == term.operands[0]
                and ps[0].ty == ty and replay(ps[0], budget))
    return False


def review_artifact(artifact: Any, fuel: int = 512) -> Review:
    """Only describes a small reference calculus; never produces proof authority."""
    try:
        budget = Budget(fuel)
        _object(artifact, {'version','context','term','expected'}, {'version','context','term','expected'})
        if type(artifact['version']) is not int or artifact['version'] != 1:
            raise BadSyntax('unsupported artifact version')
        if type(artifact['context']) is not list:
            raise BadSyntax('context must be list oldest to newest')
        ctx = tuple(parse_type(t, budget) for t in artifact['context'])
        term = parse_term(artifact['term'], budget)
        ty = parse_type(artifact['expected'], budget)
        deriv = check(ctx, term, ty, budget)
        # Independent replay rejects a bug or forged derivation before success.
        if not replay(deriv, budget):
            return Review('REJECTED', reason='derivation replay mismatch')
        return Review('REFERENCE_DERIVATION', derivation=deriv)
    except OutOfFuel as err:
        return Review('UNKNOWN', reason=str(err))
    except (BadSyntax, NoDerivation, RecursionError) as err:
        return Review('REJECTED', reason=str(err))
