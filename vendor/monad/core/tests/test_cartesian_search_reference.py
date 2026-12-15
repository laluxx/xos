"""Independent mathematical oracle for the Monad Cartesian proof searcher."""
from dataclasses import dataclass
from pathlib import Path
import unittest

MODULE = Path(__file__).parents[1] / 'Logic' / 'CartesianSearch.mon'
SOURCE = MODULE.read_text()

@dataclass(frozen=True)
class Ty:
    tag: str
    args: tuple=()

def atom(name): return Ty('Atom', (name,))
def unit(): return Ty('Unit')
def solo(a): return Ty('Solo', (a,))
def pair(a,b): return Ty('Pair',(a,b))

@dataclass(frozen=True)
class Plan:
    tag: str
    args: tuple=()

class Ambiguous(Exception): pass
class Missing(Exception): pass
class Exhausted(Exception): pass


def leaves(ty, parent=()):
    if ty.tag == 'Atom': return [(ty.args[0],parent)]
    if ty.tag == 'Unit': return []
    if ty.tag == 'Solo': return leaves(ty.args[0],parent+('solo',))
    a,b=ty.args
    return leaves(a,parent+('fst',))+leaves(b,parent+('snd',))

def infer(source,plan):
    if plan.tag=='Unit': return unit()
    if plan.tag=='Take':
        cur=source
        for action in plan.args[0]:
            if action=='fst' and cur.tag=='Pair': cur=cur.args[0]
            elif action=='snd' and cur.tag=='Pair': cur=cur.args[1]
            elif action=='solo' and cur.tag=='Solo': cur=cur.args[0]
            else: raise ValueError('invalid path')
        return cur
    if plan.tag=='Solo': return solo(infer(source,plan.args[0]))
    if plan.tag=='Pair': return pair(infer(source,plan.args[0]),infer(source,plan.args[1]))
    raise ValueError('unknown route')

def search(source,target,fuel=20):
    fields=leaves(source)
    def build(t,remaining):
        if remaining<=0: raise Exhausted()
        if t.tag=='Atom':
            matches=[p for (name,p) in fields if name==t.args[0]]
            if not matches: raise Missing(t.args[0])
            if len(matches)>1: raise Ambiguous(t.args[0])
            return Plan('Take',(matches[0],))
        if t.tag=='Unit': return Plan('Unit')
        if t.tag=='Solo': return Plan('Solo',(build(t.args[0],remaining-1),))
        return Plan('Pair',(build(t.args[0],remaining-1),build(t.args[1],remaining-1)))
    plan=build(target,fuel)
    if infer(source,plan)!=target: raise AssertionError('generated ill-typed plan')
    return plan

A,B,C,D = [atom(s) for s in 'abcd']
IN = pair(pair(A,B),pair(C,D))
OUT= pair(pair(A,C),pair(B,D))

class CartesianTests(unittest.TestCase):
    def test_interchange(self): self.assertEqual(infer(IN,search(IN,OUT)),OUT)
    def test_expected_projection_order(self):
        plan=search(IN,OUT)
        def projected(p):
            if p.tag == 'Take': return p.args[0]
            return projected(p.args[0])+projected(p.args[1])
        self.assertEqual(projected(plan),('fst','fst','snd','fst','fst','snd','snd','snd'))
    def test_swap(self): self.assertEqual(infer(pair(A,B),search(pair(A,B),pair(B,A))),pair(B,A))
    def test_associators(self):
        t1=pair(pair(A,B),C); t2=pair(A,pair(B,C))
        self.assertEqual(infer(t1,search(t1,t2)), t2)
        self.assertEqual(infer(t2,search(t2,t1)), t1)
    def test_solo_elimination(self): self.assertEqual(infer(solo(A),search(solo(A),A)),A)
    def test_solo_introduction(self): self.assertEqual(infer(A,search(A,solo(A))),solo(A))
    def test_terminate(self): self.assertEqual(infer(A,search(A,unit())),unit())
    def test_duplicate(self): self.assertEqual(infer(A,search(A,pair(A,A))),pair(A,A))
    def test_ambiguous(self):
        with self.assertRaises(Ambiguous): search(pair(A,A),A)
    def test_missing(self):
        with self.assertRaises(Missing): search(A,B)
    def test_budget(self):
        with self.assertRaises(Exhausted): search(IN,OUT,0)
    def test_deep_budget(self):
        with self.assertRaises(Exhausted): search(IN,OUT,2)
    def test_all_24_permutations(self):
        from itertools import permutations
        for indices in permutations((A,B,C,D)):
            t=pair(pair(indices[0],indices[1]),pair(indices[2],indices[3]))
            self.assertEqual(infer(IN,search(IN,t)), t)
    def test_513_unique_atoms(self):
        xs=[atom('x'+str(i)) for i in range(513)]
        def fold(values):
            r=values[-1]
            for x in reversed(values[:-1]): r=pair(x,r)
            return r
        source,target=fold(xs),fold(list(reversed(xs)))
        self.assertEqual(infer(source,search(source,target,fuel=600)),target)
    def test_source_has_independent_checker(self):
        self.assertIn('method route-type :: CartesianType -> Route -> CartesianType?',SOURCE)
        self.assertIn('if route-valid? (RouteGoalValue source target) proposed',SOURCE)
    def test_source_no_runtime_proof_escape(self):
        self.assertNotIn('data Proof',SOURCE)
        self.assertIn('RouteRejected BudgetExhausted',SOURCE)

if __name__=='__main__': unittest.main(verbosity=2)
