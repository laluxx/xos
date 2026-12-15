"""Independent occurrence-path and whole-context NbE formation experiments.

The new family is a temporary neutral type hypothesis while fields are checked.
No proof constructors, Monad field-sort reconstruction or kernel execution runs.
"""
from dataclasses import dataclass, fields
import random
import unittest
import scoped_kernel_reference as k
from test_cycle120_definition_model import Global as G, Entry, World, declare, elaborate, semantic_context, checked

@dataclass(frozen=True)
class Field:
    ty:object
    quantity:str='many'

@dataclass(frozen=True)
class Constructor:
    origin:int
    fields:tuple
    result:object

@dataclass(frozen=True)
class Family:
    origin:int
    module:int
    level:int
    constructors:tuple


def occurrences(term,origin,path=()):
    if isinstance(term,G):
        return [path] if term.origin==origin else []
    answer=[]
    for field in fields(term):
        value=getattr(term,field.name)
        if hasattr(value,'__dataclass_fields__'):
            answer.extend(occurrences(value,origin,path+((type(term).__name__,field.name),)))
    return answer


def supported_positive(term,origin):
    # Declarative path language: every recursive occurrence must be reached
    # solely through Pi codomains. Double-negative paths still contain a domain.
    return all(all(edge==('Pi','codomain') for edge in path)
               for path in occurrences(term,origin))


def telescope(arguments,result):
    for argument in reversed(arguments):result=k.Pi(argument.ty,result)
    return result


def admit(prefix,family):
    if type(family.level) is not int or family.level<0:raise ValueError('unresolved universe')
    keys=(family.origin,family.module)+tuple(c.origin for c in family.constructors)
    if len(set(keys))!=len(keys) or set(keys)&prefix.reserved:raise ValueError('nominal collision')
    # A local semantic hypothesis, not a published inductive declaration.
    assumed=declare(prefix,Entry(family.origin,k.Sort(family.level),kind='data'),keys[1:])
    for constructor in family.constructors:
        if constructor.result!=G(family.origin):raise ValueError('wrong original return')
        ctx=semantic_context(assumed)
        for depth,field in enumerate(constructor.fields):
            if field.quantity!='many':raise ValueError('unsupported quantity')
            if not supported_positive(field.ty,family.origin):raise ValueError('unsupported occurrence path')
            term=elaborate(field.ty,assumed,depth)
            actual=k.level_of(ctx,term)
            if actual>family.level:raise ValueError('field exceeds declared universe')
            ctx=k.extend(ctx,term)
    # Publish only after every constructor obligation succeeds. Constructors
    # are neutral semantic constants; no recursor or inductive model is claimed.
    result=assumed
    for constructor in family.constructors:
        ty=telescope(constructor.fields,constructor.result)
        k.level_of(semantic_context(result),elaborate(ty,result))
        result=World(result.entries+(Entry(constructor.origin,ty,kind='constructor'),),result.reserved)
    return result


U=k.Unit();STAR=k.Star();V=k.Var

def single(ty,level=0):
    return Family(100,101,level,(Constructor(102,(Field(ty),),G(100)),))


def trees(level=0):
    return Family(100,101,level,(
        Constructor(102,(),G(100)),
        Constructor(103,(Field(k.Pi(U,G(100))),),G(100))))


