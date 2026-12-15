"""Cycle 32: finite *decidable* setoids and mathematical map algebra.

Neither a checked table nor a successful property test is a theorem
certificate. The checker does not implement quotient types or proof terms.
"""
from __future__ import annotations

from dataclasses import dataclass
from itertools import product
from typing import Iterator


def _nat(n: int) -> bool:
    return type(n) is int and n >= 0


@dataclass(frozen=True)
class FinSetoid:
    """Canonical finite carrier with a *verified-by-enumeration* equivalence."""
    relation: tuple[tuple[bool, ...], ...]

    def __post_init__(self) -> None:
        n = len(self.relation)
        if not all(type(row) is tuple and len(row) == n and
                   all(type(v) is bool for v in row) for row in self.relation):
            raise ValueError('a finite relation must have a square Boolean table')
        for x in range(n):
            if not self.relation[x][x]:
                raise ValueError('setoid relation must be reflexive')
            for y in range(n):
                if self.relation[x][y] != self.relation[y][x]:
                    raise ValueError('setoid relation must be symmetric')
                for z in range(n):
                    if self.relation[x][y] and self.relation[y][z] and not self.relation[x][z]:
                        raise ValueError('setoid relation must be transitive')

    @property
    def cardinality(self) -> int:
        return len(self.relation)

    def related(self, x: int, y: int) -> bool:
        if any(type(t) is not int or not 0 <= t < self.cardinality for t in (x, y)):
            raise ValueError('index out of Fin bounds')
        return self.relation[x][y]

    def representative(self, x: int) -> int:
        if type(x) is not int or not 0 <= x < self.cardinality:
            raise ValueError('index out of Fin bounds')
        return next(y for y in range(self.cardinality) if self.relation[y][x])

    def classes(self) -> tuple[frozenset[int], ...]:
        return tuple(frozenset(y for y in range(self.cardinality) if self.related(x, y))
                     for x in range(self.cardinality) if self.representative(x) == x)

    def refines(self, coarser: FinSetoid) -> bool:
        if self.cardinality != coarser.cardinality:
            raise ValueError('refinement requires the same finite carrier')
        return all(not self.related(x, y) or coarser.related(x, y)
                   for x in range(self.cardinality) for y in range(self.cardinality))

    @classmethod
    def discrete(cls, n: int) -> FinSetoid:
        if not _nat(n):
            raise ValueError('carrier cardinality must be Nat')
        return cls(tuple(tuple(i == j for j in range(n)) for i in range(n)))

    @classmethod
    def indiscrete(cls, n: int) -> FinSetoid:
        if not _nat(n):
            raise ValueError('carrier cardinality must be Nat')
        return cls(tuple(tuple(True for _ in range(n)) for _ in range(n)))

    @classmethod
    def from_partition(cls, representatives: tuple[int, ...]) -> FinSetoid:
        """Labels need not be canonical, but every label must be hashable int."""
        if type(representatives) is not tuple or any(type(x) is not int for x in representatives):
            raise ValueError('expected a tuple of integer equivalence labels')
        return cls(tuple(tuple(x == y for y in representatives) for x in representatives))


def canonical_partitions(n: int) -> Iterator[FinSetoid]:
    """All finite equivalences via restricted growth strings (Bell numbers)."""
    if not _nat(n):
        raise ValueError('carrier cardinality must be Nat')
    if n == 0:
        yield FinSetoid.discrete(0)
        return

    def visit(labels: tuple[int, ...], largest: int) -> Iterator[FinSetoid]:
        if len(labels) == n:
            yield FinSetoid.from_partition(labels)
            return
        for x in range(largest + 2):
            yield from visit(labels + (x,), max(largest, x))

    yield from visit((0,), 0)


@dataclass(frozen=True)
class FinSetoidMap:
    """A respectful map. The constructor checks the *entire* finite domain.

    This is computational evidence only, not a kernel-certified morphism.
    """
    source: FinSetoid
    target: FinSetoid
    images: tuple[int, ...]

    def __post_init__(self) -> None:
        if type(self.images) is not tuple or len(self.images) != self.source.cardinality:
            raise ValueError('map must supply one image per source index')
        if any(type(y) is not int or not 0 <= y < self.target.cardinality for y in self.images):
            raise ValueError('map image out of target Fin bounds')
        if not all(not self.source.related(x, y) or
                   self.target.related(self.images[x], self.images[y])
                   for x in range(self.source.cardinality)
                   for y in range(self.source.cardinality)):
            raise ValueError('map does not respect source equivalence')

    @classmethod
    def identity(cls, source: FinSetoid) -> FinSetoidMap:
        return cls(source, source, tuple(range(source.cardinality)))

    def compose(self, later: FinSetoidMap) -> FinSetoidMap:
        """g ∘ f: composition matches by actual setoid, not just cardinality."""
        if self.target != later.source:
            raise ValueError('incompatible middle setoids')
        return FinSetoidMap(self.source, later.target,
                            tuple(later.images[y] for y in self.images))

    def reflects(self) -> bool:
        return all(not self.target.related(self.images[x], self.images[y]) or
                   self.source.related(x, y)
                   for x in range(self.source.cardinality)
                   for y in range(self.source.cardinality))

    def surjective(self) -> bool:
        return all(any(self.target.related(self.images[x], y)
                       for x in range(self.source.cardinality))
                   for y in range(self.target.cardinality))

    def equivalence(self) -> bool:
        return self.reflects() and self.surjective()

    def kernel(self) -> FinSetoid:
        """The pullback equivalence ker(f) on the source carrier."""
        return FinSetoid(tuple(tuple(self.target.related(self.images[x], self.images[y])
                                      for y in range(self.source.cardinality))
                               for x in range(self.source.cardinality)))

    def factor_through_kernel(self) -> FinSetoidMap:
        """Factor map from source/ker(f) into target, injective on classes.

        FinSetoid is a finite presentation of quotient classes; it does
        NOT construct a native quotient type or choose equality proofs.
        """
        return FinSetoidMap(self.kernel(), self.target, self.images)

    def image_class_count(self) -> int:
        return len({self.target.representative(y) for y in self.images})

    def representative_preimage(self, target: int) -> int | None:
        if type(target) is not int or not 0 <= target < self.target.cardinality:
            raise ValueError('query outside target Fin')
        return next((x for x, y in enumerate(self.images)
                     if self.target.related(y, target)), None)


def all_respecting_maps(source: FinSetoid, target: FinSetoid) -> Iterator[FinSetoidMap]:
    for images in product(range(target.cardinality), repeat=source.cardinality):
        try:
            yield FinSetoidMap(source, target, images)
        except ValueError:
            continue
