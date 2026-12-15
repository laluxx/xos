"""Independent whole-context NbE indexed formation and named parameter models.

Uses a temporary neutral indexed type constructor to check COMPLETE original
constructor types. Numeric sort inference is independent of Monad's stored
field-proof reconstruction. Named parameter substitution avoids sharing its
sequential de Bruijn telescope substitution algorithm. No production proof
objects or native Monad execution are involved.
"""
from dataclasses import dataclass, replace, fields
import random
from functools import lru_cache
from unittest.mock import patch
import unittest
import scoped_kernel_reference as k
from test_cycle120_definition_model import Global as G, Entry, World, declare, elaborate, semantic_context, checked
from test_cycle121_formation_model import Field, Constructor, occurrences, telescope
from test_cycle122_recursor_model import Name, reify, substitute_name

@dataclass(frozen=True)
class Indexed:
    origin:int
    module:int
    level:int
    indices:tuple
    constructors:tuple

@dataclass(frozen=True)
class Parameter:
    name:str
    ty:object
    quantity:str='many'

@dataclass(frozen=True)
class Source:
    parameters:tuple
    body:Indexed


def spine(term):
    args=[]
    while isinstance(term,k.App):args.insert(0,term.argument);term=term.function
    return term,tuple(args)


def app(origin,*args):
    term=G(origin)
    for arg in args:term=k.App(term,arg)
    return term


def source_scoped(term,depth=0):
    if isinstance(term,G):return True
    if isinstance(term,k.Var):return 0<=term.index<depth
    for f in fields(term):
        child=getattr(term,f.name)
        if not hasattr(child,'__dataclass_fields__'):continue
        bound=(1 if isinstance(term,(k.Pi,k.Sigma)) and f.name=='codomain' else
               1 if isinstance(term,(k.Lam,k.Let)) and f.name=='body' else
               2 if isinstance(term,k.J) and f.name=='motive' else 0)
        if not source_scoped(child,depth+bound):return False
    return True


def admit(prefix,family):
    if type(family.level) is not int or family.level<0:raise ValueError('open universe')
    keys=(family.origin,family.module)+tuple(c.origin for c in family.constructors)
    if len(set(keys))!=len(keys) or set(keys)&prefix.reserved:raise ValueError('nominal collision')
    family_ty=telescope(family.indices,k.Sort(family.level))
    if not source_scoped(family_ty):raise ValueError("open original index telescope")
    assumed=declare(prefix,Entry(family.origin,family_ty,kind='indexed'),keys[1:])
    for ctor in family.constructors:
        if not source_scoped(telescope(ctor.fields,ctor.result)):raise ValueError("open original constructor")
        head,args=spine(ctor.result)
        if head!=G(family.origin) or len(args)!=len(family.indices):raise ValueError('wrong original return')
        ctx=semantic_context(assumed)
        for depth,field in enumerate(ctor.fields):
            if field.quantity!='many':raise ValueError('unsupported stored quantity')
            if occurrences(field.ty,family.origin):
                h,xs=spine(field.ty)
                if h!=G(family.origin) or any(occurrences(x,family.origin) for x in xs):
                    raise ValueError('unsupported indexed positivity')
            ty=elaborate(field.ty,assumed,depth)
            if k.level_of(ctx,ty)>family.level:raise ValueError('universe escape')
            ctx=k.extend(ctx,ty)
        # Whole original constructor checking independently checks all dependent
        # result indices and field sorts. The source certifier checks them piecemeal.
        k.level_of(semantic_context(assumed),elaborate(telescope(ctor.fields,ctor.result),assumed))
    result=assumed
    for ctor in family.constructors:
        result=World(result.entries+(Entry(ctor.origin,telescope(ctor.fields,ctor.result),kind='constructor'),),
                     result.reserved)
    return result


def map_body(body,f):
    return replace(body,indices=tuple(replace(i,ty=f(i.ty)) for i in body.indices),
        constructors=tuple(replace(c,fields=tuple(replace(i,ty=f(i.ty)) for i in c.fields),
                                  result=f(c.result)) for c in body.constructors))


