"""Pure canonical algebra for Agda-style predicative universe expressions.

This tests algebraic identities only; it does not solve incomplete universe
metavariables. Kernel acceptance requires a closed level assignment and all
constraints rechecked. Never confuse a heuristic inequality with conversion.
"""
from __future__ import annotations
from dataclasses import dataclass

@dataclass(frozen=True)
class Zero: pass
@dataclass(frozen=True)
class Parameter: name: str
@dataclass(frozen=True)
class Successor: inner: 'Level'
@dataclass(frozen=True)
class Maximum:
    left: 'Level'
    right: 'Level'
Level = Zero | Parameter | Successor | Maximum

# Nonnegative variables: max(0,u)=u. Represent a tropical max of offset
# variables plus a constant, e.g. max(2, u+1, v+3). Never simplify using
# unknown level variable assignments or unproved constraints.
@dataclass(frozen=True)
class NormalLevel:
    constant: int
    parameters: tuple[tuple[str,int], ...]


def normal(level:Level) -> NormalLevel:
    if isinstance(level,Zero): return NormalLevel(0,())
    if isinstance(level,Parameter):
        if not level.name: raise ValueError('empty universe parameter')
        return NormalLevel(0,((level.name,0),))
    if isinstance(level,Successor):
        x=normal(level.inner)
        terms=tuple((p,n+1) for p,n in x.parameters)
        const=x.constant+1
        if terms and max(n for _,n in terms)>=const: const=0
        return NormalLevel(const,terms)
    if isinstance(level,Maximum):
        a,b=normal(level.left),normal(level.right)
        terms={}
        for k,n in (*a.parameters,*b.parameters): terms[k]=max(n,terms.get(k,-1))
        # Variable ranges are ℕ, so if one offset is ≥ the constant,
        # the constant cannot control the maximum for any assignment.
        const=max(a.constant,b.constant)
        if terms and max(terms.values())>=const: const=0
        return NormalLevel(const,tuple(sorted(terms.items())))
    raise TypeError(type(level))


def evaluate(level:Level, assignment:dict[str,int]) -> int:
    if isinstance(level,Zero): return 0
    if isinstance(level,Parameter):
        if level.name not in assignment: raise KeyError(f'unsolved universe: {level.name}')
        v=assignment[level.name]
        if not isinstance(v,int) or v<0: raise ValueError('universe levels must be natural numbers')
        return v
    if isinstance(level,Successor): return 1+evaluate(level.inner,assignment)
    if isinstance(level,Maximum): return max(evaluate(level.left,assignment),evaluate(level.right,assignment))
    raise TypeError(type(level))


def recheck_equal(left:Level,right:Level, assignment:dict[str,int]) -> bool:
    return evaluate(left,assignment)==evaluate(right,assignment)
