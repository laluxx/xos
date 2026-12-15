"""Direct reifier: exhaustive semantics, canonical shape, and budget boundaries."""
import itertools
import random
import unittest
from cycle36_direct_reference import reify_direct, reify_cons
from finite_injection_synthesis_reference import synthesize
from cycle35_native_synthesis_reference import reify as search_reify


class DirectFiniteReification(unittest.TestCase):
    def test_exhaustive_injections_through_six(self):
        for m in range(7):
            for n in range(m + 1):
                for images in itertools.permutations(range(m), n):
                    result = reify_direct(images, m)
                    self.assertEqual(result.status, 'FOUND', (m, images))
                    self.assertEqual(result.witness.image, images)
                    self.assertEqual(result.witness.domain, n)
                    self.assertEqual(result.witness.codomain, m)

    def test_matches_earlier_independently_implemented_direct_reifier(self):
        rng = random.Random(36001)
        for _ in range(300):
            m = rng.randrange(0, 18)
            n = rng.randrange(0, m + 1)
            values = tuple(rng.sample(range(m), n))
            self.assertEqual(reify_direct(values, m).witness.image,
                             synthesize(values, m).image)

    def test_search_model_agrees_on_small_nonmonotone_maps(self):
        for m, values in [(5,(4,0,2)), (4,(2,0,3)), (5,(4,3,2,1,0)), (3,()), (4,(1,))]:
            self.assertEqual(reify_direct(values,m).witness.image,
                             search_reify(values,m).injection.image)

    def test_canonical_cons_normal_form(self):
        rng = random.Random(36003)
        for m in range(12):
            for n in range(m + 1):
                for _ in range(12):
                    xs = tuple(rng.sample(range(m), n))
                    witness = reify_cons(xs, m)
                    self.assertEqual(witness.image, xs)
                    self.assertEqual(witness.domain, n)
                    self.assertEqual(witness.codomain, m)
                    self.assertLessEqual(witness.nodes, 2*m + 2*n + 1)
                    if n:
                        self.assertEqual(witness.kind, 'cons')
                        self.assertEqual(witness.arguments[0], xs[0])

    def test_cons_is_mathematically_injective_for_arbitrary_structural_tails(self):
        from finite_injection_synthesis_reference import cons
        for m in range(1, 8):
            for n in range(m):
                tail = reify_cons(tuple(range(n)), m-1)
                for hole in range(m):
                    witness = cons(hole, tail)
                    self.assertEqual(len(witness.image), len(set(witness.image)))
                    self.assertEqual(witness(0), hole)
                    self.assertTrue(all(witness(i) != hole for i in range(1,n+1)))

    def test_cons_deletion_rejects_collisions(self):
        for images,m in [((1,1),3), ((0,1,0),4), ((3,2,3),5)]:
            with self.assertRaises(ValueError):
                reify_cons(images,m)

    def test_head_and_tail_decomposition(self):
        for m, values in [(6,(5,0,4,2)), (4,(1,3,0)), (8,(7,6,5,4,3,2,1,0))]:
            t = reify_direct(values,m).witness
            self.assertEqual(t.kind, 'compose')
            lifted, transposition = t.arguments
            self.assertEqual(lifted.kind, 'lift')
            self.assertEqual(transposition.kind, 'swap')
            self.assertEqual(transposition.arguments, (0,values[0]))
            self.assertEqual(t(0), values[0])
            for i in range(1,len(values)):
                self.assertEqual(t(i), values[i])

    def test_out_of_range_and_collisions_rejected_without_witness(self):
        for m, values in [(3,(0,0)), (2,(0,2)), (0,(0,)), (1,(-1,)), (2,(True,)), (2,(0,1,0))]:
            r = reify_direct(values,m)
            self.assertEqual(r.status, 'REJECTED')
            self.assertIsNone(r.witness)

    def test_bad_data_and_budget(self):
        for images,m in [([0],2), ((0,),True), ((0,),-2)]:
            self.assertEqual(reify_direct(images,m).status,'REJECTED')
        for fuel in (-1, True, 1.2):
            with self.assertRaises(ValueError):
                reify_direct((), 1, budget=fuel)

    def test_budget_exhaustion_is_unknown_not_rejection(self):
        self.assertEqual(reify_direct((2,0),3,budget=0).status,'UNKNOWN')
        self.assertEqual(reify_direct((0,0),3,budget=0).status,'REJECTED')
        self.assertEqual(reify_direct((2,0),3,budget=50).status,'FOUND')

    def test_linear_size_structural_normal_form(self):
        rng=random.Random(36002)
        for _ in range(180):
            m=rng.randrange(0,27)
            n=rng.randrange(0,m+1)
            xs=tuple(rng.sample(range(m),n))
            r=reify_direct(xs,m)
            self.assertEqual(r.status,'FOUND')
            self.assertLessEqual(r.witness.nodes, 2*m+3*n+2)

    def test_head_swap_can_be_identity(self):
        self.assertEqual(reify_direct((0,3,1),4).witness.image,(0,3,1))

    def test_empty_domain_has_unique_denotation(self):
        for m in range(25):
            w=reify_direct((),m).witness
            self.assertEqual(w.image, ())
            self.assertEqual(w.domain,0)
            self.assertEqual(w.codomain,m)

    def test_no_raw_function_constructor(self):
        t=reify_direct((4,0,3),5).witness
        def visit(x):
            self.assertIn(x.kind,{'identity','weaken','skip','swap','lift','compose'})
            for a in x.arguments:
                if hasattr(a,'kind'): visit(a)
        visit(t)


if __name__=='__main__': unittest.main()
