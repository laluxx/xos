"""Cycle 29: exhaustive *finite* injections. NOT a trusted Monad proof kernel.

An optional image models a partial function. `None` means undefined;
`0` is a legitimate image. Both totality and collision-freedom are required
for a total injection. The constructor does not interpret booleans as proofs.
"""
from __future__ import annotations

from dataclasses import dataclass
from typing import Optional


def natural(value: object) -> bool:
    return type(value) is int and value >= 0


@dataclass(frozen=True)
class PartialMap:
    codomain: int
    images: tuple[Optional[int], ...]

    def __post_init__(self) -> None:
        if not natural(self.codomain):
            raise ValueError('codomain must be a natural number')
        if type(self.images) is not tuple:
            raise ValueError('images must be an immutable tuple')
        for value in self.images:
            if value is not None and (not natural(value) or value >= self.codomain):
                raise ValueError('image outside codomain Fin m')

    @property
    def domain(self) -> int:
        return len(self.images)

    def total(self) -> bool:
        return all(value is not None for value in self.images)

    def injective(self) -> bool:
        images = [value for value in self.images if value is not None]
        return len(images) == len(set(images))

    def total_injective(self) -> bool:
        return self.total() and self.injective()

    def independent_injective(self) -> bool:
        """Independent quadratic equality-pair specification."""
        return all(
            left is None or right is None or left != right or i == j
            for i, left in enumerate(self.images)
            for j, right in enumerate(self.images)
        )

    def inverse_on_image(self) -> 'PartialMap':
        if not self.injective():
            raise ValueError('noninjective map cannot have unique preimages')
        inverse: list[Optional[int]] = [None] * self.codomain
        for index, image in enumerate(self.images):
            if image is not None:
                inverse[image] = index
        return PartialMap(self.domain, tuple(inverse))

    def compose(self, later: 'PartialMap') -> 'PartialMap':
        if self.codomain != later.domain:
            raise ValueError('codomain and domain are incompatible')
        return PartialMap(
            later.codomain,
            tuple(None if image is None else later.images[image] for image in self.images),
        )

    def totalized(self) -> 'FiniteTotalInjection':
        if not self.total_injective():
            raise ValueError('totalization requires totality and injectivity')
        # A successful finite check yields a validated finite value, never
        # a native theorem token or a proof about an arbitrary function.
        return FiniteTotalInjection(self.codomain, tuple(self.images))


@dataclass(frozen=True)
class FiniteTotalInjection:
    codomain: int
    images: tuple[int, ...]

    def __post_init__(self) -> None:
        if not natural(self.codomain) or type(self.images) is not tuple:
            raise ValueError('bad finite total injection representation')
        partial = PartialMap(self.codomain, self.images)
        if not partial.total_injective():
            raise ValueError('finite map is not a total injection')

    @property
    def domain(self) -> int:
        return len(self.images)

    def partial(self) -> PartialMap:
        return PartialMap(self.codomain, self.images)

    def apply(self, x: int) -> int:
        if type(x) is not int or x < 0 or x >= self.domain:
            raise ValueError('source index outside Fin n')
        return self.images[x]

    def inverse_on_image(self) -> PartialMap:
        return self.partial().inverse_on_image()

    def compose(self, later: 'FiniteTotalInjection') -> 'FiniteTotalInjection':
        if self.codomain != later.domain:
            raise ValueError('incompatible total injections')
        return self.partial().compose(later.partial()).totalized()


def finite_identity(n: int) -> FiniteTotalInjection:
    if not natural(n):
        raise ValueError('n must be Nat')
    return FiniteTotalInjection(n, tuple(range(n)))


def finite_successor(n: int) -> FiniteTotalInjection:
    """Fin n ↣ Fin (n+1); successor never maps onto 0."""
    if not natural(n):
        raise ValueError('n must be Nat')
    return FiniteTotalInjection(n + 1, tuple(i + 1 for i in range(n)))


def check_left_inverse(injection: FiniteTotalInjection) -> bool:
    inverse = injection.inverse_on_image()
    return all(inverse.images[injection.apply(i)] == i for i in range(injection.domain))


def audit_finite(map_: PartialMap, *, comparison_budget: int = 65536) -> str:
    """Finite observation: INJECTIVE, COLLISION, or UNKNOWN. Not a Proof."""
    if type(comparison_budget) is not int or comparison_budget < 0:
        raise ValueError('comparison budget must be Nat')
    if map_.domain * map_.domain > comparison_budget:
        return 'UNKNOWN'
    return 'INJECTIVE' if map_.independent_injective() else 'COLLISION'
