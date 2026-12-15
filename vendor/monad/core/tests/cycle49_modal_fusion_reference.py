"""Cycle 49: independent, bounded operational oracle for a total modal core.

Uses explicit de Bruijn β-reduction (not Cycle 48's closure evaluator or
substitution routine). A finite observation is never a kernel theorem.
"""
from __future__ import annotations
from dataclasses import dataclass

from cycle48_layered_modal_reference import (
    ModalError, NAT, UNIT, Arr, Var, Lit, Star, Plus, Lam, App,
    Sub, Renaming, Box, infer, quote, check_env, _ctx,
)


class UnknownEvaluation(Exception):
    """No evidence of equality or inequality when the finite budget expires."""


def identity_sub(ctx):
    _ctx(ctx)
    return Sub(ctx, ctx, tuple(Var(i) for i in reversed(range(len(ctx)))))


def renaming_sub(ren):
    return Sub(ren.target, ren.source, tuple(Var(ren.indices[i]) for i in reversed(range(len(ren.source)))))


def compose_renaming(first, second):
    if first.source != second.target:
        raise ModalError('renaming telescope mismatch')
    return Renaming(first.target, second.source,
                    tuple(first.indices[i] for i in second.indices))


def compose_sub(first, second):
    """first: Δ → Θ, second: Γ → Δ, returns Γ → Θ."""
    if first.target != second.source:
        raise ModalError('composition telescope mismatch')
    # Only one of the independently tested algorithms is reused for the
    # construction; the operational oracle below never calls substitute.
    from cycle48_layered_modal_reference import substitute
    return Sub(second.target, first.source,
               tuple(substitute(term, second) for term in first.terms))


def shift(term, by, cutoff=0):
    """Syntactic de Bruijn shifting with an explicit binder cutoff."""
    if type(by) is not int or type(cutoff) is not int or cutoff < 0:
        raise ModalError('invalid shift indices')
    if type(term) is Var:
        if term.index < cutoff:
            return term
        index = term.index + by
        if index < cutoff:
            raise ModalError('shift would escape scope')
        return Var(index)
    if type(term) in (Lit, Star): return term
    if type(term) is Plus: return Plus(shift(term.left,by,cutoff),shift(term.right,by,cutoff))
    if type(term) is App: return App(shift(term.fn,by,cutoff),shift(term.arg,by,cutoff))
    if type(term) is Lam: return Lam(term.domain,shift(term.body,by,cutoff+1))
    raise ModalError('unknown syntax in shift')


def beta(body, arg):
    """Remove exactly one enclosing binder, avoiding capture in nested λ."""
    def descend(t, depth):
        if type(t) is Var:
            if t.index < depth: return t
            if t.index == depth: return shift(arg,depth)
            return Var(t.index-1)
        if type(t) in (Lit, Star): return t
        if type(t) is Plus: return Plus(descend(t.left,depth),descend(t.right,depth))
        if type(t) is App: return App(descend(t.fn,depth),descend(t.arg,depth))
        if type(t) is Lam: return Lam(t.domain,descend(t.body,depth+1))
        raise ModalError('unknown syntax in beta')
    return descend(body,0)


def close(term, ctx, values):
    """Substitute CLOSED source terms for an open telescope independently."""
    _ctx(ctx)
    if type(values) is not tuple or len(values)!=len(ctx):
        raise ModalError('closed environment telescope mismatch')
    for typ,t in zip(ctx,values):
        if infer((),t)!=typ:
            raise ModalError('closed environment term has wrong type')
    if infer(ctx,term) is None:
        raise ModalError('invalid term')
    def descend(t,depth):
        if type(t) is Var:
            return t if t.index < depth else shift(values[-1-(t.index-depth)],depth)
        if type(t) in (Lit,Star): return t
        if type(t) is Plus: return Plus(descend(t.left,depth),descend(t.right,depth))
        if type(t) is App: return App(descend(t.fn,depth),descend(t.arg,depth))
        if type(t) is Lam: return Lam(t.domain,descend(t.body,depth+1))
        raise ModalError('unknown term')
    result = descend(term,0)
    if infer((),result)!=infer(ctx,term):
        raise ModalError('closing violated typing')
    return result


def is_value(t): return type(t) in (Lit, Star, Lam)


def step(t):
    """One left-to-right call-by-value reduction of a CLOSED well-typed term."""
    if type(t) is Plus:
        if not is_value(t.left): return Plus(step(t.left),t.right)
        if not is_value(t.right): return Plus(t.left,step(t.right))
        if type(t.left) is not Lit or type(t.right) is not Lit:
            raise ModalError('ill-typed addition')
        return Lit(t.left.value+t.right.value)
    if type(t) is App:
        if not is_value(t.fn): return App(step(t.fn),t.arg)
        if not is_value(t.arg): return App(t.fn,step(t.arg))
        if type(t.fn) is not Lam: raise ModalError('ill-typed application')
        return beta(t.fn.body,t.arg)
    raise ModalError('no reduction for value')


def reduce_closed(t, budget=1024):
    if type(budget) is not int or budget<0: raise ModalError('invalid work budget')
    typ=infer((),t)
    current=t
    for _ in range(budget+1):
        if is_value(current): return current
        if _ == budget: raise UnknownEvaluation('bounded reduction is inconclusive')
        current=step(current)
        if infer((),current)!=typ: raise ModalError('subject reduction counterexample')
    raise AssertionError('unreachable')


def representatives(typ):
    if typ == NAT: return (Lit(0), Lit(1), Lit(5), Lit(17))
    if typ == UNIT: return (Star(),)
    if type(typ) is Arr and typ.domain == typ.codomain:
        return (Lam(typ.domain,Var(0)),)
    if type(typ) is Arr and typ.codomain == NAT:
        return (Lam(typ.domain,Lit(0)),)
    raise UnknownEvaluation('no finite test representatives for higher-order argument')


def observe(t, budget=1024):
    """Finite typed extensional observations; deliberately not function equality."""
    typ = infer((),t)
    if typ == NAT:
        result=reduce_closed(t,budget)
        if type(result) is not Lit: raise ModalError('bad Nat result')
        return result.value
    if typ == UNIT:
        result=reduce_closed(t,budget)
        if type(result) is not Star: raise ModalError('bad unit result')
        return ('tt',)
    if type(typ) is Arr:
        return tuple(observe(App(t,a),budget) for a in representatives(typ.domain))
    raise ModalError('unknown observation type')


@dataclass(frozen=True)
class Observation:
    name: str
    left: object
    right: object
    equal: bool
    # No proof/token/certificate authority, even when equal=True.


def compare_closed(a,b,budget=1024):
    ta,tb=infer((),a),infer((),b)
    if ta!=tb: raise ModalError('different observation types')
    left,right=observe(a,budget),observe(b,budget)
    return Observation('finite-extensional',left,right,left==right)


def compare_substitution(ctx,term,sub,env, budget=1024):
    """Operational law: ⟦t[σ]⟧ρ ≈ ⟦t⟧(⟦σ⟧ρ), with closed term environments."""
    if ctx!=sub.source: raise ModalError('substitution source mismatch')
    from cycle48_layered_modal_reference import substitute
    from_terms=tuple(close(t,sub.target,env) for t in sub.terms)
    left=close(substitute(term,sub),sub.target,env)
    right=close(term,ctx,from_terms)
    return compare_closed(left,right,budget)


def replay_observation(obs,ctx,term,sub,env,budget=1024):
    if type(obs) is not Observation: raise ModalError('forged observation type')
    actual=compare_substitution(ctx,term,sub,env,budget)
    return obs==actual
