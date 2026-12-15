"""Independent named-binder method goals, whole-goal NbE and finite tree folds.

This is not Monad execution or a refinement proof of its elaborator. Named
binding avoids sharing its pending-goal weakening algorithm. The tree evaluator
is a separate semantic reference; it creates no production proof objects.
"""
from dataclasses import dataclass, fields
from itertools import count
import random
import unittest
import scoped_kernel_reference as k
from test_cycle120_definition_model import Global as G, World, elaborate, semantic_context, checked
from test_cycle121_formation_model import Family, Constructor, Field, admit

@dataclass(frozen=True)
class Name: name:str
@dataclass(frozen=True)
class NPi:
    name:str
    domain:object
    body:object
@dataclass(frozen=True)
class NLam:
    name:str
    domain:object
    body:object
@dataclass(frozen=True)
class NJ:
    names:tuple
    ty:object
    anchor:object
    motive:object
    base:object
    target:object
    path:object


def named(term,env,fresh):
    if isinstance(term,k.Var):return Name(env[-1-term.index])
    if isinstance(term,G):return term
    if isinstance(term,(k.Pi,k.Lam,k.Sigma)):
        name=next(fresh)
        body=term.body if isinstance(term,k.Lam) else term.codomain
        cls=NLam if isinstance(term,k.Lam) else NPi
        if isinstance(term,k.Sigma):raise ValueError('unused named sum model')
        return cls(name,named(term.domain,env,fresh),named(body,env+(name,),fresh))
    if isinstance(term,k.J):
        binders=(next(fresh),next(fresh))
        return NJ(binders,named(term.ty,env,fresh),named(term.anchor,env,fresh),
            named(term.motive,env+binders,fresh),named(term.base,env,fresh),
            named(term.target,env,fresh),named(term.path,env,fresh))
    return type(term)(*(named(v,env,fresh) if hasattr(v,'__dataclass_fields__') else v
                        for v in (getattr(term,f.name) for f in fields(term))))


def reify(term,env=()):
    if isinstance(term,Name):return k.Var(len(env)-1-env.index(term.name))
    if isinstance(term,G):return term
    if isinstance(term,(NPi,NLam)):
        cls=k.Pi if isinstance(term,NPi) else k.Lam
        return cls(reify(term.domain,env),reify(term.body,env+(term.name,)))
    if isinstance(term,NJ):
        return k.J(reify(term.ty,env),reify(term.anchor,env),
            reify(term.motive,env+term.names),reify(term.base,env),
            reify(term.target,env),reify(term.path,env))
    return type(term)(*(reify(v,env) if hasattr(v,'__dataclass_fields__') else v
                        for v in (getattr(term,f.name) for f in fields(term))))


def substitute_name(term,name,value):
    if isinstance(term,Name):return value if term.name==name else term
    if isinstance(term,G):return term
    if isinstance(term,(NPi,NLam)):
        return type(term)(term.name,substitute_name(term.domain,name,value),
            term.body if term.name==name else substitute_name(term.body,name,value))
    if isinstance(term,NJ):
        return NJ(term.names,substitute_name(term.ty,name,value),substitute_name(term.anchor,name,value),
            term.motive if name in term.names else substitute_name(term.motive,name,value),
            substitute_name(term.base,name,value),substitute_name(term.target,name,value),
            substitute_name(term.path,name,value))
    return type(term)(*(substitute_name(v,name,value) if hasattr(v,'__dataclass_fields__') else v
                        for v in (getattr(term,f.name) for f in fields(term))))


def family_occurs(term,origin):
    if isinstance(term,G):return term.origin==origin
    return any(family_occurs(v,origin) for v in (getattr(term,f.name) for f in fields(term))
               if hasattr(v,'__dataclass_fields__'))


def hypothesis(ty,value,origin,motive):
    if not family_occurs(ty,origin):return None
    if ty==G(origin):return substitute_name(motive,'$scrutinee',value)
    if isinstance(ty,NPi) and not family_occurs(ty.domain,origin):
        body=hypothesis(ty.body,k.App(value,Name(ty.name)),origin,motive)
        if body is not None:return NPi(ty.name,ty.domain,body)
    raise ValueError('unsupported recursive occurrence')


def method_goal(family,constructor,motive):
    fresh=('bound'+str(i) for i in count())
    motive=named(motive,('$scrutinee',),fresh)
    binders=[];hyps=[];env=();args=[]
    for i,field in enumerate(constructor.fields):
        name='field'+str(i);ty=named(field.ty,env,fresh)
        binders.append((name,ty));env+=(name,);args.append(Name(name))
        h=hypothesis(ty,Name(name),family.origin,motive)
        if h is not None:hyps.append(('ih'+str(i),h))
    result=G(constructor.origin)
    for arg in args:result=k.App(result,arg)
    result=substitute_name(motive,'$scrutinee',result)
    for name,ty in reversed(binders+hyps):result=NPi(name,ty,result)
    return reify(result)


