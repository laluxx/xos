"""Cycle 37 independent specification: finite extensional and snapshot laws."""
import itertools
import random
import unittest
from cycle37_vector_reference import puncture, reify_images, snapshot_and_reify
from cycle36_direct_reference import reify_cons


class CanonicalVectorLaws(unittest.TestCase):
    def test_every_finite_injection_through_six(self):
        for m in range(7):
            for n in range(m + 1):
                for images in itertools.permutations(range(m), n):
                    result = reify_images(images, m)
                    self.assertEqual(result.status, 'FOUND', (m, images))
                    self.assertEqual(result.witness.image, images)
                    self.assertEqual(result.witness.image, reify_cons(images, m).image)

    def test_every_collision_is_rejected(self):
        for m in range(1, 6):
            for n in range(2, m + 1):
                for images in itertools.product(range(m), repeat=n):
                    if len(set(images)) < n:
                        result = reify_images(images, m)
                        self.assertEqual(result.status, 'REJECTED')
                        self.assertIsNone(result.witness)

    def test_puncture_is_inverse_of_insertion(self):
        for m in range(1, 19):
            for h in range(m):
                for i in range(m-1):
                    inserted = i if i < h else i + 1
                    self.assertEqual(puncture(h, (inserted,), m), (i,))

    def test_puncture_is_undefined_exactly_at_hole(self):
        for m in range(1, 13):
            for h in range(m):
                self.assertIsNone(puncture(h, (h,), m))

    def test_puncture_preserves_distinct_images(self):
        rng = random.Random(37001)
        for _ in range(400):
            m = rng.randint(1, 40)
            h = rng.randrange(m)
            xs = tuple(rng.sample([i for i in range(m) if i != h], rng.randrange(m)))
            residual = puncture(h, xs, m)
            self.assertEqual(len(residual), len(set(residual)))

    def test_snapshot_reads_every_source_index_once(self):
        calls=[]
        def changing(i):
            calls.append(i)
            return [3, 0, 2][i] if calls.count(i) == 1 else 1
        result=snapshot_and_reify(3,5,changing)
        self.assertEqual(calls,[0,1,2])
        self.assertEqual(result.witness.image,(3,0,2))

    def test_snapshot_is_not_certification_of_function_purity(self):
        values={0:0,1:1}
        calls=[]
        def changing(i):
            calls.append(i)
            ans=values[i];values[i]=0
            return ans
        result=snapshot_and_reify(2,2,changing)
        self.assertEqual(result.status,'FOUND')
        self.assertEqual(calls,[0,1])
        self.assertEqual(result.images,(0,1))
        self.assertEqual([changing(0),changing(1)],[0,0])

    def test_no_unchecked_injection_from_rejected(self):
        for images,m in [((1,1),2),((0,2),2),((0,),0),((-1,),2),((True,),2),((1,2,1),4)]:
            self.assertEqual(reify_images(images,m).status,'REJECTED')
            self.assertIsNone(reify_images(images,m).witness)

    def test_zero_source_in_every_codomain(self):
        for m in range(24):
            r=reify_images((),m)
            self.assertEqual(r.status,'FOUND')
            self.assertEqual(r.witness.image,())

    def test_reifier_is_deterministic_and_normal_form(self):
        for m,images in [(5,(4,0,2)),(6,(5,2,0,3)),(3,(2,0,1))]:
            a=reify_images(images,m)
            b=reify_images(images,m)
            self.assertEqual(a.witness,b.witness)
            self.assertEqual(a.witness.kind,'cons')

    def test_budget_is_not_a_false_proof(self):
        # Cycle 36's budgeted alternative remains UNKNOWN at zero fuel.
        from cycle36_direct_reference import reify_direct
        self.assertEqual(reify_direct((2,0),3,budget=0).status,'UNKNOWN')
        self.assertEqual(reify_images((2,0),3).status,'FOUND')


if __name__=='__main__': unittest.main()