def instantiate_parameters(prefix,source,arguments):
    if len(source.parameters)!=len(arguments):raise ValueError('parameter arity')
    parameters=list(source.parameters);body=source.body
    for index,(p,arg) in enumerate(zip(parameters,arguments)):
        if p.quantity!='many':raise ValueError('unsupported parameter quantity')
        domain=reify(p.ty)
        if not source_scoped(domain) or not source_scoped(arg):raise ValueError("open parameter source")
        k.level_of(semantic_context(prefix),elaborate(domain,prefix))
        checked(prefix,arg,domain)
        # Actuals are CLOSED source terms; insertion under any field binder
        # preserves their internal de Bruijn binders without a fresh-name pass.
        if not source_scoped(arg):raise ValueError('open parameter actual')
        value=arg
        for j in range(index+1,len(parameters)):
            parameters[j]=replace(parameters[j],ty=substitute_name(parameters[j].ty,p.name,value))
        body=map_body(body,lambda t:substitute_name(t,p.name,value))
    return map_body(body,reify)


def specialize(prefix,source,arguments):
    body=instantiate_parameters(prefix,source,arguments)
    return body,admit(prefix,body)


U=k.Unit();STAR=k.Star();V=k.Var
ORDINARY=Indexed(10,11,0,(Field(U),),(Constructor(12,(Field(U),),app(10,V(0))),))
RECURSIVE=Indexed(20,21,0,(Field(U),),(
    Constructor(22,(),app(20,STAR)),
    Constructor(23,(Field(U),Field(app(20,V(0)))),app(20,V(1)))))
FORCED=Indexed(30,31,0,(Field(k.Sort(0)),),(
    Constructor(32,(Field(k.Sort(0)),),app(30,V(0))),))
DEPENDENT=Indexed(40,41,1,(Field(k.Sort(0)),Field(V(0))),(
    Constructor(42,(Field(k.Sort(0)),Field(V(0)),Field(app(40,V(1),V(0)))),app(40,V(2),V(1))),))
SOURCE=Source((Parameter('A',k.Sort(0)),Parameter('chosen',Name('A'))),
    Indexed(50,51,0,(Field(Name('A')),),(
        Constructor(52,(Field(Name('A')),),app(50,Name('chosen'))),)))

