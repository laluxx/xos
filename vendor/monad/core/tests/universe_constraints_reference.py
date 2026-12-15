"""Independent executable universe *conversion* reference, not a proof issuer.

Rigid parameters range over all natural numbers. Flexible metavariables must
be instantiated explicitly; there is no heuristic assignment, no imax/Prop,
and no automatic universe collapse. Normalization reuses Cycle 19's canonical
max-plus algebra rather than inventing another incompatible representation.
"""
from __future__ import annotations

from dataclasses import dataclass
from enum import Enum
import unicodedata
from collections.abc import Mapping, Sequence
from universe_levels_reference import (
    Zero, Parameter, Successor, Maximum, Level, NormalLevel, normal, evaluate,
)


@dataclass(frozen=True)
class Meta:
    identifier: int


LevelTerm = Level | Meta


@dataclass(frozen=True)
class Constraint:
    kind: str  # == (conversion) or <= (cumulative/order side condition)
    left: LevelTerm
    right: LevelTerm


class Status(Enum):
    SOLVED = 'SOLVED'
    REJECTED = 'REJECTED'
    UNKNOWN = 'UNKNOWN'


@dataclass(frozen=True)
class Decision:
    status: Status
    reason: str


class Pending(Exception):
    """Unsolved metavariable, cyclic substitution or depleted work budget."""


class Invalid(Exception):
    """Malformed term, parameter name, assignment or constraint."""


class Fuel:
    def __init__(self, steps: int):
        if type(steps) is not int or steps < 0:
            raise Invalid('fuel must be a nonnegative integer')
        self.steps = steps

    def consume(self) -> None:
        if self.steps == 0:
            raise Pending('resource bound exhausted')
        self.steps -= 1


def close(level: LevelTerm, assignments: Mapping[int, LevelTerm], fuel: Fuel,
          active: frozenset[int] = frozenset()) -> Level:
    """Instantiate flexible holes, preserving rigid parameters and syntax."""
    fuel.consume()
    if isinstance(level, Meta):
        if type(level.identifier) is not int or level.identifier < 0:
            raise Invalid('malformed universe metavariable')
        if level.identifier in active:
            raise Pending('cyclic universe assignment')
        if level.identifier not in assignments:
            raise Pending('unresolved universe metavariable')
        return close(assignments[level.identifier], assignments, fuel,
                     active | {level.identifier})
    if isinstance(level, Zero):
        return level
    if isinstance(level, Parameter):
        if (not isinstance(level.name, str) or not level.name
                or unicodedata.normalize('NFC', level.name) != level.name):
            raise Invalid('parameter names must be nonempty NFC identifiers')
        return level
    if isinstance(level, Successor):
        return Successor(close(level.inner, assignments, fuel, active))
    if isinstance(level, Maximum):
        return Maximum(close(level.left, assignments, fuel, active),
                       close(level.right, assignments, fuel, active))
    raise Invalid('unknown level constructor')


def rigid_leq(a: NormalLevel, b: NormalLevel) -> bool:
    """∀ρ : Parameters → ℕ, ⟦a⟧ρ ≤ ⟦b⟧ρ (exact, not bounded sampling).

    Necessary/sufficient: at the zero valuation, a ≤ b; and every positive
    slope-1 monomial u+k in a is pointwise dominated by u+j (j ≥ k) in b.
    Other variables and a high constant C can never dominate u+k as u→∞.
    """
    zero_a = max([a.constant, *(offset for _, offset in a.parameters)])
    zero_b = max([b.constant, *(offset for _, offset in b.parameters)])
    rhs = dict(b.parameters)
    return (zero_a <= zero_b
            and all(name in rhs and k <= rhs[name] for name, k in a.parameters))


def rigid_equal(a: NormalLevel, b: NormalLevel) -> bool:
    return rigid_leq(a, b) and rigid_leq(b, a)


def judge(constraint: Constraint, assignments: Mapping[int, LevelTerm] | None = None,
          *, fuel: int = 10_000) -> Decision:
    """Decide only universally valid rigid comparisons after explicit closure.

    REJECTED means the rigid constraint is false for some assignment. UNKNOWN
    means this algorithm cannot decide yet. Neither status is a theorem.
    """
    try:
        budget = Fuel(fuel)
        if not isinstance(constraint, Constraint) or constraint.kind not in ('==', '<='):
            raise Invalid('unknown universe constraint')
        if assignments is None:
            assignments = {}
        if not isinstance(assignments, Mapping):
            raise Invalid('assignments must be a mapping')
        for key in assignments:
            if type(key) is not int or key < 0:
                raise Invalid('invalid metavariable identifier')
        left = normal(close(constraint.left, assignments, budget))
        right = normal(close(constraint.right, assignments, budget))
        satisfied = (rigid_equal(left, right) if constraint.kind == '=='
                     else rigid_leq(left, right))
        return Decision(Status.SOLVED if satisfied else Status.REJECTED,
                        'rigid max-plus comparison rechecked')
    except Pending as exc:
        return Decision(Status.UNKNOWN, str(exc))
    except (Invalid, TypeError, ValueError, RecursionError) as exc:
        return Decision(Status.REJECTED, f'ill-formed: {exc}')


def judge_all(constraints: Sequence[Constraint],
              assignments: Mapping[int, LevelTerm] | None = None,
              *, fuel: int = 10_000) -> Decision:
    """Conjunction: a known violation wins; otherwise unresolved stays UNKNOWN."""
    if not isinstance(constraints, (list, tuple)):
        return Decision(Status.REJECTED, 'invalid constraint spine')
    saw_unknown = False
    for constraint in constraints:
        result = judge(constraint, assignments, fuel=fuel)
        if result.status is Status.REJECTED:
            return result
        if result.status is Status.UNKNOWN:
            saw_unknown = True
    return Decision(Status.UNKNOWN if saw_unknown else Status.SOLVED,
                    'some level constraints are unresolved' if saw_unknown else
                    'every rigid universe constraint holds')
