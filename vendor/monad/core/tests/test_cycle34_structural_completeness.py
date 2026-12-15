"""Cycle 34: finite injection completeness and GADT algebra regression tests."""
import itertools
import math
import random
import unittest
from finite_injection_synthesis_reference import (
    StructuralInjection as I, identity, skip, swap, lift, compose,
    synthesize, independent_injective,
)


class StructuralCompleteness(unittest.TestCase):
    def test_swap_is_its_own_inverse_including_equal_indices(self):
        for n in range(1, 10):
            for a in range(n):
                for b in range(n):
                    s = swap(n, a, b)
                    self.assertEqual({s(i) for i in range(n)}, set(range(n)))
                    self.assertEqual(tuple(s(s(i)) for i in range(n)), tuple(range(n)))

    def test_lift_acts_under_fresh_binder(self):
        for n in range(7):
            for h in range(n+1):
                lifted = lift(skip(n, h))
                self.assertEqual(lifted(0), 0)
                self.assertEqual(lifted.image[1:], tuple(1 + skip(n,h)(i) for i in range(n)))
                self.assertEqual(len(set(lifted.image)), n+1)

    def test_lift_functorial_identity_and_composition(self):
        for n in range(6):
            self.assertEqual(lift(identity(n)).image, identity(n+1).image)
            for h in range(n+1):
                a=skip(n,h)
                b=swap(n+1,0,h)
                self.assertEqual(lift(compose(a,b)).image, compose(lift(a),lift(b)).image)

    def test_every_finite_injection_is_representable(self):
        for codomain in range(7):
            for domain in range(codomain+1):
                seen=0
                for images in itertools.permutations(range(codomain),domain):
                    term=synthesize(images,codomain)
                    self.assertEqual(term.image, images, (domain,codomain,images))
                    self.assertEqual(len(set(term.image)),domain)
                    self.assertLessEqual(term.nodes, 3*codomain+1)
                    seen+=1
                self.assertEqual(seen,math.factorial(codomain)//math.factorial(codomain-domain))

    def test_empty_source_and_codomain(self):
        for m in range(12):
            self.assertEqual(synthesize((),m).image,())
            self.assertEqual(synthesize((),m).codomain,m)
        self.assertEqual(synthesize((),0).nodes,1)

    def test_nonmonotone_bijections_and_sparse_images(self):
        for images,m in [((3,0,2,1),4), ((6,1,4),7), ((1,0),2), ((0,2),4)]:
            self.assertEqual(synthesize(images,m).image,images)

    def test_model_differential_oracle(self):
        rng=random.Random(340034)
        for _ in range(2000):
            m=rng.randrange(15)
            n=rng.randrange(m+1)
            values=tuple(rng.sample(range(m), n))
            self.assertTrue(independent_injective(values,m))
            self.assertEqual(synthesize(values,m).image,values)

    def test_malformed_terms_rejected(self):
        bad=[('identity',1,2,()),('swap',3,3,(0,3)),('skip',2,3,(3,)),
             ('lift',2,2,(identity(2),)),('compose',1,2,(identity(1),identity(2))),
             ('arbitrary',1,1,()),('identity',True,True,())]
        for args in bad:
            with self.subTest(args=args), self.assertRaises(ValueError):I(*args)

    def test_malformed_candidate_maps_rejected(self):
        for images,m in [((1,1),3),((3,),3),((-1,),3),((0,),0),((True,),2),((0,0),2)]:
            with self.subTest(images=images), self.assertRaises(ValueError):synthesize(images,m)
        for m in (True,-1,1.2):
            with self.assertRaises(ValueError):synthesize((),m)

    def test_result_has_no_arbitrary_function_node(self):
        t=synthesize((2,0,4),6)
        def walk(node):
            self.assertIn(node.kind,{'identity','weaken','shift','skip','swap','lift','compose'})
            for a in node.arguments:
                if isinstance(a,I):walk(a)
        walk(t)

    def test_no_injection_into_strictly_smaller_finite_set(self):
        for n in range(1,9):
            for m in range(n):
                with self.assertRaises(ValueError):
                    synthesize(tuple(range(n)),m)

if __name__=='__main__':unittest.main()
