import itertools
import random
import unittest

from finite_injections_reference import (
    PartialMap, FiniteTotalInjection, finite_identity,
    finite_successor, check_left_inverse, audit_finite,
)


class InjectionReferenceTests(unittest.TestCase):
    def test_empty_domain_total_injection_even_into_empty_codomain(self):
        inj = FiniteTotalInjection(0, ())
        self.assertEqual(inj.domain, 0)
        self.assertEqual(inj.inverse_on_image().images, ())
        self.assertTrue(check_left_inverse(inj))

    def test_none_is_not_the_image_zero(self):
        p = PartialMap(2, (None, 0))
        self.assertTrue(p.injective())
        self.assertFalse(p.total())
        self.assertEqual(p.inverse_on_image().images, (1, None))

    def test_partial_injection_can_have_holes(self):
        p = PartialMap(4, (2, None, 0, None))
        self.assertTrue(p.injective())
        self.assertEqual(p.inverse_on_image().images, (2, None, 0, None))

    def test_partial_collision_is_rejected(self):
        p = PartialMap(2, (0, None, 0))
        self.assertFalse(p.injective())
        self.assertEqual(audit_finite(p), 'COLLISION')
        with self.assertRaises(ValueError): p.inverse_on_image()

    def test_totality_does_not_imply_injectivity(self):
        p = PartialMap(2, (0, 0))
        self.assertTrue(p.total())
        self.assertFalse(p.injective())
        with self.assertRaises(ValueError): p.totalized()

    def test_injective_does_not_imply_totality(self):
        with self.assertRaises(ValueError):
            PartialMap(4, (0, None, 2)).totalized()

    def test_total_injective_does_not_imply_surjectivity(self):
        inj = FiniteTotalInjection(5, (1, 3))
        self.assertTrue(check_left_inverse(inj))
        self.assertEqual(inj.inverse_on_image().images, (None, 0, None, 1, None))

    def test_incompatible_composition_rejected(self):
        with self.assertRaises(ValueError):
            finite_identity(2).compose(finite_identity(3))

    def test_partial_composition_propagates_holes(self):
        a = PartialMap(3, (1, None, 2))
        b = PartialMap(2, (0, None, 1))
        c = a.compose(b)
        self.assertEqual(c.images, (None, None, 1))
        self.assertTrue(c.injective())

    def test_total_injection_composition(self):
        a = FiniteTotalInjection(4, (3, 1))
        b = FiniteTotalInjection(5, (2, 4, 1, 0))
        composite = a.compose(b)
        self.assertEqual(composite.images, (0, 4))
        self.assertTrue(check_left_inverse(composite))

    def test_associativity_pointwise(self):
        a = FiniteTotalInjection(3, (1, 0))
        b = FiniteTotalInjection(4, (1, 3, 2))
        c = FiniteTotalInjection(5, (0, 2, 4, 3))
        self.assertEqual(a.compose(b).compose(c), a.compose(b.compose(c)))

    def test_identity_laws(self):
        inj = FiniteTotalInjection(4, (3, 0))
        self.assertEqual(finite_identity(2).compose(inj), inj)
        self.assertEqual(inj.compose(finite_identity(4)), inj)

    def test_finite_successor_is_total_injection(self):
        for n in range(8):
            inj = finite_successor(n)
            self.assertEqual(inj.images, tuple(range(1, n + 1)))
            self.assertTrue(check_left_inverse(inj))
            self.assertIsNone(inj.inverse_on_image().images[0])

    def test_pigeonhole_finite(self):
        for n in range(1, 6):
            for m in range(n):
                self.assertGreater(n, m)
                # Explicit finite injection cannot be constructed with n > m.
                with self.assertRaises(ValueError):
                    FiniteTotalInjection(m, tuple(i % m for i in range(n)) if m else tuple([0] * n))

    def test_exhaustive_independent_oracle(self):
        count = 0
        for n in range(5):
            for m in range(5):
                for images in itertools.product((None, *range(m)), repeat=n):
                    p = PartialMap(m, images)
                    self.assertEqual(p.injective(), p.independent_injective())
                    self.assertEqual(audit_finite(p) == 'INJECTIVE', p.injective())
                    if p.injective():
                        inv = p.inverse_on_image()
                        for i, image in enumerate(images):
                            if image is not None:
                                self.assertEqual(inv.images[image], i)
                    if p.total_injective():
                        self.assertTrue(check_left_inverse(p.totalized()))
                    count += 1
        self.assertGreater(count, 1000)

    def test_randomized_partial_composition_preserves_injectivity(self):
        rng = random.Random(29029)
        for _ in range(350):
            n, m, k = (rng.randint(0, 7) for _ in range(3))
            ia = list(range(m)); ib = list(range(k))
            rng.shuffle(ia); rng.shuffle(ib)
            a = PartialMap(m, tuple(ia[i] if i < len(ia) and rng.choice((True,False)) else None for i in range(n)))
            b = PartialMap(k, tuple(ib[i] if i < len(ib) and rng.choice((True,False)) else None for i in range(m)))
            self.assertTrue(a.injective())
            self.assertTrue(b.injective())
            self.assertTrue(a.compose(b).injective())

    def test_malformed_fin_indices_fail_closed(self):
        for data in ((True,), (-1,), (2,), ('0',), (0.0,), (None, False)):
            with self.assertRaises(ValueError): PartialMap(2, data)
        with self.assertRaises(ValueError): PartialMap(True, ())
        with self.assertRaises(ValueError): PartialMap(1, [0])
        with self.assertRaises(ValueError): FiniteTotalInjection(1, (0, 0))
        with self.assertRaises(ValueError): finite_identity(-1)

    def test_bad_application_rejected(self):
        inj = finite_identity(3)
        for x in (-1, 3, True, 1.1):
            with self.assertRaises(ValueError): inj.apply(x)

    def test_budget_exhaustion_is_not_success(self):
        p = PartialMap(40, tuple(range(30)))
        self.assertEqual(audit_finite(p, comparison_budget=100), 'UNKNOWN')
        self.assertEqual(audit_finite(p, comparison_budget=900), 'INJECTIVE')
        with self.assertRaises(ValueError): audit_finite(p, comparison_budget=-1)


if __name__ == '__main__':
    unittest.main()
