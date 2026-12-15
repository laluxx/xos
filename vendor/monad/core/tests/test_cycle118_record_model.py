"""Independent record experiments via dependent Sigma encoding and closure NbE.

No Monad execution, translation used by production, or kernel soundness proof.
Nominal declarations are checked separately; the existing independent semantic
oracle checks the whole Sigma encoding rather than our new proof constructors.
"""
from dataclasses import dataclass
import random
from functools import lru_cache
import unittest
import scoped_kernel_reference as k

U=k.Unit();STAR=k.Star();V=k.Var

@dataclass(frozen=True)
class Field:
    origin:int
    ty:k.Expr
    quantity:str='many'

@dataclass(frozen=True)
class Declaration:
    origin:int
    module:int
    constructor:int
    level:int
    fields:tuple[Field,...]


def telescope(fields):
    if not fields:return U
    return k.Sigma(fields[0].ty,telescope(fields[1:]))


@lru_cache(maxsize=128)
def telescope_level(ty):
    # Pure formation depends on the type, not the nominal declaration keys.
    # Freshness, quantities and the declared upper bound are checked every time.
    return k.level_of((),ty)


def admit(decl,occupied=frozenset()):
    keys=(decl.origin,decl.module,decl.constructor)+tuple(f.origin for f in decl.fields)
    if len(set(keys))!=len(keys):raise ValueError('duplicate nominal origin')
    if set(keys)&occupied:raise ValueError('existing nominal origin')
    if any(f.quantity!='many' for f in decl.fields):raise ValueError('unsupported quantity')
    if type(decl.level) is not int or decl.level<0:raise ValueError('unresolved level')
    # Whole dependent telescope formation computes its least universe.
    if telescope_level(telescope(decl.fields))>decl.level:
        raise ValueError('record universe too small')
    return frozenset(keys)|occupied


def pack(decl,values,ctx=()):
    admit(decl)
    if tuple(origin for origin,_ in values)!=tuple(f.origin for f in decl.fields):
        raise ValueError('exact original field inventory required')
    def build(ty,remaining):
        if not remaining:return STAR
        _,value=remaining[0]
        tail=k.instantiate(ty.codomain,(value,))
        return k.Pair(value,build(tail,remaining[1:]),ty)
    encoded=build(telescope(decl.fields),values)
    k.check(ctx,encoded,telescope(decl.fields))
    return encoded


def projection(decl,receiver,origin,ctx=()):
    admit(decl);k.check(ctx,receiver,telescope(decl.fields))
    return projection_path(decl,receiver,origin)


def projection_path(decl,receiver,origin):
    cursor=receiver
    for field in decl.fields:
        if field.origin==origin:return k.Fst(cursor)
        cursor=k.Snd(cursor)
    raise ValueError('field belongs to no such record')


def eta(decl,receiver,ctx=()):
    if not decl.fields:raise ValueError('untyped empty eta deliberately unsupported')
    values=tuple((f.origin,projection(decl,receiver,f.origin,ctx)) for f in decl.fields)
    expanded=pack(decl,values,ctx)
    # Observation is limited to these original, independently typed fields.
    for field in decl.fields:
        lhs=projection(decl,receiver,field.origin,ctx)
        rhs=projection(decl,expanded,field.origin,ctx)
        if not k.convertible(lhs,rhs,len(ctx)):raise ValueError('eta observation')
    return expanded


POINT=Declaration(101,102,103,0,(Field(901,U),Field(777,k.Id(U,V(0),V(0)))))
CARRIER=Declaration(201,202,203,1,(Field(811,k.Sort(0)),Field(67,V(0)),
    Field(990,k.Id(V(1),V(0),V(0)))))
VALUES=((901,STAR),(777,k.Refl(U,STAR)))


