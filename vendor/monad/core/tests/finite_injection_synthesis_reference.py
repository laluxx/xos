"""Constructive, independent finite semantics for the Injection GADT.

Unlike a Boolean 'trust me' constructor, `synthesize` produces only a tree
composed of sound structural constructors. This Python model is a reference,
NOT an implementation of Monad's dependent proof kernel.
"""
from __future__ import annotations
from dataclasses import dataclass
from typing import Tuple


def nat(value: int) -> None:
    if type(value) is not int or value < 0:
        raise ValueError('finite cardinalities and indices must be natural numbers')


@dataclass(frozen=True)
class StructuralInjection:
    kind: str
    domain: int
    codomain: int
    arguments: tuple = ()

    def __post_init__(self):
        nat(self.domain)
        nat(self.codomain)
        a = self.arguments
        d, c = self.domain, self.codomain
        if self.kind == 'identity':
            valid = d == c and not a
        elif self.kind in {'weaken', 'shift'}:
            valid = c == d + 1 and not a
        elif self.kind == 'skip':
            valid = c == d + 1 and len(a) == 1 and type(a[0]) is int and 0 <= a[0] < c
        elif self.kind == 'swap':
            valid = d == c and len(a) == 2 and all(type(i) is int and 0 <= i < d for i in a)
        elif self.kind == 'lift':
            valid = len(a) == 1 and isinstance(a[0], StructuralInjection) and d == a[0].domain + 1 and c == a[0].codomain + 1
        elif self.kind == 'cons':
            valid = (len(a) == 2 and type(a[0]) is int and 0 <= a[0] < c
                     and isinstance(a[1], StructuralInjection)
                     and d == a[1].domain + 1 and c == a[1].codomain + 1)
        elif self.kind == 'compose':
            valid = (len(a) == 2 and all(isinstance(f, StructuralInjection) for f in a)
                     and d == a[0].domain and a[0].codomain == a[1].domain and c == a[1].codomain)
        else:
            valid = False
        if not valid:
            raise ValueError('invalid structural injection constructor/index')

    def __call__(self, index: int) -> int:
        if type(index) is not int or not 0 <= index < self.domain:
            raise ValueError('out-of-bounds finite source index')
        k = self.kind
        if k in ('identity', 'weaken'):
            return index
        if k == 'shift':
            return index + 1
        if k == 'skip':
            hole, = self.arguments
            return index if index < hole else index + 1
        if k == 'swap':
            first, second = self.arguments
            return second if index == first else first if index == second else index
        if k == 'lift':
            base, = self.arguments
            return 0 if index == 0 else 1 + base(index - 1)
        if k == 'cons':
            head, tail = self.arguments
            if index == 0:
                return head
            y = tail(index - 1)
            return y if y < head else y + 1
        first, second = self.arguments
        return second(first(index))

    @property
    def image(self) -> tuple[int, ...]:
        return tuple(self(i) for i in range(self.domain))

    @property
    def nodes(self) -> int:
        return 1 + sum(a.nodes for a in self.arguments if isinstance(a, StructuralInjection))


def identity(n: int) -> StructuralInjection:
    return StructuralInjection('identity', n, n)


def skip(n: int, hole: int) -> StructuralInjection:
    return StructuralInjection('skip', n, n + 1, (hole,))


def swap(n: int, i: int, j: int) -> StructuralInjection:
    return StructuralInjection('swap', n, n, (i, j))


def lift(f: StructuralInjection) -> StructuralInjection:
    return StructuralInjection('lift', f.domain + 1, f.codomain + 1, (f,))


def cons(head: int, tail: StructuralInjection) -> StructuralInjection:
    return StructuralInjection('cons', tail.domain + 1, tail.codomain + 1, (head, tail))


def compose(first: StructuralInjection, second: StructuralInjection) -> StructuralInjection:
    return StructuralInjection('compose', first.domain, second.codomain, (first, second))


def synthesize(images: tuple[int, ...], codomain: int) -> StructuralInjection:
    """Reify any finite injection into constructors (no untrusted injection).

    Proof idea (by induction on the source cardinality):
      n = 0: insert m unused codomain indices using Skip.
      n > 0: conjugate by transposition (0, y0), recursively synthesize
             a tail Fin(n-1) -> Fin(m-1), then lift under FZ.

    The codomain-space change is handled by the *inverse* transposition.
    The injectivity premise is checked here only to reject malformed input;
    the returned object derives its injectivity solely from its constructors.
    """
    nat(codomain)
    if not isinstance(images, tuple) or any(type(y) is not int or not 0 <= y < codomain for y in images):
        raise ValueError('each image must be a finite target index')
    if len(set(images)) != len(images):
        raise ValueError('image collisions are not injective')
    if not images:
        result = identity(0)
        for k in range(codomain):
            result = compose(result, skip(k, 0))
        return result
    y0 = images[0]
    def undo_transposition(y: int) -> int:
        if y == 0:
            return y0
        if y == y0:
            return 0
        return y
    remainder = tuple(undo_transposition(y) - 1 for y in images[1:])
    if any(y < 0 for y in remainder):
        raise AssertionError('distinctness should keep remainder out of FZ')
    base = synthesize(remainder, codomain - 1)
    return compose(lift(base), swap(codomain, 0, y0))


def independent_injective(images: tuple[int, ...], codomain: int) -> bool:
    return all(0 <= y < codomain for y in images) and all(
        x == y or images[x] != images[y]
        for x in range(len(images)) for y in range(len(images))
    )