class PositiveUniverseExperiments(unittest.TestCase):
    def test_direct_and_functional_recursive_constructors_are_typed(self):
        world=admit(World(),trees())
        value=k.App(G(103),k.Lam(U,G(102)))
        checked(world,value,G(100))

    def test_dependent_w_telescope_is_checked_under_original_binders(self):
        family=Family(100,101,1,(
            Constructor(102,(),G(100)),
            Constructor(103,(Field(k.Sort(0)),Field(k.Pi(V(0),G(100)))),G(100))))
        world=admit(World(),family)
        checked(world,k.App(k.App(G(103),U),k.Lam(U,G(102))),G(100))

    def test_dependent_w_cannot_live_at_level_zero(self):
        family=Family(100,101,0,(Constructor(102,
            (Field(k.Sort(0)),Field(k.Pi(V(0),G(100)))),G(100)),))
        with self.assertRaises(ValueError):admit(World(),family)

    def test_negative_double_negative_and_mixed_fields_reject(self):
        for ty in (k.Pi(G(100),U),k.Pi(k.Pi(G(100),U),U),k.Pi(G(100),G(100))):
            with self.subTest(ty=ty),self.assertRaises(ValueError):admit(World(),single(ty))

    def test_recursive_sigma_and_unknown_nested_functor_are_not_inferred(self):
        for ty in (k.Sigma(U,G(100)),k.App(G(999),G(100))):
            with self.subTest(ty=ty),self.assertRaises(ValueError):admit(World(),single(ty))

    def test_self_hidden_in_j_motive_is_not_absent(self):
        ty=k.J(U,STAR,G(100),U,STAR,k.Refl(U,STAR))
        self.assertFalse(supported_positive(ty,100))
        with self.assertRaises(ValueError):admit(World(),single(ty))

    def test_absence_is_not_sorting(self):
        self.assertTrue(supported_positive(STAR,100))
        with self.assertRaises(k.KernelError):admit(World(),single(STAR))

    def test_type_valued_field_requires_successor_sort(self):
        with self.assertRaises(ValueError):admit(World(),single(k.Sort(0),0))
        world=admit(World(),single(k.Sort(0),1))
        checked(world,k.App(G(102),U),G(100))

    def test_pi_domain_universe_contributes_to_the_bound(self):
        ty=k.Pi(k.Sort(0),G(100))
        with self.assertRaises(ValueError):admit(World(),single(ty,0))
        admit(World(),single(ty,1))

    def test_nonrecursive_dependent_later_field_is_sorted(self):
        family=Family(100,101,1,(Constructor(102,
            (Field(k.Sort(0)),Field(V(0))),G(100)),))
        world=admit(World(),family)
        checked(world,k.App(k.App(G(102),U),STAR),G(100))

    def test_previous_family_sort_is_not_the_requested_new_sort(self):
        prefix=admit(World(),Family(10,11,2,()))
        with self.assertRaises(ValueError):admit(prefix,single(G(10),0))
        admit(prefix,single(G(10),2))

    def test_previous_record_sort_cannot_escape(self):
        prefix=declare(World(),Entry(10,k.Sort(1),kind='record'),(11,12))
        with self.assertRaises(ValueError):admit(prefix,single(G(10),0))
        admit(prefix,single(G(10),1))

    def test_type_valued_definition_preserves_its_universe(self):
        prefix=admit(World(),Family(10,11,1,()))
        for transparent in (False,True):
            world=declare(prefix,Entry(12,k.Sort(1),G(10),transparent))
            with self.subTest(transparent=transparent),self.assertRaises(ValueError):
                admit(world,single(G(12),0))
            admit(world,single(G(12),1))

    def test_previous_family_can_be_a_higher_recursive_domain(self):
        prefix=admit(World(),Family(10,11,0,(Constructor(12,(),G(10)),)))
        admit(prefix,single(k.Pi(G(10),G(100)),0))

    def test_unresolved_or_negative_family_level_rejects(self):
        for level in (None,-1,'meta'):
            with self.subTest(level=level),self.assertRaises(ValueError):admit(World(),single(U,level))

    def test_wrong_return_and_duplicate_origins_reject(self):
        for family in (Family(100,101,0,(Constructor(102,(),G(999)),)),
                       Family(100,101,0,(Constructor(100,(),G(100)),))):
            with self.subTest(family=family),self.assertRaises(ValueError):admit(World(),family)

    def test_quantity_has_no_unchecked_certificate_path(self):
        family=Family(100,101,0,(Constructor(102,(Field(U,'zero'),),G(100)),))
        with self.assertRaises(ValueError):admit(World(),family)

    def test_failed_inventory_does_not_publish_a_prefix(self):
        prefix=World()
        family=Family(100,101,0,(Constructor(102,(),G(100)),
                                Constructor(103,(Field(k.Sort(0)),),G(100))))
        with self.assertRaises(ValueError):admit(prefix,family)
        self.assertEqual(prefix,World())
        with self.assertRaises(ValueError):prefix.lookup(100)

    def test_universe_order_does_not_enable_cumulativity(self):
        world=admit(World(),single(k.Sort(0),1))
        with self.assertRaises(k.KernelError):checked(world,U,k.Sort(1))

    def test_thousand_semantically_checked_functional_telescope_plans(self):
        rng=random.Random(121)
        for _ in range(1000):
            level=rng.randrange(3)
            ty=G(100);required=level
            for depth in range(rng.randrange(1,5)):
                domain=rng.choice((U,k.Sort(0),k.Sort(1),k.Pi(U,U)))
                # Domain levels come from the independent whole-term checker.
                required=max(required,k.level_of((),domain))
                ty=k.Pi(domain,ty)
            if required>level:
                with self.assertRaises(ValueError):admit(World(),single(ty,level))
            else:admit(World(),single(ty,level))

    def test_thousand_finite_positive_maps_preserve_identity_and_composition(self):
        rng=random.Random(12102)
        def value(shape):
            return rng.randrange(5) if not shape else tuple(value(shape[1:]) for _ in range(shape[0]))
        def mapping(shape,f,x):
            return f(x) if not shape else tuple(mapping(shape[1:],f,a) for a in x)
        for _ in range(1000):
            shape=tuple(rng.randrange(1,4) for _ in range(rng.randrange(5)))
            x=value(shape);f=lambda a:(a+1)%7;g=lambda a:(a*2)%11
            self.assertEqual(mapping(shape,lambda a:a,x),x)
            self.assertEqual(mapping(shape,g,mapping(shape,f,x)),mapping(shape,lambda a:g(f(a)),x))

if __name__=='__main__':unittest.main()
