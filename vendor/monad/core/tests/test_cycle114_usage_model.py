"""Independent named-binding oracle; this does not execute or prove Monad source."""
from dataclasses import dataclass
import random
import unittest

# A named tree carries lexical binders explicitly, independently of de Bruijn shifts.
@dataclass(frozen=True)
class Bind:
    names: tuple
    body: tuple

ARITIES = {
    'Global': (), 'U': (), 'Unit': (), 'Trivial': (),
    'Pi': (0,1), 'Sigma': (0,1), 'Lam': (0,1), 'App': (0,0),
    'Pair': (0,0,0), 'First': (0,), 'Second': (0,),
    'Equal': (0,0,0), 'Refl': (0,0), 'ElimJ': (0,0,2,0,0,0),
    'Let': (0,0,1), 'Ascribe': (0,0), 'Proj': (0,),
}


def named_occurs(name, node):
    if isinstance(node, Bind):
        return name not in node.names and named_occurs(name,node.body)
    if node[0]=='V':
        return node[1]==name
    return any(named_occurs(name,child) for child in node[1])


def resolve(node, scope):
    if isinstance(node, Bind):
        return resolve(node.body,tuple(reversed(node.names))+scope)
    if node[0]=='V':
        return ('V',scope.index(node[1]))
    return (node[0],tuple(resolve(child,scope) for child in node[1]))


def free_indices(node, depth=0, *, j_shift=2, case_shift=1):
    """Reference set semantics for the canonical scoped grammar."""
    tag,payload=node
    if tag=='V':
        return {payload-depth} if payload>=depth else set()
    if tag=='Con' or tag=='Record':
        shifts=(0,)*len(payload)
    elif tag=='Case':
        shifts=(0,case_shift)+(0,)*(len(payload)-2)
    elif tag=='ElimJ':
        shifts=(0,0,j_shift,0,0,0)
    else:
        shifts=ARITIES[tag]
    result=set()
    for child,shift in zip(payload,shifts,strict=True):
        result |= free_indices(child,depth+shift,j_shift=j_shift,case_shift=case_shift)
    return result


def generate(rng, scope, depth, serial):
    if depth==0 or rng.randrange(4)==0:
        return ('V',rng.choice(scope)) if rng.randrange(2)==0 else ('Unit',())
    tag=rng.choice(tuple(ARITIES)+('Con','Record','Case'))
    if tag in ('Con','Record'):
        shifts=(0,)*rng.randrange(4)
    elif tag=='Case':
        shifts=(0,1)+(0,)*rng.randrange(4)
    else:
        shifts=ARITIES[tag]
    children=[]
    for count in shifts:
        fresh=tuple(f'b{next(serial)}' for _ in range(count))
        child=generate(rng,tuple(reversed(fresh))+scope,depth-1,serial)
        children.append(Bind(fresh,child) if fresh else child)
    return (tag,tuple(children))


class BindingOracle(unittest.TestCase):
    def test_five_thousand_named_trees_agree_on_all_outer_variables(self):
        from itertools import count
        rng=random.Random(114)
        seen=set()
        def visit(node):
            if isinstance(node,Bind): return visit(node.body)
            seen.add(node[0])
            if node[0]!='V':
                for child in node[1]: visit(child)
        scope=('outer0','outer1','outer2')
        serial=count()
        for _ in range(5000):
            named=generate(rng,scope,5,serial)
            visit(named)
            canonical=resolve(named,scope)
            free=free_indices(canonical)
            for index,name in enumerate(scope):
                self.assertEqual(index in free,named_occurs(name,named))
        self.assertEqual(seen,set(ARITIES)|{'V','Con','Record','Case'})

    def test_j_double_lift_is_observable(self):
        named=('ElimJ',(('Unit',()),('Unit',()),
            Bind(('endpoint','path'),('V','outer')),
            ('Unit',()),('Unit',()),('Unit',())))
        canonical=resolve(named,('outer',))
        self.assertTrue(named_occurs('outer',named))
        self.assertIn(0,free_indices(canonical))
        self.assertNotIn(0,free_indices(canonical,j_shift=1))

    def test_case_single_lift_is_observable(self):
        named=('Case',(('Unit',()),Bind(('scrutinee',),('V','outer'))))
        canonical=resolve(named,('outer',))
        self.assertIn(0,free_indices(canonical))
        self.assertNotIn(0,free_indices(canonical,case_shift=0))
        self.assertNotIn(0,free_indices(canonical,case_shift=2))

    def test_local_binders_are_distinct_from_outer_variables(self):
        named=('Lam',(('Unit',()),Bind(('local',),('V','local'))))
        self.assertFalse(named_occurs('outer',named))
        self.assertEqual(free_indices(resolve(named,('outer',))),set())

    def test_branch_methods_only_bind_through_their_lambdas(self):
        named=('Case',(('Unit',()),Bind(('scrutinee',),('Unit',())),
            ('Lam',(('Unit',()),Bind(('argument',),('V','outer'))))))
        self.assertEqual(free_indices(resolve(named,('outer',))),{0})

    def test_annotations_are_included_conservatively(self):
        named=('Ascribe',(('Trivial',()),('V','outer')))
        self.assertEqual(free_indices(resolve(named,('outer',))),{0})

    def test_all_field_positions_preserve_occurrences(self):
        for tag in ('Con','Record'):
            for position in range(8):
                children=[('Unit',())]*8
                children[position]=('V','outer')
                self.assertEqual(free_indices(resolve((tag,tuple(children)),('outer',))),{0})

if __name__=='__main__':unittest.main()
