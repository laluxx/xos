"""Cycle 127 independent executable reference model for exact J replay.

This is NOT a Monad parser/interpreter and can confer NO Monad kernel authority.
It independently interprets a bounded groupoid model of the two-binder
context and checks an opaque raw replay transcript for exact reconstruction.

The model deliberately admits multiple distinct loops at the same object;
requiring an arbitrary p:x=t to equal refl is rejected.  The only permitted
source inverse is a J-derived dependent Sigma path whose proof component is
transported in its genuine changing fibre.
"""
from __future__ import annotations

from dataclasses import dataclass, replace
from enum import Enum
from itertools import product
import random
import unittest

SEED = 1272016


@dataclass(frozen=True)
class Arrow:
    start: int
    end: int
    winding: int


class Groupoid:
    """Connected finite groupoid, automorphism groups Z/kZ.

    Distinct loops deliberately remain distinct, including for k>1.
    Every component of an equality path must be transported by an arrow;
    a checker that silently assumes all proofs are refl fails this model.
    """
    def __init__(self, objects: int, loops: int):
        if objects < 1 or loops < 1:
            raise ValueError('positive finite carrier and loop group required')
        self.objects, self.loops = objects, loops

    def arrow(self, source: int, target: int, winding: int) -> Arrow:
        if source not in range(self.objects) or target not in range(self.objects):
            raise TypeError('out-of-carrier endpoint')
        return Arrow(source, target, winding % self.loops)

    def id(self, a: int) -> Arrow:
        return self.arrow(a, a, 0)

    def inverse(self, p: Arrow) -> Arrow:
        return self.arrow(p.end, p.start, -p.winding)

    def compose(self, first: Arrow, second: Arrow) -> Arrow:
        if first.end != second.start:
            raise TypeError('invalid dependent path composition')
        return self.arrow(first.start, second.end, first.winding + second.winding)


@dataclass(frozen=True)
class Point:
    x: int
    proof: Arrow


def point(g: Groupoid, t: int, x: int, proof: Arrow) -> Point:
    if (proof.start, proof.end) != (x, t):
        raise TypeError('source requires p : x ≡ t')
    g.arrow(x, t, proof.winding)
    return Point(x, proof)


def centre(g: Groupoid, t: int) -> Point:
    return point(g, t, t, g.id(t))


def transport_fibre(g: Groupoid, t: int, q: Arrow, p: Arrow) -> Arrow:
    """For q:a→b, transport of p:a→t is p ∘ q⁻¹ : b→t."""
    if q.start != p.start or p.end != t:
        raise TypeError('wrong family/endpoint of transported proof')
    return g.compose(g.inverse(q), p)


def j_singleton_path(g: Groupoid, t: int, target: Point) -> Arrow:
    """Centre(t) -> (x,p), with inverse p as value-coordinate path."""
    point(g, t, target.x, target.proof)
    q = g.inverse(target.proof)
    if transport_fibre(g, t, q, g.id(t)) != target.proof:
        raise ValueError('the full dependent Sigma path did not close')
    return q


def compose_transport(g: Groupoid, t: int, point_: Point) -> tuple[Arrow, Arrow]:
    q = j_singleton_path(g, t, point_)
    return q, transport_fibre(g, t, q, g.id(t))


@dataclass(frozen=True)
class Entry:
    name: str
    universe: int
    value: int


@dataclass(frozen=True)
class Prefix:
    retained: tuple[Entry, ...]
    t: int
    objects: int
    loops: int

    @property
    def n(self) -> int:
        return len(self.retained)

    def groupoid(self) -> Groupoid:
        return Groupoid(self.objects, self.loops)

    def wellformed(self) -> bool:
        return (
            self.objects > 0 and self.loops > 0 and
            0 <= self.t < self.objects and
            all(x.universe >= 0 and x.name for x in self.retained)
        )


@dataclass(frozen=True)
class FibreMember:
    gamma: tuple[int, ...]
    x: int
    p: Arrow