def check_methods(world,family,motive,methods):
    if tuple(i for i,_ in methods)!=tuple(c.origin for c in family.constructors):
        raise ValueError('exact original order/inventory required')
    # Check motive in the actual family binder, independently of methods.
    ctx=k.extend(semantic_context(world),elaborate(G(family.origin),world))
    k.level_of(ctx,elaborate(motive,world,1))
    goals=[]
    for constructor,(_,method) in zip(family.constructors,methods):
        goal=method_goal(family,constructor,motive)
        k.level_of(semantic_context(world),elaborate(goal,world))
        checked(world,method,goal);goals.append(goal)
    return tuple(goals)


@dataclass(frozen=True)
class Leaf: pass
@dataclass(frozen=True)
class Branch:
    children:tuple


def finite_fold(depth,seed,base,step,tree):
    if depth<0:raise ValueError('negative depth')
    if depth==0:return seed(tree)
    if isinstance(tree,Leaf):return base
    children=lambda i:tree.children[i]
    hypotheses=lambda i:finite_fold(depth-1,seed,base,step,children(i))
    return step(children,hypotheses,len(tree.children))


def full_fold(base,step,tree):
    if isinstance(tree,Leaf):return base
    return step(lambda i:tree.children[i],lambda i:full_fold(base,step,tree.children[i]),len(tree.children))


def height(tree):return 1 if isinstance(tree,Leaf) else 1+max((height(t) for t in tree.children),default=0)


U=k.Unit();STAR=k.Star();V=k.Var
ANSWER=Family(1,2,0,(Constructor(3,(),G(1)),Constructor(4,(),G(1))))
CHAIN=Family(10,11,0,(Constructor(12,(),G(10)),Constructor(13,(Field(G(10)),),G(10))))
TREE=Family(20,21,0,(Constructor(22,(),G(20)),Constructor(23,(Field(k.Pi(U,G(20))),),G(20))))
WTREE=Family(30,31,1,(Constructor(32,(),G(30)),Constructor(33,
    (Field(k.Sort(0)),Field(k.Pi(V(0),G(30)))),G(30))))

