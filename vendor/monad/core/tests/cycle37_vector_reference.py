"""Independent snapshot-based finite-injection synthesis reference.

Every input image is read exactly once; collisions fail at the puncture.
A successful output is a structural Cons tree, never a proof issued by Python.
"""
from __future__ import annotations
from dataclasses import dataclass
from typing import Callable
from finite_injection_synthesis_reference import cons, identity, compose, skip


@dataclass(frozen=True)
class Result:
    status: str
    witness: object | None
    images: tuple[int, ...]


def puncture(hole: int, rest: tuple[int, ...], bound: int) -> tuple[int, ...] | None:
    """Inverse of skip(hole) on all the remaining values; no fallback."""
    if type(hole) is not int or not 0 <= hole < bound:
        raise ValueError('out of range hole')
    answer = []
    for x in rest:
        if type(x) is not int or not 0 <= x < bound:
            raise ValueError('out of range image')
        if x == hole:
            return None
        answer.append(x if x < hole else x-1)
    return tuple(answer)


def reify_images(images: tuple[int, ...], bound: int) -> Result:
    if type(bound) is not int or bound < 0 or type(images) is not tuple:
        return Result('REJECTED', None, ())
    if any(type(x) is not int or x < 0 or x >= bound for x in images):
        return Result('REJECTED', None, images)
    if len(images) > bound:
        return Result('REJECTED', None, images)

    def empty(m):
        witness = identity(0)
        for k in range(m):
            witness = compose(witness, skip(k, k))
        return witness

    def descend(xs, m):
        if not xs:
            return empty(m)
        if m == 0:  # no head can inhabit Fin 0
            return None
        h, rest = xs[0], xs[1:]
        residual = puncture(h, rest, m)
        if residual is None:
            return None
        tail = descend(residual, m - 1)
        return None if tail is None else cons(h, tail)

    witness = descend(images, bound)
    if witness is None:
        return Result('REJECTED', None, images)
    # Defensive denotational comparison, with no new reads of input f.
    if witness.image != images:
        return Result('REJECTED', None, images)
    return Result('FOUND', witness, images)


def snapshot_and_reify(n: int, m: int, f: Callable[[int], int]) -> Result:
    if type(n) is not int or type(m) is not int or n < 0 or m < 0 or n > m:
        return Result('REJECTED', None, ())
    images = tuple(f(i) for i in range(n))
    return reify_images(images, m)
