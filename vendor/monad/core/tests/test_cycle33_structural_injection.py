"""Executable independent finite semantics of the structural GADT.

The model does not execute Monad; verifies the intended constructor algebra.
"""
from dataclasses import dataclass
import itertools
import random
import unittest

@dataclass(frozen=True)
class Injection:
    kind: str
    src: int
    dst: int
    hole: int = 0
    first: object = None
    second: object = None

    def apply(self, x):
        assert 0 <= x < self.src
        if self.kind=='identity': return x
        if self.kind=='weaken': return x
        if self.kind=='shift': return x+1
        if self.kind=='skip': return x if x<self.hole else x+1
        if self.kind=='compose': return self.second.apply(self.first.apply(x))
        raise ValueError(self.kind)

def identity(n):return Injection('identity',n,n)
def weaken(n):return Injection('weaken',n,n+1)
def shift(n):return Injection('shift',n,n+1)
def skip(n,h):
    assert 0<=h<=n
    return Injection('skip',n,n+1,h)
def compose(f,g):
    assert f.dst == g.src
    return Injection('compose',f.src,g.dst,first=f,second=g)

class StructuralInjection(unittest.TestCase):
    def test_all_basic_constructors_are_injective(self):
        for n in range(9):
            for f in [identity(n),weaken(n),shift(n),*(skip(n,h) for h in range(n+1))]:
                vals=tuple(f.apply(x) for x in range(n))
                self.assertEqual(len(set(vals)),n)
                self.assertTrue(all(0<=y<f.dst for y in vals))
    def test_skip_is_bijective_onto_complement(self):
        for n in range(9):
            for h in range(n+1):
                f=skip(n,h)
                self.assertEqual(set(range(n+1))-set(map(f.apply,range(n))),{h})
    def test_composition_and_identity(self):
        for n in range(5):
            for m in range(n+1,7):
                for h in range(n+1):
                    f=skip(n,h)
                    g=shift(n+1)
                    c=compose(f,g)
                    self.assertEqual(tuple(c.apply(x) for x in range(n)),
                                     tuple(g.apply(f.apply(x)) for x in range(n)))
                    self.assertEqual(tuple(compose(identity(n),f).apply(x) for x in range(n)),tuple(f.apply(x) for x in range(n)))
                    self.assertEqual(tuple(compose(f,identity(f.dst)).apply(x) for x in range(n)),tuple(f.apply(x) for x in range(n)))
    def test_random_nested_compositions_preserve_injectivity(self):
        rng=random.Random(33033)
        for _ in range(500):
            n=rng.randrange(10); f=identity(n)
            for _ in range(rng.randrange(1,12)):
                k=f.dst
                next_f = rng.choice([weaken(k),shift(k),skip(k,rng.randrange(k+1))])
                f=compose(f,next_f)
            images=[f.apply(x) for x in range(n)]
            self.assertEqual(len(images),len(set(images)))
            self.assertTrue(all(0<=v<f.dst for v in images))
    def test_structural_injection_not_necessarily_surjective(self):
        self.assertEqual(set(map(shift(3).apply,range(3))),{1,2,3})
        self.assertNotIn(0,set(map(shift(3).apply,range(3))))
    def test_discrete_universal_setoids_are_equivalences(self):
        for n in range(10):
            for r in (lambda x,y:x==y,lambda x,y:True):
                vals=range(n)
                self.assertTrue(all(r(x,x) for x in vals))
                self.assertTrue(all(not r(x,y) or r(y,x) for x in vals for y in vals))
                self.assertTrue(all(not (r(x,y) and r(y,z)) or r(x,z)
                                    for x in vals for y in vals for z in vals))

if __name__=='__main__':unittest.main()
