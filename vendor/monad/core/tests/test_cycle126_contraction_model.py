"""Cycle 126: independent non-UIP finite-groupoid solution-map model.

Models mathematical context equivalence, NOT Monad source interpretation.
A connected groupoid with multiple loop arrows gives a useful adversarial
countermodel to UIP: there are k distinct p : x = x when k > 1.
The contraction is not obtained by forcing p to be `refl`; it uses p^-1
in the total space of Σ(x:A).Id(x,t).

Run: python3 -B -m unittest discover -s core/tests -p 'test_cycle126*.py' -v
"""
from __future__ import annotations
import itertools
import random
import unittest
from dataclasses import dataclass

SEED = 1262016


@dataclass(frozen=True)
class Path:
    start: int
    end: int
    label: int


class Groupoid:
    def __init__(self, objects: int, loops: int) -> None:
        assert objects >= 1 and loops >= 1
        self.objects = objects
        self.loops = loops

    def arrow(self, a: int, b: int, label: int) -> Path:
        assert 0 <= a < self.objects and 0 <= b < self.objects
        assert 0 <= label < self.loops
        return Path(a, b, label)

    def identity(self, a: int) -> Path:
        return self.arrow(a, a, 0)

    def inverse(self, p: Path) -> Path:
        return self.arrow(p.end, p.start, -p.label % self.loops)

    def then(self, p: Path, q: Path) -> Path:
        """p : a→b; q : b→c, additive groupoid composition."""
        if p.end != q.start:
            raise TypeError("noncomposable identity paths")
        return self.arrow(p.start, q.end, (p.label + q.label) % self.loops)

    def eq(self, p: Path, q: Path) -> bool:
        return p == q


@dataclass(frozen=True)
class Singleton:
    """A point of Σ(x:A).Id(x,t). The proof coordinate is retained."""
    x: int
    proof: Path


def centre(g: Groupoid, t: int) -> Singleton:
    return Singleton(t, g.identity(t))


def member(g: Groupoid, t: int, x: int, p: Path) -> Singleton:
    if p.start != x or p.end != t:
        raise TypeError("wrong identity fibre or orientation")
    return Singleton(x, p)


def contract(g: Groupoid, t: int, s: Singleton) -> Path:
    """The underlying first-coordinate path of J's Σ-pair homotopy."""
    member(g, t, s.x, s.proof)
    return g.inverse(s.proof)


def transport_proof(g: Groupoid, t: int, old: Path, q: Path) -> Path:
    """Transport Id(x,t) along q : x→y is old ∘ q^-1 : y→t."""
    if old.start != q.start or old.end != t:
        raise TypeError("wrong source proof fibre")
    return g.then(g.inverse(q), old)


def sigma_path_correct(g: Groupoid, t: int, s: Singleton, q: Path) -> bool:
    """A true dependent Σ path requires both value AND fibre transport."""
    initial = centre(g, t)
    return (
        q.start == initial.x
        and q.end == s.x
        and transport_proof(g, t, initial.proof, q) == s.proof
    )


def source_point(gamma: int, x: int, p: Path) -> tuple[int, Singleton]:
    return gamma, Singleton(x, p)


def collapse(s: tuple[int, Singleton]) -> int:
    return s[0]


def expand(g: Groupoid, gamma: int, t_of: dict[int, int]) -> tuple[int, Singleton]:
    return gamma, centre(g, t_of[gamma])


def source_path(g: Groupoid, s: tuple[int, Singleton], t_of: dict[int, int]):
    """Γ coordinate is reflexive; Σ coordinate uses genuine J contraction."""
    gamma, fibre = s
    p = contract(g, t_of[gamma], fibre)
    assert sigma_path_correct(g, t_of[gamma], fibre, p)
    return gamma, p


def dependent_goal_transport(
    g: Groupoid, t: int, point: Singleton, witness: tuple[int, Path],
) -> tuple[int, Path, Path]:
    """A concrete proof-dependent continuation: returns witness + transport.

    `witness[1]` is an arrow of the centre fibre. Carry it along the
    contraction path; the resulting arrow must inhabit point's fibre.
    There is no quotient by proof irrelevance here.
    """
    base_x, base_proof = witness
    if base_x != t or base_proof != g.identity(t):
        raise TypeError("canonical source continuation has wrong fibre")
    q = contract(g, t, point)
    return point.x, transport_proof(g, t, base_proof, q), q


