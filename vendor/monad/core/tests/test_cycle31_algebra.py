"""Cycle 31: executable mathematical regression laws, independent of Monad.

The Python finite models were already present in Cycles 29-30. These new
laws validate the algebra behind the refactored Monad functions; they DO NOT
execute Monad and must not be reported as a native acceptance result.
"""
import itertools
import random
import unittest

from finite_injections_reference import PartialMap, FiniteTotalInjection
from finite_embeddings_reference import FinEmbedding, finite_map, finite_surjective, finite_bijective


class FiniteMapAlgebraTests(unittest.TestCase):
    def test_all_small_total_maps_have_consistent_image_laws(self):
        cases = 0
        for n in range(6):
            for m in range(5):
                for images in itertools.product(range(m), repeat=n):
                    f = finite_map(m, images)
                    image = frozenset(images)
                    inj_pairs = all(images[x] != images[y] or x == y
                                    for x in range(n) for y in range(n))
                    sur_targets = all(any(images[x] == y for x in range(n))
                                      for y in range(m))
                    self.assertEqual(f.injective(), inj_pairs)
                    self.assertEqual(finite_surjective(f), sur_targets)
                    self.assertEqual(finite_bijective(f), inj_pairs and sur_targets)
                    self.assertEqual(len(image) == n, inj_pairs)
                    self.assertEqual(len(image) == m, sur_targets)
                    cases += 1
        self.assertGreater(cases, 1000)

    def test_partial_maps_have_unique_preimages_only_if_injective(self):
        for n in range(5):
            for m in range(4):
                for images in itertools.product((None, *range(m)), repeat=n):
                    p = PartialMap(m, images)
                    collisions = any(
                        x != y and images[x] is not None and images[x] == images[y]
                        for x in range(n) for y in range(n)
                    )
                    self.assertEqual(p.injective(), not collisions)
                    self.assertEqual(p.total(), None not in images)
                    self.assertEqual(p.total_injective(), not collisions and None not in images)
                    if not collisions:
                        inv = p.inverse_on_image()
                        for x, y in enumerate(images):
                            if y is not None:
                                self.assertEqual(inv.images[y], x)

    def test_injective_image_has_left_inverse_without_surjectivity(self):
        for n in range(5):
            for m in range(n, 6):
                for images in itertools.permutations(range(m), n):
                    e = FinEmbedding.of(m, images)
                    for x in range(n):
                        self.assertEqual(e.inverse_on_image(e.apply(x)), x)
                    self.assertEqual(len(e.range_set()), n)
                    self.assertEqual(len(e.omitted()), m - n)
                    if m > n:
                        with self.assertRaises(ValueError):
                            e.inverse_bijection()

    def test_pigeonhole_and_zero_domain(self):
        for n in range(9):
            for m in range(9):
                self.assertEqual(n > m, not (n <= m))
                if n > m:
                    with self.assertRaises(ValueError):
                        FinEmbedding.of(m, tuple(x % m for x in range(n)) if m else (0,) * n)
        self.assertEqual(FinEmbedding.identity(0).inverse_bijection(), FinEmbedding.identity(0))

    def test_composition_image_monotonicity_and_associativity(self):
        rng = random.Random(31031)
        for _ in range(500):
            n, m, k, q = [rng.randrange(0, 8) for _ in range(4)]
            if n and not m or m and not k or k and not q:
                continue
            a = finite_map(m, tuple(rng.randrange(m) for _ in range(n)))
            b = finite_map(k, tuple(rng.randrange(k) for _ in range(m)))
            c = finite_map(q, tuple(rng.randrange(q) for _ in range(k)))
            ab = a.compose(b)
            abc1 = ab.compose(c)
            abc2 = a.compose(b.compose(c))
            self.assertEqual(abc1, abc2)
            self.assertLessEqual(len(set(ab.images)), len(set(a.images)))
            self.assertLessEqual(len(set(ab.images)), len(set(b.images)))
            self.assertEqual(ab.images, tuple(b.images[y] for y in a.images))

    def test_embeddings_lift_and_composition_commute(self):
        for n in range(4):
            for m in range(n, 5):
                for k in range(m, 6):
                    for f_images in itertools.permutations(range(m), n):
                        e = FinEmbedding.of(m, f_images)
                        g = FinEmbedding.of(k, tuple(range(m)))
                        self.assertEqual(e.compose(g).lift(), e.lift().compose(g.lift()))


if __name__ == '__main__':
    unittest.main()
