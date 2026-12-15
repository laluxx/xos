"""Cycle 35: independent bounded GADT witness search and image inverse."""
import itertools
import random
import unittest

from cycle35_native_synthesis_reference import reify
from finite_injection_synthesis_reference import synthesize


class InjectionReification(unittest.TestCase):
    def test_all_small_injections(self):
        for m in range(6):
            for n in range(m + 1):
                for images in itertools.permutations(range(m), n):
                    result = reify(images, m)
                    self.assertEqual(result.status, 'FOUND', (images, m))
                    self.assertEqual(result.injection.image, images)
                    self.assertEqual(result.injection.domain, n)
                    self.assertEqual(result.injection.codomain, m)

    def test_independent_direct_synthesizer_agrees(self):
        r = random.Random(35001)
        for _ in range(45):
            m = r.randrange(1, 6)
            n = r.randrange(m + 1)
            images = tuple(r.sample(range(m), n))
            self.assertEqual(reify(images, m).injection.image,
                             synthesize(images, m).image)

    def test_nonmonotone_and_sparse_images(self):
        for m, images in [(5, (4, 1, 3)), (5, (3, 0, 1, 4)),
                          (6, (5, 0, 4)), (5, (4, 3, 2, 1, 0))]:
            result = reify(images, m)
            self.assertEqual(result.status, 'FOUND')
            self.assertEqual(result.injection.image, images)

    def test_no_injective_map_into_smaller_codomain(self):
        for m in range(8):
            self.assertEqual(reify(tuple(range(m + 1)), m).status, 'REJECTED')

    def test_collisions_and_out_of_range(self):
        for m, images in [(3, (0, 0)), (2, (0, 2)), (0, (0,)),
                          (5, (-1,)), (5, (True,))]:
            self.assertEqual(reify(images, m).status, 'REJECTED')

    def test_empty_domain_unique_function(self):
        for m in range(12):
            w = reify((), m)
            self.assertEqual(w.status, 'FOUND')
            self.assertEqual(w.injection.image, ())

    def test_image_retraction_and_outside_image(self):
        for images, m in [((3, 0, 4), 6), ((0, 1, 2), 3), ((), 7)]:
            w = reify(images, m).injection
            for y in range(m):
                hits = [i for i in range(w.domain) if w(i) == y]
                self.assertLessEqual(len(hits), 1)
                if hits:
                    self.assertEqual(w(hits[0]), y)
                else:
                    self.assertNotIn(y, w.image)

    def test_empty_budget_is_unknown_not_rejection(self):
        self.assertEqual(reify((1, 0), 3, budget=0).status, 'UNKNOWN')
        self.assertEqual(reify((0, 0), 3, budget=0).status, 'REJECTED')
        self.assertEqual(reify((0, 1), 2, budget=100).status, 'FOUND')

    def test_bad_budget_rejected(self):
        for value in (-1, 1.1, True):
            with self.assertRaises(ValueError):
                reify((), 4, budget=value)

    def test_exhaustive_search_deterministic(self):
        for images, m in [((0, 1, 2), 4), ((2, 0, 3), 4), ((3, 1), 5)]:
            a, b = reify(images, m), reify(images, m)
            self.assertEqual(a.injection, b.injection)
            self.assertEqual(a.evaluations, b.evaluations)

    def test_only_syntactically_sound_witness_nodes(self):
        w = reify((2, 0, 3), 4).injection
        def visit(t):
            self.assertIn(t.kind, {'identity', 'weaken', 'skip', 'swap', 'lift', 'compose'})
            for a in t.arguments:
                if hasattr(a, 'kind'):
                    visit(a)
        visit(w)


if __name__ == '__main__':
    unittest.main()
