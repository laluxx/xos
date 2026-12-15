"""Cycle 24 — replayable *finite instances* of structural λΠΣ𝒰Id laws.

An Evidence value is a computation trace. It is NOT a constructor of Proof,
Checked, or a general induction proof: its variables, maps, and term are fixed.
Every recursive premise is replayed; the kernel never consumes these objects.

The five equations are instances of the structural induction principles for
renaming/substitution. We explicitly descend through all 16 constructors and
lift maps once under λ/Π/Σ/let, twice under the proof-relevant J motive.

If a resource limit is exceeded, Exhausted means UNKNOWN, *not* success.
"""
from __future__ import annotations
from dataclasses import dataclass
from typing import Literal
import context_morphisms_reference as cm
import scoped_kernel_reference as sk

LawName = Literal['ρ-id', 'ρ-comp', 'σ-id', 'σ-comp', 'ρ≡σ']

class LawError(ValueError):
    pass

class Exhausted(LawError):
    pass

@dataclass(frozen=True)
class Equation:
    lhs: sk.Expr
    rhs: sk.Expr

@dataclass(frozen=True)
class Instance:
    law: LawName
    term: sk.Expr
    source: int
    first: cm.Renaming | cm.Substitution | None = None
    second: cm.Renaming | cm.Substitution | None = None

@dataclass(frozen=True)
class Evidence:
    instance: Instance
    conclusion: Equation
    premises: tuple['Evidence', ...]

class Budget:
    def __init__(self, steps: int):
        if type(steps) is not int or steps < 1:
            raise ValueError('a positive integer work budget is required')
        self.steps = steps
    def tick(self):
        self.steps -= 1
        if self.steps < 0:
            raise Exhausted('bounded instance replay exhausted: UNKNOWN')


def validate(inst: Instance) -> None:
    if not isinstance(inst, Instance) or type(inst.source) is not int or inst.source < 0:
        raise LawError('invalid law instance or source arity')
    sk.require_scoped(inst.term, inst.source)
    r, s = inst.first, inst.second
    if inst.law in ('ρ-id','σ-id'):
        if r is not None or s is not None:
            raise LawError('identity takes no additional maps')
    elif inst.law in ('ρ-comp','ρ≡σ'):
        if not isinstance(r, cm.Renaming) or r.source != inst.source:
            raise LawError('renaming source mismatch')
        if inst.law == 'ρ-comp':
            if not isinstance(s, cm.Renaming) or s.source != r.target:
                raise LawError('renaming composition mismatch')
        elif s is not None:
            raise LawError('ρ≡σ does not accept a second map')
    elif inst.law == 'σ-comp':
        if (not isinstance(r, cm.Substitution) or not isinstance(s, cm.Substitution)
                or r.source != inst.source or s.source != r.target):
            raise LawError('substitution composition mismatch')
    else:
        raise LawError('unsupported structural law')


def equation(inst: Instance) -> Equation:
    validate(inst)
    e, n, a, b = inst.term, inst.source, inst.first, inst.second
    if inst.law == 'ρ-id':
        return Equation(cm.rename(e, cm.identity_renaming(n)), e)
    if inst.law == 'σ-id':
        return Equation(cm.substitute(e, cm.identity_substitution(n)), e)
    if inst.law == 'ρ-comp':
        return Equation(cm.rename(cm.rename(e, a), b),
                        cm.rename(e, cm.compose_renaming(a, b)))
    if inst.law == 'σ-comp':
        return Equation(cm.substitute(cm.substitute(e, a), b),
                        cm.substitute(e, cm.compose_substitution(a, b)))
    if inst.law == 'ρ≡σ':
        return Equation(cm.rename(e, a), cm.substitute(e, cm.renaming_as_substitution(a)))
    raise LawError('unhandled law')


def _children(e: sk.Expr) -> tuple[tuple[sk.Expr, int], ...]:
    """Explicit subterm/binder enumeration. Unknown constructors fail closed."""
    if isinstance(e, (sk.Var, sk.Sort, sk.Unit, sk.Star)):
        return ()
    if isinstance(e, (sk.Pi, sk.Sigma)):
        return ((e.domain, 0), (e.codomain, 1))
    if isinstance(e, sk.Lam):
        return ((e.domain, 0), (e.body, 1))
    if isinstance(e, sk.App):
        return ((e.function, 0), (e.argument, 0))
    if isinstance(e, sk.Pair):
        return ((e.first, 0), (e.second, 0), (e.sigma, 0))
    if isinstance(e, (sk.Fst, sk.Snd)):
        return ((e.pair, 0),)
    if isinstance(e, sk.Id):
        return ((e.ty, 0), (e.left, 0), (e.right, 0))
    if isinstance(e, sk.Refl):
        return ((e.ty, 0), (e.value, 0))
    if isinstance(e, sk.J):
        return ((e.ty, 0), (e.anchor, 0), (e.motive, 2),
                (e.base, 0), (e.target, 0), (e.path, 0))
    if isinstance(e, sk.Let):
        return ((e.ty, 0), (e.value, 0), (e.body, 1))
    if isinstance(e, sk.Ann):
        return ((e.term, 0), (e.ty, 0))
    raise LawError('unknown constructor — no structural induction rule')


def _under(inst: Instance, child: sk.Expr, binders: int) -> Instance:
    first, second = inst.first, inst.second
    for _ in range(binders):
        if isinstance(first, cm.Renaming):
            first = cm.lift_renaming(first)
        elif isinstance(first, cm.Substitution):
            first = cm.lift_substitution(first)
        if isinstance(second, cm.Renaming):
            second = cm.lift_renaming(second)
        elif isinstance(second, cm.Substitution):
            second = cm.lift_substitution(second)
    return Instance(inst.law, child, inst.source + binders, first, second)


def _derive(inst: Instance, fuel: Budget) -> Evidence:
    fuel.tick()
    eq = equation(inst)
    if eq.lhs != eq.rhs:
        raise LawError(f'{inst.law} counterexample: {eq!r}')
    premises = tuple(_derive(_under(inst, e, depth), fuel)
                     for e, depth in _children(inst.term))
    return Evidence(inst, eq, premises)


def derive(inst: Instance, *, fuel: int = 20000) -> Evidence:
    return _derive(inst, Budget(fuel))


def _replay(evidence: Evidence, fuel: Budget) -> None:
    fuel.tick()
    if not isinstance(evidence, Evidence):
        raise LawError('not an evidence record')
    expected = equation(evidence.instance)
    if evidence.conclusion != expected or expected.lhs != expected.rhs:
        raise LawError('forged, stale, or false conclusion')
    expected_premises = tuple(_under(evidence.instance, e, depth)
                              for e, depth in _children(evidence.instance.term))
    if len(evidence.premises) != len(expected_premises):
        raise LawError('missing or extra structural premises')
    for child, expected_inst in zip(evidence.premises, expected_premises):
        if not isinstance(child, Evidence) or child.instance != expected_inst:
            raise LawError('altered binder or premise map')
        _replay(child, fuel)


def replay(evidence: Evidence, *, fuel: int = 20000) -> bool:
    """Checks ONE concrete instance. True carries NO universal proof authority."""
    _replay(evidence, Budget(fuel))
    return True
