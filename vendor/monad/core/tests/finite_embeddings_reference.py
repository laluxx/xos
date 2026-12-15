"""Cycle 30 finite mapping hierarchy; executable observations, never Proof.

Inspired by Agda Function.Bundles and Lean mathlib's Function.Embedding,
Equiv, Fin embeddings and Fintype.card. All inputs are finite immutable
maps. No constructive axiom is inferred from a successful Boolean check.
"""
from __future__ import annotations

from dataclasses import dataclass
from itertools import permutations
from typing import Optional

from finite_injections_reference import FiniteTotalInjection, PartialMap, natural


def finite_map(codomain: int, images: tuple[int, ...]) -> PartialMap:
    if type(images) is not tuple or any(value is None for value in images):
        raise ValueError('finite total map requires concrete images')
    return PartialMap(codomain, images)


def finite_surjective(mapping: PartialMap) -> bool:
    """Surjectivity requires every codomain element to be reached."""
    if not mapping.total():
        raise ValueError('surjection predicate expects a total finite map')
    return set(mapping.images) == set(range(mapping.codomain))


def finite_bijective(mapping: PartialMap) -> bool:
    return mapping.total_injective() and finite_surjective(mapping)


def independent_surjective(mapping: PartialMap) -> bool:
    if not mapping.total():
        raise ValueError('expected a total map')
    return all(any(image == y for image in mapping.images)
               for y in range(mapping.codomain))


def finite_pigeonhole(n: int, m: int) -> bool:
    """Existence condition Fin n ↣ Fin m, including zero-cardinality cases."""
    if not natural(n) or not natural(m):
        raise ValueError('cardinalities must be nonnegative Nat')
    return n <= m


@dataclass(frozen=True)
class FinEmbedding:
    """Executable finite injection, not a kernel-checked total function."""
    injection: FiniteTotalInjection

    @property
    def domain(self) -> int:
        return self.injection.domain

    @property
    def codomain(self) -> int:
        return self.injection.codomain

    @property
    def images(self) -> tuple[int, ...]:
        return self.injection.images

    @classmethod
    def of(cls, codomain: int, images: tuple[int, ...]) -> 'FinEmbedding':
        return cls(FiniteTotalInjection(codomain, images))

    @classmethod
    def identity(cls, n: int) -> 'FinEmbedding':
        if not natural(n):
            raise ValueError('n must be Nat')
        return cls.of(n, tuple(range(n)))

    @classmethod
    def weakening(cls, n: int) -> 'FinEmbedding':
        if not natural(n):
            raise ValueError('n must be Nat')
        return cls.of(n + 1, tuple(range(n)))

    @classmethod
    def shift(cls, n: int) -> 'FinEmbedding':
        if not natural(n):
            raise ValueError('n must be Nat')
        return cls.of(n + 1, tuple(range(1, n + 1)))

    @classmethod
    def skip(cls, n: int, hole: int) -> 'FinEmbedding':
        """Fin n ↣ Fin(n+1), omitting precisely hole."""
        if not natural(n) or type(hole) is not int or not 0 <= hole <= n:
            raise ValueError('hole must be Fin (n+1)')
        return cls.of(n + 1, tuple(i if i < hole else i + 1 for i in range(n)))

    @classmethod
    def left_sum(cls, n: int, m: int) -> 'FinEmbedding':
        if not natural(n) or not natural(m):
            raise ValueError('both cardinalities must be Nat')
        return cls.of(n + m, tuple(range(n)))

    @classmethod
    def right_sum(cls, n: int, m: int) -> 'FinEmbedding':
        if not natural(n) or not natural(m):
            raise ValueError('both cardinalities must be Nat')
        return cls.of(n + m, tuple(range(n, n + m)))

    def compose(self, later: 'FinEmbedding') -> 'FinEmbedding':
        if self.codomain != later.domain:
            raise ValueError('incompatible embedding bounds')
        return FinEmbedding(self.injection.compose(later.injection))

    def lift(self) -> 'FinEmbedding':
        """Γ▷A head-binder lifting; typing still requires separate validation."""
        return FinEmbedding.of(self.codomain + 1, (0,) + tuple(y + 1 for y in self.images))

    def apply(self, index: int) -> int:
        return self.injection.apply(index)

    def range_set(self) -> frozenset[int]:
        return frozenset(self.images)

    def omitted(self) -> frozenset[int]:
        return frozenset(range(self.codomain)) - self.range_set()

    def contains(self, y: int) -> bool:
        if type(y) is not int or not 0 <= y < self.codomain:
            raise ValueError('image query outside Fin m')
        return y in self.range_set()

    def inverse_on_image(self, y: int) -> Optional[int]:
        if type(y) is not int or not 0 <= y < self.codomain:
            raise ValueError('inverse input outside Fin m')
        return self.injection.inverse_on_image().images[y]

    def inverse_bijection(self) -> 'FinEmbedding':
        """Total inverse only when *finite* surjectivity has been checked."""
        if self.domain != self.codomain or self.omitted():
            raise ValueError('no total inverse over the entire codomain')
        inverse = self.injection.inverse_on_image().images
        assert all(x is not None for x in inverse)
        return FinEmbedding.of(self.domain, tuple(inverse))

    def to_range_equivalence(self) -> 'FiniteRangeEquivalence':
        """Every injection is a bijection onto its *actual finite range*."""
        sorted_range = tuple(sorted(self.range_set()))
        positions = {value: pos for pos, value in enumerate(sorted_range)}
        return FiniteRangeEquivalence(sorted_range, tuple(positions[y] for y in self.images))


@dataclass(frozen=True)
class FiniteRangeEquivalence:
    """α ≃ range(f) by finite enumeration; sorted range supplies Fin n."""
    range_values: tuple[int, ...]
    forward: tuple[int, ...]

    def __post_init__(self) -> None:
        if type(self.range_values) is not tuple or type(self.forward) is not tuple:
            raise ValueError('immutable finite range expected')
        if tuple(sorted(set(self.range_values))) != self.range_values:
            raise ValueError('noncanonical range order')
        if len(self.forward) != len(self.range_values):
            raise ValueError('equivalence has unequal finite cardinalities')
        if set(self.forward) != set(range(len(self.forward))):
            raise ValueError('range-index map is not a permutation')

    def inverse(self) -> tuple[int, ...]:
        return FinEmbedding.of(len(self.forward), self.forward).inverse_bijection().images

    def original_image(self, index: int) -> int:
        if type(index) is not int or not 0 <= index < len(self.forward):
            raise ValueError('index outside finite domain')
        return self.range_values[self.forward[index]]


def all_finite_embeddings(n: int, m: int):
    """Oracle generator; bounded enumeration intended for small finite tests."""
    if not natural(n) or not natural(m):
        raise ValueError('bounds must be Nat')
    if n > m:
        return
    for selected in permutations(range(m), n):
        yield FinEmbedding.of(m, selected)


def missing_image_strict_cardinality(emb: FinEmbedding, omitted_y: int) -> bool:
    """Finite consequence: y absent from image ⇒ n < m."""
    if type(omitted_y) is not int or not 0 <= omitted_y < emb.codomain:
        raise ValueError('y outside finite codomain')
    if emb.contains(omitted_y):
        raise ValueError('witness is present in the image')
    return emb.domain < emb.codomain