def source_member(prefix: Prefix, gamma: tuple[int, ...], x: int, p: Arrow) -> FibreMember:
    if not prefix.wellformed() or len(gamma) != prefix.n:
        raise TypeError('original context is not well formed')
    point(prefix.groupoid(), prefix.t, x, p)
    return FibreMember(gamma, x, p)


def contraction(prefix: Prefix, member: FibreMember) -> tuple[int, ...]:
    source_member(prefix, member.gamma, member.x, member.p)
    return member.gamma


def expansion(prefix: Prefix, gamma: tuple[int, ...]) -> FibreMember:
    if len(gamma) != prefix.n:
        raise TypeError('retained context arity mismatch')
    return source_member(prefix, gamma, prefix.t, prefix.groupoid().id(prefix.t))


def source_homotopy(prefix: Prefix, s: FibreMember) -> Arrow:
    source_member(prefix, s.gamma, s.x, s.p)
    return j_singleton_path(prefix.groupoid(), prefix.t, Point(s.x, s.p))


# This symbolic transcript grammar is a MODEL-ONLY transport protocol. It is
# intentionally not a duplicate of Monad's SCExpr or the trusted kernel.
@dataclass(frozen=True)
class Node:
    name: str
    args: tuple[object, ...] = ()


def N(name: str, *args: object) -> Node:
    return Node(name, tuple(args))


def canonical_claim(prefix: Prefix, dependent: bool = True) -> 'Claim':
    n = prefix.n
    C = N('C', 'dependent-x-p' if dependent else 'constant', n)
    base = N('base', 'J-at-refl' if dependent else 'unit', prefix.t)
    source = N('extend', N('extend', N('Γ', prefix.retained), N('A', n)),
               N('Id', N('var', 0), N('weaken', N('t', prefix.t))))
    collapse = N('sub', (N('refl', prefix.t), N('t', prefix.t)) +
                 tuple(N('var', i) for i in range(n)))
    expansion = N('sub', tuple(N('var', i+2) for i in range(n)))
    law = N('Id', N('Σ', 'x', 'p:x=t'), N('centre', prefix.t),
            N('member', N('var', 1), N('var', 0)))
    motive = N('J-motive', N('y', 1), N('q', 0), 'Sigma-pair-path', prefix.t)
    witness = N('J', 'anchor=x', 'endpoint=t', motive, 'branch=refl')
    transport = N('J', 'anchor=centre', 'endpoint=member',
                  N('motive', C, 'fst member', 'snd member'), base, witness)
    return Claim(prefix, source, collapse, expansion, law, witness, transport, C, base)


@dataclass(frozen=True)
class Claim:
    prefix: Prefix
    source: Node
    collapse: Node
    expand: Node
    law: Node
    J: Node
    transport: Node
    continuation: Node
    base: Node


class Error(str, Enum):
    FUEL = 'fuel'
    CONTEXT = 'source'
    COLLAPSE = 'collapse'
    EXPAND = 'expand'
    LAW = 'dependent law'
    J = 'J motive'
    TRANSPORT = 'dependent transport'
    ORIGINAL = 'original context/typing'
    CONTINUATION = 'continuation typing'


@dataclass(frozen=True)
class Accepted:
    """Non-authoritative semantic model result, NEVER a Monad receipt."""
    prefix: Prefix
    source_inverse_witness: Arrow


def replay(prefix: Prefix, claim: Claim, fuel: int, *, example: FibreMember | None = None):
    """Reconstruct all fields; the claim never supplies proof authority.

    Ordering intentionally parallels the Monad replay checker: exact raw
    identity first; only then the original context, J, and continuation.
    """
    if fuel < 2:
        return Error.FUEL
    if not prefix.wellformed() or prefix != claim.prefix:
        return Error.ORIGINAL
    canonical = canonical_claim(prefix,
        dependent=(claim.continuation == N('C', 'dependent-x-p', prefix.n)))
    for attr, failure in (
        ('source', Error.CONTEXT), ('collapse', Error.COLLAPSE),
        ('expand', Error.EXPAND), ('law', Error.LAW), ('J', Error.J),
        ('transport', Error.TRANSPORT),
    ):
        if getattr(claim, attr) != getattr(canonical, attr):
            return failure
    if claim.continuation != canonical.continuation or claim.base != canonical.base:
        return Error.CONTINUATION
    g = prefix.groupoid()
    example = example or expansion(prefix, tuple(x.value for x in prefix.retained))
    try:
        q = source_homotopy(prefix, example)
        if transport_fibre(g, prefix.t, q, g.id(prefix.t)) != example.p:
            return Error.TRANSPORT
        if contraction(prefix, expansion(prefix, example.gamma)) != example.gamma:
            return Error.COLLAPSE
        return Accepted(prefix, q)
    except (TypeError, ValueError):
        return Error.ORIGINAL