class IndependentRecordExperiments(unittest.TestCase):
    def test_closed_dependent_introduction(self):
        encoded=pack(POINT,VALUES)
        k.check((),encoded,telescope(POINT.fields))

    def test_dependent_second_field_is_not_arbitrary(self):
        with self.assertRaises(k.KernelError):pack(POINT,((901,STAR),(777,STAR)))

    def test_reordered_inventory_rejected(self):
        with self.assertRaises(ValueError):pack(POINT,tuple(reversed(VALUES)))

    def test_missing_extra_and_duplicate_fields_rejected(self):
        for values in (VALUES[:1],VALUES+((1000,STAR),),((901,STAR),(901,STAR))):
            with self.subTest(values=values),self.assertRaises(ValueError):pack(POINT,values)

    def test_nominal_origin_is_not_position(self):
        encoded=pack(POINT,VALUES)
        with self.assertRaises(ValueError):projection(POINT,encoded,0)
        with self.assertRaises(ValueError):projection(POINT,encoded,1)
        self.assertEqual(k.normal(projection(POINT,encoded,901)),STAR)

    def test_foreign_projection_rejected(self):
        encoded=pack(POINT,VALUES)
        with self.assertRaises(ValueError):projection(POINT,encoded,811)

    def test_neutral_later_field_type_retains_earlier_projection(self):
        ctx=(telescope(POINT.fields),)
        projected=projection(POINT,V(0),777,ctx)
        got=k.synth(ctx,projected)
        expected=k.Id(U,k.Fst(V(0)),k.Fst(V(0)))
        self.assertEqual(got,expected)
        self.assertFalse(k.convertible(got,k.Id(U,STAR,STAR),1))

    def test_type_valued_dependent_telescope(self):
        encoded=pack(CARRIER,((811,U),(67,STAR),(990,k.Refl(U,STAR))))
        projected=projection(CARRIER,encoded,990)
        self.assertTrue(k.convertible(k.synth((),projected),k.Id(U,STAR,STAR)))

    def test_type_valued_neutral_eta(self):
        ctx=(telescope(CARRIER.fields),)
        expanded=eta(CARRIER,V(0),ctx)
        k.check(ctx,expanded,telescope(CARRIER.fields))

    def test_nonempty_neutral_eta(self):
        ctx=(telescope(POINT.fields),)
        expanded=eta(POINT,V(0),ctx)
        k.check(ctx,expanded,telescope(POINT.fields))

    def test_empty_introduction_is_distinct_from_untyped_eta(self):
        empty=Declaration(301,302,303,0,())
        self.assertEqual(pack(empty,()),STAR)
        with self.assertRaises(ValueError):eta(empty,STAR)

    def test_first_projection_beta_at_its_original_type(self):
        encoded=pack(POINT,VALUES)
        projected=projection(POINT,encoded,901)
        k.check((),STAR,k.synth((),projected))
        self.assertTrue(k.convertible(projected,STAR))

    def test_dependent_beta_is_a_real_typing_obligation(self):
        encoded=pack(POINT,VALUES)
        projected=projection(POINT,encoded,777)
        ty=k.synth((),projected)
        self.assertTrue(k.convertible(ty,k.Id(U,STAR,STAR)))
        # The nested Sigma encoding's tail annotation has already instantiated
        # its first field. It need not share Monad's raw named-projection type.
        k.check((),k.Refl(U,STAR),ty)
        with self.assertRaises(k.KernelError):k.check((),STAR,ty)
        # The semantic oracle reduces nested Sigma projections. This does
        # not imply Monad's old ordinary converter supports dependent beta.

    def test_type_field_cannot_fit_in_declared_universe_zero(self):
        bad=Declaration(401,402,403,0,(Field(404,k.Sort(0)),))
        with self.assertRaises(ValueError):admit(bad)

    def test_field_sort_may_be_strictly_below_record_sort(self):
        larger=Declaration(501,502,503,3,POINT.fields)
        admit(larger);pack(larger,VALUES)

    def test_duplicate_and_existing_origins_rejected(self):
        with self.assertRaises(ValueError):admit(Declaration(901,102,103,0,POINT.fields))
        occupied=admit(POINT)
        with self.assertRaises(ValueError):admit(Declaration(601,602,603,0,POINT.fields),occupied)

    def test_forward_reference_and_unsupported_quantity_rejected(self):
        with self.assertRaises(k.KernelError):admit(Declaration(701,702,703,0,(Field(704,V(0)),)))
        with self.assertRaises(ValueError):admit(Declaration(801,802,803,0,(Field(804,U,'zero'),)))

    def test_distinct_neutral_receivers_have_distinct_dependent_fibres(self):
        ty=telescope(POINT.fields);ctx=(ty,ty)
        lhs=k.synth(ctx,projection(POINT,V(0),777,ctx))
        rhs=k.synth(ctx,projection(POINT,V(1),777,ctx))
        self.assertFalse(k.convertible(lhs,rhs,2))

    def test_sigma_field_projects_through_a_type_valued_predecessor(self):
        sigma=k.Sigma(V(2),k.Id(V(3),V(0),V(0)))
        nested=Declaration(601,602,603,1,CARRIER.fields+(Field(604,sigma),))
        ctx=(telescope(nested.fields),)
        receiver=V(0)
        A=projection(nested,receiver,811,ctx)
        witness=projection(nested,receiver,604,ctx)
        k.check(ctx,k.Fst(witness),A)
        k.check(ctx,k.Snd(witness),k.Id(A,k.Fst(witness),k.Fst(witness)))
        eta(nested,receiver,ctx)

    def test_captured_sigma_carrier_is_not_a_type(self):
        # V0 is the prior path proof, whereas the carrier is V2.
        bad=k.Sigma(V(0),U)
        nested=Declaration(601,602,603,1,CARRIER.fields+(Field(604,bad),))
        with self.assertRaises(k.KernelError):admit(nested)

    def test_one_thousand_generated_nominal_dependent_telescopes(self):
        rng=random.Random(118)
        for trial in range(1000):
            count=rng.randint(1,5)
            origins=rng.sample(range(10000,1000000),count)
            fields=(Field(origins[0],U),)+tuple(
                Field(origins[i],k.Id(U,V(i-1),V(i-1))) for i in range(1,count))
            decl=Declaration(100,101,102,0,fields)
            ctx=(U,)*rng.randint(1,3)
            point=V(rng.randrange(len(ctx)))
            values=((origins[0],point),)+tuple(
                (origin,k.Refl(U,point)) for origin in origins[1:])
            encoded=pack(decl,values,ctx)
            for field in fields:
                # pack already inferred and checked this entire encoded record.
                # Observe every projection without rechecking that same prefix
                # once per field; the public unchecked-input entry is tested above.
                got=projection_path(decl,encoded,field.origin)
                expected=point if field.origin==origins[0] else k.Refl(U,point)
                self.assertTrue(k.convertible(got,expected,len(ctx)))
            if count>1:
                broken=values[:1]+((origins[1],STAR),)+values[2:]
                with self.assertRaises(k.KernelError):pack(decl,broken,ctx)

if __name__=='__main__':unittest.main()
