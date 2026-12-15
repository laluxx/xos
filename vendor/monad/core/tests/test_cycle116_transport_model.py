"""Named substitution oracle versus lifted de Bruijn maps; does not execute Monad."""
from itertools import count
import random
import unittest
from test_cycle114_usage_model import Bind, ARITIES, generate, resolve
import test_cycle103_substitution as typed
import scoped_kernel_reference as sk


def shifts(tag, size):
    if tag in ('Con','Record'): return (0,)*size
    if tag=='Case': return (0,1)+(0,)*(size-2)
    return ARITIES[tag]


def lift_action(action):
    return lambda index: 0 if index==0 else 1+action(index-1)


def rename(term, action):
    tag,payload=term
    if tag=='V': return ('V',action(payload))
    children=[]
    for child,depth in zip(payload,shifts(tag,len(payload)),strict=True):
        inside=action
        for _ in range(depth): inside=lift_action(inside)
        children.append(rename(child,inside))
    return tag,tuple(children)


def lift(images):
    return (('V',0),)+tuple(rename(image,lambda i:i+1) for image in images)


def substitute(term, images):
    tag,payload=term
    if tag=='V': return images[payload]
    children=[]
    for child,depth in zip(payload,shifts(tag,len(payload)),strict=True):
        inside=images
        for _ in range(depth): inside=lift(inside)
        children.append(substitute(child,inside))
    return tag,tuple(children)


def named_substitute(term, environment):
    if isinstance(term,Bind):
        inner={name:value for name,value in environment.items() if name not in term.names}
        return Bind(term.names,named_substitute(term.body,inner))
    tag,payload=term
    if tag=='V': return environment.get(payload,term)
    return tag,tuple(named_substitute(child,environment) for child in payload)


def old_weakening(term):
    """Original bug: recursive weakening raised locals as well as free variables."""
    tag,payload=term
    if tag=='V': return ('V',payload+1)
    return tag,tuple(old_weakening(child) for child in payload)


def exact_replay(source,target,images,t,A,result,B):
    typed.check_preserved(source,target,images,t,A)
    if typed.subst(t,images)!=result: raise ValueError('wrong term')
    if typed.subst(A,images)!=B: raise ValueError('wrong type')
    return True


class BindingAndReplayModel(unittest.TestCase):
    def test_old_weakening_captures_a_closed_identity_body(self):
        identity=('Lam',(('Unit',()),('V',0)))
        self.assertEqual(rename(identity,lambda i:i+1),identity)
        self.assertNotEqual(old_weakening(identity),identity)

    def test_j_lift_fixes_both_local_variables_and_raises_outer(self):
        action=lift_action(lift_action(lambda i:i+1))
        self.assertEqual([action(i) for i in range(5)],[0,1,3,4,5])

    def test_substitution_image_with_its_own_binder_is_not_corrupted(self):
        image=('Lam',(('Unit',()),('V',0)))
        body=('Lam',(('Unit',()),('V',1)))
        expected=('Lam',(('Unit',()),image))
        self.assertEqual(substitute(body,(image,)),expected)

    def test_five_thousand_named_substitution_and_fusion_squares(self):
        rng=random.Random(116)
        serial=count()
        source=('s0','s1','s2');middle=('d0','d1');target=('e0','e1','e2')
        seen=set()
        def visit(node):
            if isinstance(node,Bind): return visit(node.body)
            seen.add(node[0])
            if node[0]!='V':
                for child in node[1]: visit(child)
        for _ in range(5000):
            term=generate(rng,source,4,serial)
            images=tuple(generate(rng,middle,2,serial) for _ in source)
            after=tuple(generate(rng,target,2,serial) for _ in middle)
            raw=resolve(term,source)
            sigma=tuple(resolve(image,middle) for image in images)
            tau=tuple(resolve(image,target) for image in after)
            expected=resolve(named_substitute(term,dict(zip(source,images))),middle)
            self.assertEqual(substitute(raw,sigma),expected)
            composed=tuple(substitute(image,tau) for image in sigma)
            self.assertEqual(substitute(substitute(raw,sigma),tau),substitute(raw,composed))
            visit(term)
        self.assertEqual(seen,set(ARITIES)|{'V','Con','Record','Case'})

    def test_case_methods_do_not_receive_an_implicit_binder(self):
        term=('Case',(('V',0),('V',1),('Lam',(('Unit',()),('V',1)))))
        image=('Global',())
        actual=substitute(term,(image,))
        self.assertEqual(actual,('Case',(image,image,('Lam',(('Unit',()),image)))))

    def test_double_motive_instantiation_commutes_with_outer_substitution(self):
        P=('Equal',(('V',2),('V',1),('V',0)))
        sigma=(('Unit',()),)
        y=('V',0); p=('Refl',(('V',0),('V',0)))
        lhs=substitute(substitute(P,(p,y,('V',0))),sigma)
        rhs=substitute(substitute(P,lift(lift(sigma))),
                       (substitute(p,sigma),substitute(y,sigma)))
        self.assertEqual(lhs,rhs)

    def test_checked_dependent_map_and_exact_endpoints(self):
        source=(typed.Shade(),typed.Eq(typed.Shade(),typed.V(0),typed.V(0)))
        images=(typed.Refl(typed.Shade(),typed.Dark()),typed.Dark())
        A=typed.Eq(typed.Shade(),typed.V(1),typed.V(1))
        self.assertTrue(exact_replay(source,(),images,typed.V(0),A,
                        images[0],typed.Eq(typed.Shade(),typed.Dark(),typed.Dark())))
        with self.assertRaises(ValueError):
            exact_replay(source,(),images,typed.V(0),A,typed.Light(),typed.Shade())

    def test_mismatched_dependent_proof_image_is_rejected(self):
        source=(typed.Shade(),typed.Eq(typed.Shade(),typed.V(0),typed.V(0)))
        images=(typed.Refl(typed.Shade(),typed.Light()),typed.Dark())
        with self.assertRaises(ValueError): typed.check_map(source,(),images)

    def test_ordinary_beta_does_not_establish_source_typing(self):
        raw=('App',(('Lam',(('Unit',()),('V',0))),('Unit',())))
        reduct=substitute(raw[1][0][1][1],(raw[1][1],))
        self.assertEqual(reduct,('Unit',()))
        with self.assertRaises(sk.KernelError):
            sk.synth((),sk.App(sk.Lam(sk.Unit(),sk.Var(0)),sk.Unit()))

    def test_well_typed_beta_preserves_one_result_type(self):
        source=sk.App(sk.Lam(sk.Unit(),sk.Var(0)),sk.Star())
        self.assertEqual(sk.synth((),source),sk.Unit())
        self.assertEqual(sk.synth((),sk.Star()),sk.Unit())

if __name__=='__main__':unittest.main()