def all_or_nothing(prefix: Prefix, claims: list[Claim], fuel: int) -> bool:
    return bool(claims) and all(isinstance(replay(prefix, c, fuel), Accepted) for c in claims)


class ReplayModelTests(unittest.TestCase):
    def setUp(self):
        self.prefix = Prefix((Entry('A', 1, 2), Entry('t', 0, 7)), 2, 5, 13)
        self.claim = canonical_claim(self.prefix)

    def test_correct_raw_claim_reconstructed(self):
        self.assertIsInstance(replay(self.prefix, self.claim, 100), Accepted)

    def test_constant_continuation(self):
        self.assertIsInstance(replay(self.prefix, canonical_claim(self.prefix, False), 100), Accepted)

    def test_budget_zero(self):
        self.assertEqual(replay(self.prefix, self.claim, 0), Error.FUEL)

    def test_budget_insufficient(self):
        self.assertEqual(replay(self.prefix, self.claim, 1), Error.FUEL)

    def test_wrong_source_binder(self):
        self.assertEqual(replay(self.prefix, replace(self.claim, source=N('fixed-loop')), 100), Error.CONTEXT)

    def test_swapped_source_binders(self):
        self.assertEqual(replay(self.prefix, replace(self.claim, source=N('swap', self.claim.source)), 100), Error.CONTEXT)

    def test_wrong_collapse_proof_image(self):
        bad = N('sub', (N('refl-of-wrong-carrier'), N('t', 2)))
        self.assertEqual(replay(self.prefix, replace(self.claim, collapse=bad), 100), Error.COLLAPSE)

    def test_wrong_collapse_syntactically_same_arity(self):
        elems = self.claim.collapse.args[0]
        bad = N('sub', (N('var', 0),) + elems[1:])
        self.assertEqual(replay(self.prefix, replace(self.claim, collapse=bad), 100), Error.COLLAPSE)

    def test_wrong_expansion_weaken_count(self):
        bad = N('sub', tuple(N('var', i+1) for i in range(self.prefix.n)))
        self.assertEqual(replay(self.prefix, replace(self.claim, expand=bad), 100), Error.EXPAND)

    def test_wrong_law_fibre(self):
        self.assertEqual(replay(self.prefix, replace(self.claim, law=N('Id', 'flat-proof')), 100), Error.LAW)

    def test_wrong_J_motive(self):
        self.assertEqual(replay(self.prefix, replace(self.claim, J=N('refl')), 100), Error.J)

    def test_wrong_J_orientation(self):
        self.assertEqual(replay(self.prefix, replace(self.claim, J=N('sym', self.claim.J)), 100), Error.J)

    def test_wrong_continuation_transport(self):
        self.assertEqual(replay(self.prefix, replace(self.claim, transport=N('refl')), 100), Error.TRANSPORT)

    def test_wrong_continuation_base(self):
        self.assertEqual(replay(self.prefix, replace(self.claim, base=N('wrong-base')), 100), Error.CONTINUATION)

    def test_mismatched_original_prefix_rejected(self):
        other = replace(self.prefix, t=1)
        self.assertEqual(replay(other, self.claim, 100), Error.ORIGINAL)

    def test_wrong_universe_rejected(self):
        other = replace(self.prefix, retained=(Entry('A', -1, 2),))
        self.assertEqual(replay(other, canonical_claim(other), 100), Error.ORIGINAL)

    def test_impossible_endpoint_rejected(self):
        g = self.prefix.groupoid()
        with self.assertRaises(TypeError):
            source_member(self.prefix, (2, 7), 1, g.arrow(2, 1, 3))

    def test_wrong_gamma_arity_rejected(self):
        with self.assertRaises(TypeError):
            expansion(self.prefix, (99,))

    def test_late_bad_claim_rolls_back_whole_batch(self):
        altered = replace(self.claim, J=N('dummy-refl'))
        self.assertFalse(all_or_nothing(self.prefix, [self.claim, altered], 100))

    def test_late_good_claim_passes_whole_batch(self):
        self.assertTrue(all_or_nothing(self.prefix, [self.claim, self.claim], 100))

    def test_zero_budget_batch_fails_closed(self):
        self.assertFalse(all_or_nothing(self.prefix, [self.claim], 0))

    def test_non_uip_loops_remain_distinct(self):
        g = Groupoid(2, 11)
        self.assertEqual(len({g.arrow(0, 0, i) for i in range(11)}), 11)
        self.assertNotEqual(g.arrow(0, 0, 3), g.id(0))

    def test_k_refl_shortcut_is_invalid(self):
        g = Groupoid(2, 11)
        p = g.arrow(0, 0, 3)
        s = point(g, 0, 0, p)
        self.assertNotEqual(transport_fibre(g, 0, g.id(0), g.id(0)), p)
        self.assertEqual(transport_fibre(g, 0, j_singleton_path(g, 0, s), g.id(0)), p)

    def test_dependent_transport_uses_full_proof_coordinate(self):
        for size in (2, 3, 5):
            g = Groupoid(size, 17)
            for t, x, winding in product(range(size), range(size), range(17)):
                s = point(g, t, x, g.arrow(x, t, winding))
                q, transported = compose_transport(g, t, s)
                self.assertEqual(transported, s.proof)
                self.assertEqual(q, g.inverse(s.proof))

    def test_1000_nontrivial_exact_raw_claims(self):
        r = random.Random(SEED)
        for _ in range(1000):
            size, loops = r.randrange(1, 10), r.randrange(2, 40)
            n = r.randrange(0, 6)
            t = r.randrange(size)
            prefix = Prefix(tuple(Entry(f'v{i}', i, r.randrange(100)) for i in range(n)), t, size, loops)
            canonical = canonical_claim(prefix)
            gamma = tuple(item.value for item in prefix.retained)
            x = r.randrange(size)
            witness = prefix.groupoid().arrow(x, t, r.randrange(loops))
            example = source_member(prefix, gamma, x, witness)
            result = replay(prefix, canonical, 100, example=example)
            self.assertIsInstance(result, Accepted)
            self.assertEqual(result.source_inverse_witness, prefix.groupoid().inverse(witness))

    def test_1500_mutations_are_rejected_at_exact_phase(self):
        r = random.Random(SEED+7)
        fields = [('source', Error.CONTEXT), ('collapse', Error.COLLAPSE),
                  ('expand', Error.EXPAND), ('law', Error.LAW),
                  ('J', Error.J), ('transport', Error.TRANSPORT)]
        for i in range(1500):
            field, expected = fields[r.randrange(len(fields))]
            bad = replace(self.claim, **{field: N('altered', i, getattr(self.claim, field))})
            self.assertEqual(replay(self.prefix, bad, 100), expected)

    def test_source_homotopy_exhaustive_3000_cases(self):
        checked = 0
        for size in range(1, 7):
            for loops in (2, 3, 5, 7):
                g = Groupoid(size, loops)
                prefix = Prefix((), 0, size, loops)
                for x, w in product(range(size), range(loops)):
                    s = source_member(prefix, (), x, g.arrow(x, 0, w))
                    q = source_homotopy(prefix, s)
                    self.assertEqual(transport_fibre(g, 0, q, g.id(0)), s.p)
                    checked += 1
        self.assertGreaterEqual(checked, 300)


if __name__ == '__main__':
    unittest.main()