class RecursorSemanticExperiments(unittest.TestCase):
    def test_direct_hypothesis_method_has_the_original_child_type(self):
        world=admit(admit(World(),ANSWER),CHAIN)
        goals=check_methods(world,CHAIN,G(1),((12,G(4)),(13,k.Lam(G(10),k.Lam(G(1),V(0))))))
        self.assertEqual(goals[1],k.Pi(G(10),k.Pi(G(1),G(1))))

    def test_functional_hypothesis_is_pointwise(self):
        world=admit(admit(World(),ANSWER),TREE)
        method=k.Lam(k.Pi(U,G(20)),k.Lam(k.Pi(U,G(1)),k.App(V(0),STAR)))
        goals=check_methods(world,TREE,G(1),((22,G(4)),(23,method)))
        self.assertEqual(goals[1],k.Pi(k.Pi(U,G(20)),k.Pi(k.Pi(U,G(1)),G(1))))

    def test_functional_hypothesis_cannot_be_a_scalar(self):
        world=admit(admit(World(),ANSWER),TREE)
        with self.assertRaises(k.KernelError):check_methods(world,TREE,G(1),
            ((22,G(4)),(23,k.Lam(k.Pi(U,G(20)),k.Lam(G(1),V(0))))))

    def test_dependent_w_domain_survives_later_field_and_hypothesis(self):
        world=admit(admit(World(),ANSWER),WTREE)
        method=k.Lam(k.Sort(0),k.Lam(k.Pi(V(0),G(30)),k.Lam(k.Pi(V(1),G(1)),G(4))))
        goals=check_methods(world,WTREE,G(1),((32,G(4)),(33,method)))
        expected=k.Pi(k.Sort(0),k.Pi(k.Pi(V(0),G(30)),k.Pi(k.Pi(V(1),G(1)),G(1))))
        self.assertEqual(goals[1],expected)

    def test_captured_w_domain_rejects(self):
        world=admit(admit(World(),ANSWER),WTREE)
        bad=k.Lam(k.Sort(0),k.Lam(k.Pi(V(0),G(30)),k.Lam(k.Pi(V(0),G(1)),G(4))))
        with self.assertRaises(k.KernelError):check_methods(world,WTREE,G(1),((32,G(4)),(33,bad)))

    def test_dependent_result_refers_to_constructor_not_field(self):
        world=admit(World(),CHAIN);p=k.Id(G(10),V(0),V(0))
        method=k.Lam(G(10),k.Lam(k.Id(G(10),V(0),V(0)),k.Refl(G(10),k.App(G(13),V(1)))))
        goals=check_methods(world,CHAIN,p,((12,k.Refl(G(10),G(12))),(13,method)))
        expected=k.Pi(G(10),k.Pi(k.Id(G(10),V(0),V(0)),
            k.Id(G(10),k.App(G(13),V(1)),k.App(G(13),V(1)))))
        self.assertEqual(goals[1],expected)
        with self.assertRaises(k.KernelError):checked(world,
            k.Lam(G(10),k.Lam(k.Id(G(10),V(0),V(0)),V(0))),goals[1])

    def test_shared_branch_motive_weakening_counterexample(self):
        p=k.Id(U,V(0),V(0));constructed=k.App(V(1),V(0))
        correct=k.instantiate(k.shift(p,1,1),(constructed,))
        wrong=k.instantiate(k.shift(p,1),(constructed,))
        self.assertEqual(correct,k.Id(U,constructed,constructed))
        self.assertEqual(wrong,k.Id(U,V(0),V(0)))
        self.assertNotEqual(correct,wrong)

    def test_multiple_recursive_fields_keep_hypothesis_order(self):
        family=Family(40,41,0,(Constructor(42,(),G(40)),Constructor(43,
            (Field(G(40)),Field(G(40))),G(40))))
        world=admit(admit(World(),ANSWER),family)
        method=k.Lam(G(40),k.Lam(G(40),k.Lam(G(1),k.Lam(G(1),V(1)))))
        goals=check_methods(world,family,G(1),((42,G(4)),(43,method)))
        self.assertEqual(goals[1],k.Pi(G(40),k.Pi(G(40),k.Pi(G(1),k.Pi(G(1),G(1))))))

    def test_no_hypothesis_is_added_for_self_free_function(self):
        family=Family(40,41,0,(Constructor(42,(Field(k.Pi(U,U)),),G(40)),))
        world=admit(admit(World(),ANSWER),family)
        goals=check_methods(world,family,G(1),((42,k.Lam(k.Pi(U,U),G(4))),))
        self.assertEqual(goals[0],k.Pi(k.Pi(U,U),G(1)))

    def test_missing_reordered_duplicate_and_extra_methods_reject(self):
        world=admit(admit(World(),ANSWER),CHAIN)
        base=(12,G(4));step=(13,k.Lam(G(10),k.Lam(G(1),V(0))))
        for methods in ((base,),(step,base),(base,base),(base,step,base)):
            with self.subTest(methods=methods),self.assertRaises(ValueError):
                check_methods(world,CHAIN,G(1),methods)

    def test_wrong_motive_kind_rejects(self):
        world=admit(admit(World(),ANSWER),CHAIN)
        with self.assertRaises(k.KernelError):check_methods(world,CHAIN,STAR,
            ((12,G(4)),(13,k.Lam(G(10),k.Lam(G(1),V(0))))))

    def test_seed_must_have_the_full_dependent_function_type(self):
        world=admit(admit(World(),ANSWER),CHAIN)
        checked(world,k.Lam(G(10),G(3)),k.Pi(G(10),G(1)))
        with self.assertRaises(k.KernelError):checked(world,STAR,k.Pi(G(10),G(1)))

    def test_depth_zero_and_shallow_depth_have_explicit_seed_behavior(self):
        tree=Branch((Branch((Leaf(),)),))
        step=lambda children,ih,size:ih(0)
        self.assertFalse(finite_fold(0,lambda t:False,True,step,tree))
        self.assertFalse(finite_fold(1,lambda t:False,True,step,tree))
        self.assertTrue(finite_fold(3,lambda t:False,True,step,tree))

    def test_pointwise_hypothesis_does_not_eagerly_visit_ignored_children(self):
        tree=Branch((Leaf(),Branch((Branch((Leaf(),)),))))
        calls=[]
        def seed(t):calls.append(t);return False
        self.assertTrue(finite_fold(2,seed,True,lambda ch,ih,n:ih(0),tree))
        self.assertEqual(calls,[])

    def test_empty_function_domain_has_no_recursive_requests(self):
        tree=Branch(())
        self.assertTrue(finite_fold(1,lambda t:False,True,
            lambda ch,ih,n:all(ih(i) for i in range(n)),tree))

    def test_negative_depth_is_not_an_unbounded_recursion_request(self):
        with self.assertRaises(ValueError):finite_fold(-1,lambda t:False,True,None,Leaf())

    def test_thousand_named_motive_insertions_preserve_scrutinee_and_j_binders(self):
        rng=random.Random(122)
        for _ in range(1000):
            ambient=tuple('ambient'+str(i) for i in range(rng.randrange(6)))
            env=ambient+('$scrutinee',)
            p=rng.choice((k.Id(U,V(0),V(rng.randrange(len(env)))),
                k.Lam(U,V(rng.randrange(len(env)+1))),
                k.J(U,STAR,V(rng.randrange(len(env)+2)),U,STAR,k.Refl(U,STAR))))
            named_p=named(p,env,('local'+str(i) for i in count()))
            expected=reify(named_p,ambient+('$new-field','$scrutinee'))
            self.assertEqual(k.shift(p,1,1),expected)

    def test_thousand_covered_finite_folds_agree_and_forget_the_seed(self):
        rng=random.Random(12201)
        def tree(depth):
            if depth==0 or rng.randrange(3)==0:return Leaf()
            return Branch(tuple(tree(depth-1) for _ in range(rng.randrange(4))))
        step=lambda ch,ih,n:all(ih(i) for i in range(n))
        for _ in range(1000):
            value=tree(4);depth=height(value)
            expected=full_fold(True,step,value)
            for seed in (False,True):
                self.assertEqual(finite_fold(depth,lambda t:seed,True,step,value),expected)

if __name__=='__main__':unittest.main()
