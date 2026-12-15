"""Cycle 32: exhaustive finite setoid/map laws plus adversarial examples."""
import itertools
import unittest
from finite_setoids_reference import (
    FinSetoid, FinSetoidMap, all_respecting_maps, canonical_partitions,
)


class SetoidTests(unittest.TestCase):
    def test_bell_numbers_and_quotient_partition(self):
        for n, expected in enumerate((1, 1, 2, 5, 15, 52)):
            all_partitions = list(canonical_partitions(n))
            self.assertEqual(len(all_partitions), expected)
            for s in all_partitions:
                cells = s.classes()
                self.assertEqual(frozenset().union(*cells), frozenset(range(n)))
                for i in range(len(cells)):
                    for j in range(i + 1, len(cells)):
                        self.assertFalse(cells[i] & cells[j])
                for x in range(n):
                    self.assertEqual(s.representative(x), min(next(cell for cell in cells if x in cell)))

    def test_invalid_relation_fail_closed(self):
        for relation in (((False,),), ((True, True), (False, True)),
                         ((True, True, False), (True, True, True), (False, True, True))):
            with self.assertRaises(ValueError):
                FinSetoid(relation)
        for relation in (((1,),), ((True, False),), ((True,), (True,))):
            with self.assertRaises(ValueError):
                FinSetoid(relation)
        with self.assertRaises(ValueError):
            FinSetoid.discrete(True)

    def test_refinement_and_class_counts(self):
        for n in range(5):
            partitions = list(canonical_partitions(n))
            discrete = FinSetoid.discrete(n)
            coarse = FinSetoid.indiscrete(n)
            for s in partitions:
                self.assertTrue(discrete.refines(s))
                self.assertTrue(s.refines(coarse))
                self.assertEqual(len(s.classes()), len(set(s.representative(x) for x in range(n))))
            with self.assertRaises(ValueError):
                discrete.refines(FinSetoid.discrete(n + 1))

    def test_respectfulness_requires_compatible_partitions(self):
        a = FinSetoid.from_partition((0, 0, 1))
        b = FinSetoid.discrete(2)
        with self.assertRaises(ValueError):
            FinSetoidMap(a, b, (0, 1, 1))
        f = FinSetoidMap(a, b, (0, 0, 1))
        self.assertTrue(f.reflects())
        self.assertTrue(f.surjective())
        self.assertTrue(f.equivalence())
        self.assertEqual(f.image_class_count(), 2)
        self.assertEqual(f.representative_preimage(0), 0)
        self.assertEqual(f.representative_preimage(1), 2)

    def test_setoid_embedding_not_raw_injection(self):
        source = FinSetoid.from_partition((0, 0, 1))
        target = FinSetoid.discrete(2)
        f = FinSetoidMap(source, target, (0, 0, 1))
        self.assertEqual(len(set(f.images)), 2)  # not raw injective on 3 points
        self.assertTrue(f.reflects())
        self.assertTrue(f.equivalence())
        collapsed = FinSetoidMap(FinSetoid.discrete(2),
                                FinSetoid.indiscrete(2), (0, 1))
        self.assertFalse(collapsed.reflects())
        self.assertTrue(collapsed.surjective())
        self.assertFalse(collapsed.equivalence())

    def test_quotient_by_kernel_first_isomorphism_finite(self):
        for n in range(4):
            for m in range(4):
                for src in canonical_partitions(n):
                    for target in canonical_partitions(m):
                        for f in all_respecting_maps(src, target):
                            ker = f.kernel()
                            self.assertTrue(src.refines(ker))
                            factor = f.factor_through_kernel()
                            self.assertTrue(factor.reflects())
                            self.assertEqual(len(ker.classes()), f.image_class_count())
                            self.assertEqual(factor.surjective(), f.surjective())
                            for x in range(n):
                                self.assertEqual(factor.images[x], f.images[x])

    def test_composition_identity_and_congruence(self):
        for n in range(4):
            for s in canonical_partitions(n):
                unit = FinSetoidMap.identity(s)
                self.assertTrue(unit.equivalence())
                for f in all_respecting_maps(s, FinSetoid.indiscrete(3)):
                    self.assertEqual(unit.compose(f), f)
                    self.assertEqual(f.compose(FinSetoidMap.identity(f.target)), f)
        a = FinSetoid.from_partition((0, 0, 1))
        b = FinSetoid.from_partition((0, 1, 1))
        c = FinSetoid.indiscrete(2)
        d = FinSetoid.discrete(1)
        f = FinSetoidMap(a, b, (1, 1, 0))
        g = FinSetoidMap(b, c, (1, 1, 0))
        h = FinSetoidMap(c, d, (0, 0))
        self.assertEqual(f.compose(g).compose(h), f.compose(g.compose(h)))

    def test_type_bounds_and_no_fake_witnesses(self):
        for images in ((True,), (0.0,), (1,), (), [0]):
            with self.assertRaises(ValueError):
                FinSetoidMap(FinSetoid.discrete(1), FinSetoid.discrete(1), images)
        empty = FinSetoidMap(FinSetoid.discrete(0), FinSetoid.discrete(0), ())
        self.assertTrue(empty.equivalence())
        self.assertEqual(empty.image_class_count(), 0)
        self.assertTrue(FinSetoidMap(FinSetoid.discrete(0),
                                    FinSetoid.indiscrete(1), ()).reflects())
        self.assertFalse(FinSetoidMap(FinSetoid.discrete(0),
                                     FinSetoid.indiscrete(1), ()).surjective())
        with self.assertRaises(ValueError):
            empty.representative_preimage(0)

    def test_composition_mismatched_middle_relation_rejected(self):
        a = FinSetoid.discrete(2)
        b = FinSetoid.discrete(2)
        c = FinSetoid.indiscrete(2)
        self.assertNotEqual(b, c)
        f = FinSetoidMap.identity(a)
        g = FinSetoidMap(c, c, (0, 1))
        with self.assertRaises(ValueError):
            f.compose(g)

    def test_exhaustive_independent_map_characterizations(self):
        for n in range(4):
            for m in range(4):
                for src in canonical_partitions(n):
                    for target in canonical_partitions(m):
                        for f in all_respecting_maps(src, target):
                            reflect = all(src.related(x, y) or not target.related(f.images[x], f.images[y])
                                          for x in range(n) for y in range(n))
                            onto = all(any(target.related(f.images[x], y)
                                           for x in range(n)) for y in range(m))
                            self.assertEqual(f.reflects(), reflect)
                            self.assertEqual(f.surjective(), onto)
                            self.assertEqual(f.equivalence(), reflect and onto)


if __name__ == '__main__':
    unittest.main()