class SingletonContractionModel(unittest.TestCase):
    def test_groupoid_is_non_uip(self):
        for k in (2, 3, 5, 11):
            g = Groupoid(2, k)
            self.assertEqual(len({g.arrow(0, 0, i) for i in range(k)}), k)
            self.assertNotEqual(g.arrow(0, 0, 1), g.identity(0))

    def test_every_finite_singleton_is_contractible_with_dependent_proof(self):
        cases = 0
        for objects, loops in itertools.product(range(1, 7), (1, 2, 3, 4, 7)):
            g = Groupoid(objects, loops)
            for t, x, i in itertools.product(range(objects), range(objects), range(loops)):
                point = member(g, t, x, g.arrow(x, t, i))
                q = contract(g, t, point)
                self.assertTrue(sigma_path_correct(g, t, point, q))
                self.assertEqual(q, g.inverse(point.proof))
                self.assertEqual(g.then(q, point.proof), g.identity(t))
                cases += 1
        self.assertGreaterEqual(cases, 1000)

    def test_canonical_point_computes(self):
        for objects in range(1, 10):
            for loops in (1, 2, 7):
                g = Groupoid(objects, loops)
                for t in range(objects):
                    self.assertEqual(contract(g, t, centre(g, t)), g.identity(t))

    def test_both_context_maps_and_laws(self):
        rng = random.Random(SEED)
        for _ in range(1500):
            objects, loops = rng.randrange(1, 10), rng.randrange(2, 25)
            g = Groupoid(objects, loops)
            gamma = rng.randrange(0, 100)
            t = rng.randrange(objects)
            t_of = {gamma: t}
            s = source_point(gamma, rng.randrange(objects), g.identity(t))
            # ensure x agrees with p's source; cannot slip an untyped proof in.
            s = source_point(gamma, s[1].x, g.arrow(s[1].x, t, rng.randrange(loops)))
            self.assertEqual(collapse(expand(g, gamma, t_of)), gamma)
            self.assertEqual(source_path(g, s, t_of)[0], gamma)
            self.assertTrue(sigma_path_correct(g, t, s[1], source_path(g, s, t_of)[1]))

    def test_wrong_orientation_is_rejected(self):
        g = Groupoid(3, 5)
        with self.assertRaises(TypeError):
            member(g, 2, 0, g.arrow(2, 0, 1))

    def test_foreign_fibre_is_rejected(self):
        g = Groupoid(3, 5)
        with self.assertRaises(TypeError):
            member(g, 2, 0, g.arrow(0, 1, 1))

    def test_later_dependent_goal_uses_both_coordinates(self):
        rng = random.Random(SEED)
        for _ in range(2000):
            g = Groupoid(6, 19)
            t, x, label = rng.randrange(6), rng.randrange(6), rng.randrange(19)
            s = member(g, t, x, g.arrow(x, t, label))
            x2, proof, q = dependent_goal_transport(g, t, s, (t, g.identity(t)))
            self.assertEqual((x2, proof), (s.x, s.proof))
            self.assertTrue(sigma_path_correct(g, t, s, q))

    def test_ignoring_proof_coordinate_is_incorrect(self):
        g = Groupoid(2, 13)
        s = member(g, 0, 0, g.arrow(0, 0, 3))
        self.assertFalse(sigma_path_correct(g, 0, s, g.identity(0)))
        self.assertTrue(sigma_path_correct(g, 0, s, g.arrow(0, 0, 10)))

    def test_transport_is_not_a_flat_list_of_refl_equalities(self):
        g = Groupoid(4, 7)
        for x, p in itertools.product(range(4), range(7)):
            s = member(g, 1, x, g.arrow(x, 1, p))
            self.assertTrue(sigma_path_correct(g, 1, s, contract(g, 1, s)))
            if p:
                # Wrong: a proof of the first-coordinate path by itself
                # does not identify its nontrivial dependent proof witness.
                self.assertFalse(sigma_path_correct(g, 1, s, g.arrow(1, x, 0)))

    def test_incorrect_transport_path_rejected(self):
        g = Groupoid(2, 5)
        s = member(g, 1, 0, g.arrow(0, 1, 3))
        self.assertFalse(sigma_path_correct(g, 1, s, g.arrow(1, 0, 0)))

    def test_wrong_canonical_goal_rejected(self):
        g = Groupoid(2, 5)
        s = member(g, 1, 0, g.arrow(0, 1, 2))
        with self.assertRaises(TypeError):
            dependent_goal_transport(g, 1, s, (0, g.identity(1)))

    def test_arbitrary_loop_cannot_be_deleted(self):
        g = Groupoid(1, 7)
        for loop in range(1, 7):
            nontrivial = g.arrow(0, 0, loop)
            self.assertNotEqual(nontrivial, g.identity(0))
            # Correct contraction keeps the original p and builds a path
            # in the Σ-fibre; it does NOT replace the fixed loop by refl.
            s = member(g, 0, 0, nontrivial)
            self.assertEqual(transport_proof(g, 0, g.identity(0), contract(g, 0, s)), nontrivial)

    def test_exhausted_budget_has_no_model_authority(self):
        # Finite search cutoffs can never turn an unresolved equality
        # into either a contradiction or an inverse equivalence proof.
        g = Groupoid(1, 7)
        for p in range(7):
            s = member(g, 0, 0, g.arrow(0, 0, p))
            self.assertEqual(contract(g, 0, s).label, -p % 7)


if __name__ == '__main__':
    unittest.main()