class IndexedFormationExperiments(unittest.TestCase):
    def test_ordinary_and_direct_recursive_original_constructor_types(self):
        for family in (ORDINARY,RECURSIVE,DEPENDENT):
            world=admit(World(),family)
            for ctor in family.constructors:
                checked(world,G(ctor.origin),telescope(ctor.fields,ctor.result))
    def test_forced_large_field_rejects_at_small_universe(self):
        with self.assertRaisesRegex(ValueError,'universe escape'):admit(World(),FORCED)
    def test_larger_declared_sort_admits_same_original_inventory(self):
        world=admit(World(),replace(FORCED,level=1))
        checked(world,app(32,U),app(30,U))
    def test_empty_indexed_inventory_is_valid(self):
        admit(World(),replace(ORDINARY,constructors=()))
    def test_bad_return_head_and_wrong_arity_reject(self):
        for result in (G(10),app(999,STAR),app(10,STAR,STAR)):
            with self.subTest(result=result),self.assertRaises(ValueError):
                admit(World(),replace(ORDINARY,constructors=(Constructor(12,(),result),)))
    def test_bad_return_index_type_rejects(self):
        with self.assertRaises(k.KernelError):
            admit(World(),replace(ORDINARY,constructors=(Constructor(12,(),app(10,U)),)))
    def test_dependent_index_reordering_and_capture_reject(self):
        for result in (app(40,V(1),V(2)),app(40,V(2),V(0))):
            with self.subTest(result=result),self.assertRaises(k.KernelError):
                admit(World(),replace(DEPENDENT,constructors=(replace(DEPENDENT.constructors[0],result=result),)))
    def test_bad_recursive_index_type_rejects(self):
        ctor=Constructor(23,(Field(app(20,U)),),app(20,STAR))
        with self.assertRaises(k.KernelError):admit(World(),replace(RECURSIVE,constructors=(ctor,)))
    def test_negative_and_unsupported_functional_indexed_fields_reject(self):
        for ty in (k.Pi(app(20,STAR),U),k.Pi(U,app(20,STAR))):
            with self.subTest(ty=ty),self.assertRaises(ValueError):
                admit(World(),replace(RECURSIVE,constructors=(Constructor(23,(Field(ty),),app(20,STAR)),)))
    def test_every_nominal_role_and_duplicate_inventory_reject(self):
        prefix=admit(World(),ORDINARY)
        for key in (10,11,12):
            with self.subTest(key=key),self.assertRaises(ValueError):admit(prefix,replace(RECURSIVE,origin=key))
        with self.assertRaises(ValueError):admit(World(),replace(ORDINARY,constructors=ORDINARY.constructors*2))
    def test_invalid_stored_quantity_and_open_level_reject(self):
        with self.assertRaises(ValueError):admit(World(),replace(ORDINARY,level=None))
        with self.assertRaises(ValueError):admit(World(),replace(ORDINARY,
            constructors=(Constructor(12,(Field(U,'one'),),app(10,STAR)),)))
    def test_checked_parameters_are_not_stored_universe_fields(self):
        specialized,world=specialize(World(),SOURCE,(U,STAR))
        self.assertEqual(specialized.level,0)
        self.assertEqual(specialized.constructors[0].fields,(Field(U),))
        checked(world,app(52,STAR),app(50,STAR))
    def test_later_parameter_domain_uses_actual_earlier_argument(self):
        with self.assertRaises(k.KernelError):specialize(World(),SOURCE,(U,U))
    def test_parameter_arity_and_unsupported_quantity_reject(self):
        for args in ((),(U,),(U,STAR,STAR)):
            with self.subTest(args=args),self.assertRaises(ValueError):specialize(World(),SOURCE,args)
        source=replace(SOURCE,parameters=(replace(SOURCE.parameters[0],quantity='zero'),SOURCE.parameters[1]))
        with self.assertRaises(ValueError):specialize(World(),source,(U,STAR))
    def test_bad_parameter_domain_is_not_silently_substituted(self):
        source=replace(SOURCE,parameters=(Parameter('A',STAR),SOURCE.parameters[1]))
        with self.assertRaises(k.KernelError):specialize(World(),source,(U,STAR))
    def test_second_specialization_cannot_reuse_original_keys(self):
        _,world=specialize(World(),SOURCE,(U,STAR))
        with self.assertRaises(ValueError):specialize(world,SOURCE,(k.Pi(U,U),k.Lam(U,V(0))))
    def test_closed_source_actual_cannot_alias_a_nominal_prefix_slot(self):
        prefix=admit(World(),ORDINARY)
        with self.assertRaisesRegex(ValueError,'open parameter source'):
            specialize(prefix,SOURCE,(V(0),STAR))
    def test_open_original_index_telescope_rejects_before_semantic_embedding(self):
        prefix=admit(World(),ORDINARY)
        with self.assertRaisesRegex(ValueError,'open original index telescope'):
            admit(prefix,replace(RECURSIVE,indices=(Field(V(0)),)))
    def test_one_thousand_dependent_specializations_keep_actual_return_index(self):
        rng=random.Random(124)
        choices=((U,STAR),(k.Pi(U,U),k.Lam(U,V(0))),
                 (k.Sigma(U,U),k.Pair(STAR,STAR,k.Sigma(U,U))),
                 (k.Id(U,STAR,STAR),k.Refl(U,STAR)))
        # Contexts are immutable. Cache successful validations by their entire
        # original context, using the UNCHANGED checker on each first encounter.
        # Exceptions are not cached. No validation premise is removed.
        validate=lru_cache(maxsize=4096)(k.validate_context)
        with patch.object(k,'validate_context',validate):
            for trial in range(1000):
                A,a=rng.choice(choices);origin=124000+3*trial
                # V(0) is the FUNCTION field's local binder; chosen is a source
                # parameter. Closed actual lambda/pair/path terms must not capture it.
                dependent_field=Field(k.Pi(Name('A'),k.Id(Name('A'),V(0),Name('chosen'))))
                ctor=Constructor(origin+2,(Field(Name('A')),)+(dependent_field,)*rng.randrange(3),
                                 app(origin,Name('chosen')))
                source=replace(SOURCE,body=replace(SOURCE.body,origin=origin,module=origin+1,constructors=(ctor,)))
                body=instantiate_parameters(World(),source,(A,a))
                self.assertEqual(body.indices,(Field(A),))
                self.assertEqual(body.constructors[0].result,app(origin,a))
                for field in body.constructors[0].fields[1:]:
                    self.assertEqual(field.ty,k.Pi(A,k.Id(A,V(0),a)))
                world=admit(World(),body)
                checked(world,G(origin+2),telescope(body.constructors[0].fields,app(origin,a)))

if __name__=='__main__':unittest.main()
