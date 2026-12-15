"""Independent nominal-prefix experiments using existing closure NbE typing.

Global declarations are translated to an ordered semantic context. Datatypes
and opaque definitions stay neutral; transparent definitions use checked bodies.
No Monad checker, certificate interpreter or production evaluator runs here.
"""
from dataclasses import dataclass, fields
from functools import lru_cache
import random
import unittest
import scoped_kernel_reference as k

@dataclass(frozen=True)
class Global:
    origin:int

@dataclass(frozen=True)
class Entry:
    origin:int
    ty:object
    body:object=None
    transparent:bool=False
    kind:str='definition'

@dataclass(frozen=True)
class World:
    entries:tuple=()
    reserved:frozenset=frozenset()

    def lookup(self,origin):
        for i,entry in enumerate(self.entries):
            if entry.origin==origin:return i,entry
        raise ValueError('unknown global in exact prefix')


def elaborate(term,world,depth=0,unfold=True):
    if isinstance(term,Global):
        i,entry=world.lookup(term.origin)
        if unfold and entry.kind=='definition' and entry.transparent:
            return elaborate(entry.body,world,depth,unfold)
        return k.Var(depth+len(world.entries)-i-1)
    if isinstance(term,k.Var):return term
    arguments=[]
    for field in fields(term):
        value=getattr(term,field.name)
        if not hasattr(value,'__dataclass_fields__'):
            arguments.append(value);continue
        binders=(1 if isinstance(term,(k.Pi,k.Sigma)) and field.name=='codomain' else
                 1 if isinstance(term,(k.Lam,k.Let)) and field.name=='body' else
                 2 if isinstance(term,k.J) and field.name=='motive' else 0)
        arguments.append(elaborate(value,world,depth+binders,unfold))
    return type(term)(*arguments)


@lru_cache(maxsize=512)
def semantic_context(world):
    ctx=()
    for i,entry in enumerate(world.entries):
        prefix=World(world.entries[:i],world.reserved)
        ctx=k.extend(ctx,elaborate(entry.ty,prefix))
    return ctx


def checked(world,term,ty):
    k.check(semantic_context(world),elaborate(term,world),elaborate(ty,world))


def declare(world,entry,extra_keys=()):
    keys=(entry.origin,)+tuple(extra_keys)
    if len(set(keys))!=len(keys) or set(keys)&world.reserved:
        raise ValueError('nominal origin collision')
    ctx=semantic_context(world)
    k.level_of(ctx,elaborate(entry.ty,world))
    if entry.kind=='definition':
        if entry.body is None:raise ValueError('opaque is not an axiom')
        checked(world,entry.body,entry.ty)
    return World(world.entries+(entry,),world.reserved|frozenset(keys))


def batch(world,declarations):
    for entry,keys in declarations:world=declare(world,entry,keys)
    return world


def delta(world,origin,wanted):
    _,entry=world.lookup(origin)
    if entry.kind!='definition' or not entry.transparent:raise ValueError('opaque or non-definition')
    if wanted!=entry.body:raise ValueError('forged exact reduct')
    checked(world,Global(origin),entry.ty)
    checked(world,wanted,entry.ty)
    return entry.ty


G=Global;U=k.Unit();STAR=k.Star();V=k.Var
BIT=Entry(1,k.Sort(0),kind='data')
OFF=Entry(3,G(1),kind='constructor')
TY=k.Pi(G(1),G(1));BODY=k.Lam(G(1),V(0))
IDENT=Entry(10,TY,BODY,True)

def basis():
    return declare(declare(World(),BIT,(2,4)),OFF)

