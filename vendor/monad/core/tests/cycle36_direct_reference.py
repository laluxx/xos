"""Cycle 36: independent direct reifier for structural finite injections.

A *reference algorithm*, not Monad's kernel.  Never fabricates a proof of
injectivity: every returned object is a tree of structurally sound constructors.
The input is a canonical finite image vector; its indexing is already total.
"""
from __future__ import annotations
from dataclasses import dataclass
from finite_injection_synthesis_reference import StructuralInjection, identity, lift, swap, compose, skip


@dataclass(frozen=True)
class Reification:
    status: str                          # FOUND / REJECTED / UNKNOWN
    witness: StructuralInjection | None
    steps: int


def reify_direct(images: tuple[int, ...], codomain: int, *, budget: int | None = None) -> Reification:
    if budget is not None and (type(budget) is not int or budget < 0):
        raise ValueError('budget must be a natural number')
    if type(codomain) is not int or codomain < 0 or type(images) is not tuple:
        return Reification('REJECTED', None, 0)
    if any(type(i) is not int or not (0 <= i < codomain) for i in images):
        return Reification('REJECTED', None, 0)
    if len(images) > codomain or len(set(images)) != len(images):
        return Reification('REJECTED', None, 0)

    steps = 0

    class Exhausted(Exception):
        pass

    def take():
        nonlocal steps
        if budget is not None and steps >= budget:
            raise Exhausted
        steps += 1

    def go(values: tuple[int, ...], m: int) -> StructuralInjection:
        take()  # One structurally decreasing recursive call per layer.
        if not values:
            term = identity(0)
            for k in range(m):
                take()
                term = compose(term, skip(k, k))
            return term
        head = values[0]
        tail = []
        for value in values[1:]:
            take()
            # (0 head) is an involution. Every tail image is different
            # from head, so its conjugate lies in 1..m-1.
            conjugate = head if value == 0 else 0 if value == head else value
            if conjugate == 0:
                raise AssertionError('collision crossed the finite distinctness guard')
            tail.append(conjugate - 1)
        return compose(lift(go(tuple(tail), m - 1)), swap(m, 0, head))

    try:
        result = go(images, codomain)
    except Exhausted:
        return Reification('UNKNOWN', None, steps)
    # No candidate is accepted without checking its denotation.
    if result.image != images:
        return Reification('REJECTED', None, steps)
    return Reification('FOUND', result, steps)


def reify_cons(images: tuple[int, ...], codomain: int) -> StructuralInjection:
    """Second direct implementation matching Monad's new Cons GADT.

    The distinguished head is removed by the order-preserving inverse of
    skip(head). A collision is rejected before construction, and there is
    deliberately no fallback value for an absent inverse.
    """
    from finite_injection_synthesis_reference import cons
    if type(codomain) is not int or codomain < 0 or type(images) is not tuple:
        raise ValueError('ill-formed finite map')
    if any(type(y) is not int or not 0 <= y < codomain for y in images):
        raise ValueError('out-of-range finite index')
    if len(set(images)) != len(images) or len(images) > codomain:
        raise ValueError('noninjective map')

    def go(values: tuple[int, ...], m: int) -> StructuralInjection:
        if not values:
            result = identity(0)
            for k in range(m):
                result = compose(result, skip(k, k))
            return result
        h = values[0]
        tail = tuple(y if y < h else y - 1 for y in values[1:])
        return cons(h, go(tail, m - 1))

    result = go(images, codomain)
    if result.image != images:
        raise AssertionError('construction disagrees with finite images')
    return result
