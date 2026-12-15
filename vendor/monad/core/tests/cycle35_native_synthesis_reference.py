"""Independent finite-witness search mirroring Monad Cycle 35's GADT algebra.

The implementation here is intentionally *not* the direct Cycle 34 synthesizer.
Comparison of two algorithms exposes mistakes in the constructor enumeration.
Neither Python algorithm confers proof authority in Monad.
"""
from __future__ import annotations

from dataclasses import dataclass
from typing import Callable
from finite_injection_synthesis_reference import (
    StructuralInjection as Injection, compose, identity, lift, skip, swap,
)


@dataclass(frozen=True)
class SearchResult:
    status: str
    injection: Injection | None
    evaluations: int


class BudgetExhausted(Exception):
    pass


def enumerate_witnesses(n: int, m: int, accept: Callable[[Injection], bool],
                        consume: Callable[[], None]) -> Injection | None:
    """Enumerate R(0,m) and R(n+1,m+1) by strictly decreasing indices."""
    if n == 0:
        if m == 0:
            candidate = identity(0)
            consume()
            return candidate if accept(candidate) else None
        # R(0,m+1) = R(0,m) · weaken; weaken = skip at the last hole.
        return _map_empty(enumerate_witnesses(0, m - 1, lambda c:
                          accept(compose(c, skip(m - 1, m - 1))), consume), m)
    if m == 0:
        return None
    for head in range(m):
        def accept_tail(tail: Injection) -> bool:
            return accept(compose(lift(tail), swap(m, 0, head)))
        tail = enumerate_witnesses(n - 1, m - 1, accept_tail, consume)
        if tail is not None:
            return compose(lift(tail), swap(m, 0, head))
    return None


def _map_empty(previous: Injection | None, m: int) -> Injection | None:
    return None if previous is None else compose(previous, skip(m - 1, m - 1))


def reify(images: tuple[int, ...], codomain: int, *, budget: int | None = None) -> SearchResult:
    """Return FOUND, REJECTED, or UNKNOWN; unknown never means rejected.

    The resource bound is a test-model contract for a *future* Monad fuel API.
    """
    if type(codomain) is not int or codomain < 0 or not isinstance(images, tuple) or any(
        type(i) is not int or i < 0 or i >= codomain for i in images
    ):
        return SearchResult('REJECTED', None, 0)
    if budget is not None and (type(budget) is not int or budget < 0):
        raise ValueError('budget must be a natural')
    if len(images) > codomain or len(set(images)) != len(images):
        return SearchResult('REJECTED', None, 0)
    counter = 0

    def consume() -> None:
        nonlocal counter
        if budget is not None and counter >= budget:
            raise BudgetExhausted()
        counter += 1

    try:
        witness = enumerate_witnesses(len(images), codomain,
                                      lambda f: f.image == images, consume)
    except BudgetExhausted:
        return SearchResult('UNKNOWN', None, counter)
    return SearchResult('FOUND' if witness is not None else 'REJECTED', witness, counter)
