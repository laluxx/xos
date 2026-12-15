import itertools
import random
import unittest

from finite_injections_reference import PartialMap
from finite_embeddings_reference import (
    FinEmbedding, FiniteRangeEquivalence, all_finite_embeddings,
    finite_map, finite_surjective, finite_bijective,
    independent_surjective, finite_pigeonhole,
    missing_image_strict_cardinality,
)


class FiniteEmbeddingsTests(unittest.TestCase):
    def test_identity_zero_and_nonzero(self):
        for n in range(10):
            e = FinEmbedding.identity(n)
            self.assertEqual(e.images, tuple(range(n)))
            self.assertEqual(e.inverse_bijection(), e)

    def test_shift_and_weaken_distinct(self):
        for n in range(8):
            self.assertEqual(FinEmbedding.weakening(n).images, tuple(range(n)))
            self.assertEqual(FinEmbedding.shift(n).images, tuple(range(1, n + 1)))
            if n:
                self.assertEqual(FinEmbedding.shift(n).omitted(), frozenset((0,)))
                self.assertEqual(FinEmbedding.weakening(n).omitted(), frozenset((n,)))

    def test_skip_exhaustive_hole(self):
        for n in range(9):
            for hole in range(n + 1):
                e = FinEmbedding.skip(n, hole)
                self.assertEqual(e.omitted(), frozenset((hole,)))
                self.assertEqual(e.images, tuple(i for i in range(n + 1) if i != hole))
                self.assertEqual(e.inverse_on_image(hole), None)
                for i, image in enumerate(e.images):
                    self.assertEqual(e.inverse_on_image(image), i)

    def test_skip_endpoints_are_weaken_and_shift(self):
        for n in range(9):
            self.assertEqual(FinEmbedding.skip(n, 0), FinEmbedding.shift(n))
            self.assertEqual(FinEmbedding.skip(n, n), FinEmbedding.weakening(n))

    def test_sum_disjointness(self):
        for n in range(7):
            for m in range(7):
                a = FinEmbedding.left_sum(n, m)
                b = FinEmbedding.right_sum(n, m)
                self.assertFalse(a.range_set() & b.range_set())
                self.assertEqual(a.range_set() | b.range_set(), frozenset(range(n + m)))

    def test_lift_preserves_embedding(self):
        for n in range(5):
            for m in range(n, 5):
                for e in all_finite_embeddings(n, m):
                    lifted = e.lift()
                    self.assertEqual(lifted.domain, n + 1)
                    self.assertEqual(lifted.codomain, m + 1)
                    self.assertEqual(lifted.apply(0), 0)
                    self.assertEqual(lifted.images[1:], tuple(x + 1 for x in e.images))

    def test_lift_composition(self):
        f = FinEmbedding.of(4, (3, 1))
        g = FinEmbedding.of(5, (1, 4, 0, 2))
        self.assertEqual(f.compose(g).lift(), f.lift().compose(g.lift()))

    def test_composition_associative_and_unit(self):
        a = FinEmbedding.of(3, (2, 0))
        b = FinEmbedding.of(4, (3, 1, 0))
        c = FinEmbedding.of(5, (4, 0, 2, 1))
        self.assertEqual(a.compose(b).compose(c), a.compose(b.compose(c)))
        self.assertEqual(FinEmbedding.identity(a.domain).compose(a), a)
        self.assertEqual(a.compose(FinEmbedding.identity(a.codomain)), a)

    def test_enumerated_injections_count_falling_factorial(self):
        import math
        for n in range(5):
            for m in range(5):
                collected = list(all_finite_embeddings(n, m))
                expected = math.factorial(m) // math.factorial(m - n) if n <= m else 0
                self.assertEqual(len(collected), expected)

    def test_pigeonhole_exact_iff(self):
        for n in range(9):
            for m in range(9):
                self.assertEqual(finite_pigeonhole(n, m), n <= m)
                if n <= 4 and m <= 4:
                    self.assertEqual(bool(list(all_finite_embeddings(n, m))), n <= m)

    def test_cardinality_image_and_strict_missing(self):
        for n in range(5):
            for m in range(n, 6):
                for emb in all_finite_embeddings(n, m):
                    self.assertEqual(len(emb.range_set()), n)
                    self.assertEqual(len(emb.omitted()), m - n)
                    for y in emb.omitted():
                        self.assertTrue(missing_image_strict_cardinality(emb, y))

    def test_bijection_only_has_total_inverse(self):
        for n in range(6):
            for e in all_finite_embeddings(n, n):
                inv = e.inverse_bijection()
                self.assertEqual(e.compose(inv), FinEmbedding.identity(n))
                self.assertEqual(inv.compose(e), FinEmbedding.identity(n))
                break
        with self.assertRaises(ValueError):
            FinEmbedding.of(3, (2, 0)).inverse_bijection()

    def test_empty_injection_not_global_inverse(self):
        e = FinEmbedding.of(4, ())
        self.assertEqual(e.omitted(), frozenset(range(4)))
        with self.assertRaises(ValueError): e.inverse_bijection()

    def test_equivalence_onto_exact_range(self):
        rng = random.Random(30030)
        for _ in range(125):
            n, m = sorted((rng.randrange(0, 9), rng.randrange(0, 9)))
            images = tuple(rng.sample(range(m), n))
            e = FinEmbedding.of(m, images)
            equiv = e.to_range_equivalence()
            self.assertEqual(equiv.original_image(0), e.apply(0)) if n else None
            self.assertEqual(equiv.range_values, tuple(sorted(images)))
            self.assertEqual(tuple(equiv.original_image(i) for i in range(n)), images)
            self.assertEqual(tuple(equiv.forward[i] for i in equiv.inverse()), tuple(range(n)))

    def test_surjective_not_injective(self):
        p = finite_map(2, (0, 1, 1))
        self.assertTrue(finite_surjective(p))
        self.assertFalse(finite_bijective(p))

    def test_injective_not_surjective(self):
        p = finite_map(3, (0, 2))
        self.assertFalse(finite_surjective(p))
        self.assertFalse(finite_bijective(p))

    def test_surjectivity_matches_independent_oracle(self):
        for n in range(5):
            for m in range(5):
                for tup in itertools.product(range(m), repeat=n):
                    p = finite_map(m, tup)
                    self.assertEqual(finite_surjective(p), independent_surjective(p))
                    self.assertEqual(finite_bijective(p), p.injective() and p.total() and finite_surjective(p))

    def test_empty_codomain_surjective_vacuity(self):
        self.assertTrue(finite_surjective(finite_map(0, ())))
        self.assertTrue(finite_bijective(finite_map(0, ())))
        self.assertFalse(finite_surjective(finite_map(2, ())))

    def test_partial_map_not_surjection(self):
        with self.assertRaises(ValueError): finite_surjective(PartialMap(2, (None, 0)))

    def test_malformed_indices_rejected(self):
        for bad in (-1, True, 2.0, '2'):
            with self.assertRaises(ValueError): FinEmbedding.skip(3, bad)
            with self.assertRaises(ValueError): finite_pigeonhole(bad, 3)
        with self.assertRaises(ValueError): FinEmbedding.skip(2, 3)
        with self.assertRaises(ValueError): FinEmbedding.of(2, (1, 1))
        with self.assertRaises(ValueError): FinEmbedding.of(0, (0,))
        with self.assertRaises(ValueError): FinEmbedding.identity(-1)
        with self.assertRaises(ValueError): FinEmbedding.identity(1).inverse_on_image(1)
        with self.assertRaises(ValueError): FinEmbedding.identity(1).contains(True)

    def test_range_equivalence_rejects_forged_evidence(self):
        for args in (((2, 1), (0, 1)), ((0, 1), (0, 0)), ((0,), (0, 1))):
            with self.assertRaises(ValueError): FiniteRangeEquivalence(*args)

    def test_missing_witness_is_rejected(self):
        e = FinEmbedding.of(3, (0, 2))
        with self.assertRaises(ValueError): missing_image_strict_cardinality(e, 0)
        with self.assertRaises(ValueError): missing_image_strict_cardinality(e, 3)


if __name__ == '__main__':
    unittest.main()