class InterleavedSemanticExperiments(unittest.TestCase):
    def test_data_then_definition_then_application(self):
        w=declare(basis(),IDENT);checked(w,k.App(G(10),G(3)),G(1))

    def test_genuinely_dependent_result(self):
        ty=k.Pi(G(1),k.Id(G(1),V(0),V(0)))
        body=k.Lam(G(1),k.Refl(G(1),V(0)))
        w=declare(basis(),Entry(11,ty,body,True))
        checked(w,k.App(G(11),G(3)),k.Id(G(1),G(3),G(3)))

    def test_definitions_can_refer_to_earlier_definitions(self):
        w=declare(declare(basis(),IDENT),Entry(11,TY,G(10),True))
        checked(w,k.App(G(11),G(3)),G(1));self.assertEqual(delta(w,11,G(10)),TY)

    def test_later_data_preserves_earlier_definition(self):
        w=declare(declare(basis(),IDENT),Entry(20,k.Sort(0),kind='record'),(21,22))
        checked(w,k.App(G(10),G(3)),G(1));delta(w,10,BODY)

    def test_distinct_family_origins_are_not_collapsed(self):
        w=declare(declare(basis(),IDENT),Entry(20,k.Sort(0),kind='data'))
        w=declare(w,Entry(23,G(20),kind='constructor'))
        with self.assertRaises(k.KernelError):checked(w,k.App(G(10),G(23)),G(1))

    def test_opaque_function_remains_usable(self):
        w=declare(basis(),Entry(10,TY,BODY,False))
        checked(w,k.App(G(10),G(3)),G(1))
        with self.assertRaises(ValueError):delta(w,10,BODY)

    def test_opacity_cannot_be_bypassed_by_semantic_normalization(self):
        w=declare(basis(),Entry(10,TY,BODY,False))
        self.assertFalse(k.convertible(elaborate(G(10),w),elaborate(BODY,w),len(w.entries)))

    def test_transparent_delta_is_semantic_conversion(self):
        w=declare(basis(),IDENT);delta(w,10,BODY)
        self.assertTrue(k.convertible(elaborate(G(10),w),elaborate(BODY,w),len(w.entries)))

    def test_self_reference_rejected(self):
        with self.assertRaises(ValueError):declare(basis(),Entry(10,TY,G(10),True))

    def test_forward_reference_rejected(self):
        with self.assertRaises(ValueError):declare(basis(),Entry(10,TY,G(11),True))

    def test_missing_predecessor_cannot_reuse_a_source_claim(self):
        with self.assertRaises(ValueError):declare(World(),IDENT)

    def test_duplicate_definition_and_every_nominal_role_rejected(self):
        w=declare(basis(),IDENT)
        for origin in (1,2,3,4,10):
            with self.subTest(origin=origin),self.assertRaises(ValueError):
                declare(w,Entry(origin,U,STAR,True))

    def test_definition_origin_cannot_be_reused_for_later_data(self):
        w=declare(basis(),IDENT)
        with self.assertRaises(ValueError):declare(w,Entry(10,k.Sort(0),kind='data'))

    def test_wrong_body_and_non_type_annotation_rejected(self):
        for ty,body in ((G(1),STAR),(STAR,STAR),(k.Sort(0),k.Sort(0))):
            with self.subTest(ty=ty),self.assertRaises(k.KernelError):
                declare(basis(),Entry(10,ty,body,True))

    def test_no_unchecked_opaque_axiom(self):
        with self.assertRaises(ValueError):declare(basis(),Entry(10,TY,None,False))

    def test_exact_delta_rejects_an_equal_but_different_reduct(self):
        w=declare(basis(),IDENT)
        # Ascription erases semantically but is not the original raw body.
        with self.assertRaises(ValueError):delta(w,10,k.Ann(BODY,TY))

    def test_stale_body_claim_does_not_select_another_declaration(self):
        w=declare(basis(),IDENT)
        other=k.Lam(G(1),G(3))
        w=declare(w,Entry(11,TY,other,True))
        with self.assertRaises(ValueError):delta(w,11,BODY)

    def test_batch_failure_has_no_published_successor(self):
        w=basis();before=w
        with self.assertRaises(ValueError):batch(w,((IDENT,()),(IDENT,())))
        self.assertEqual(w,before)
        with self.assertRaises(ValueError):w.lookup(10)

    def test_nested_local_binders_do_not_capture_nominal_globals(self):
        w=declare(basis(),IDENT)
        ty=k.Pi(G(1),k.Pi(G(1),G(1)))
        term=k.Lam(G(1),k.Lam(G(1),k.App(G(10),V(1))))
        checked(w,term,ty)
        self.assertEqual(elaborate(term,w).body.body.argument,V(1))

    def test_type_valued_definition_has_a_real_sort(self):
        w=declare(basis(),Entry(11,k.Sort(0),G(1),True))
        checked(w,G(11),k.Sort(0))

    def test_thousand_generated_extensions_preserve_typing_and_global_weakening(self):
        rng=random.Random(120)
        for trial in range(1000):
            w=basis()
            for j in range(rng.randrange(1,5)):
                previous=w
                origin=100+j
                body=BODY if j==0 or rng.randrange(2) else G(origin-1)
                w=declare(w,Entry(origin,TY,body,bool(rng.randrange(2))))
                checked(w,k.App(G(origin),G(3)),G(1))
                term=k.Lam(G(1),k.App(G(3),V(0)))
                # This raw shape is not a typing claim: nominal action must
                # preserve bound variables even for an ill-typed application.
                self.assertEqual(elaborate(term,w),k.shift(elaborate(term,previous),1))
                if w.entries[-1].transparent:delta(w,origin,body)
            checked(w,G(3),G(1))

if __name__=='__main__':unittest.main()
