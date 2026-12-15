"""Independent semantic-environment replay of dependent index solution instances.

Source uses raw SCExpr substitution and typed-map replay. This reference uses
closure environments and NbE to instantiate terms; it is not a Monad evaluator
or a refinement proof. Original premises are checked before every target phase.
"""
from dataclasses import dataclass
from functools import lru_cache
from unittest.mock import patch
import random
import unittest
import scoped_kernel_reference as k
from test_cycle120_definition_model import World, Global as G, elaborate, semantic_context
from test_cycle121_formation_model import Family, Constructor, admit
from test_cycle124_indexed_model import source_scoped

class InvalidInstance(ValueError):pass
class BlockedInstance(ValueError):pass
KEEP='keep'
U=k.Unit();STAR=k.Star();V=k.Var

@dataclass(frozen=True)
class Equation:
    ty:object
    lhs:object
    rhs:object

@dataclass(frozen=True)
class Solution:
    target:tuple
    images:tuple
    witnesses:tuple


def raw_scope(term,size):
    if not source_scoped(term,size):raise InvalidInstance('source scope/support escape')


def source_context(world,domains):
    ctx=semantic_context(world)
    for depth,domain in enumerate(domains):
        raw_scope(domain,depth)
        ty=elaborate(domain,world,depth)
        k.level_of(ctx,ty);ctx=k.extend(ctx,ty)
    return ctx


def image_of(world,term,source_size,target_size,images):
    """Evaluate under actual variable images, independently of syntactic reindex."""
    raw_scope(term,source_size)
    globals_count=len(world.entries)
    env=tuple(k.VNeutral(k.NVar(i)) for i in range(globals_count+target_size))
    quota=k.Fuel()
    values=tuple(k._eval(t,env,quota) for t in images)
    source_env=env[:globals_count]+values
    value=k._eval(elaborate(term,world,source_size),source_env,quota)
    return k._quote(value,globals_count+target_size,quota)


def checked_map(world,source,target,images):
    if len(source)!=len(images):raise InvalidInstance('map arity')
    k.validate_context(target)
    target_size=len(target)-len(world.entries)
    for depth,(domain,image) in enumerate(zip(source,images)):
        wanted=image_of(world,domain,depth,target_size,images[:depth])
        k.check(target,image,wanted)


def refine(world,source,plan):
    source_context(world,source)
    if len(source)!=len(plan):raise InvalidInstance('recipe arity')
    target=semantic_context(world);images=[]
    for depth,(domain,instruction) in enumerate(zip(source,plan)):
        target_size=len(target)-len(world.entries)
        wanted=image_of(world,domain,depth,target_size,images)
        if instruction==KEEP:
            target=k.extend(target,wanted)
            images=[k.shift(t,1) for t in images]+[V(0)]
        else:
            raw_scope(instruction,target_size)
            image=elaborate(instruction,world,target_size)
            k.check(target,image,wanted);images.append(image)
        checked_map(world,source[:depth+1],target,images)
    return target,images


def solve(world,source,plan,equations,budget=100):
    target,images=refine(world,source,plan)
    original=list(source);ctx=source_context(world,source)
    # Check the ENTIRE ORIGINAL proof telescope before applying any proposal.
    for eq in equations:
        for term in (eq.ty,eq.lhs,eq.rhs):raw_scope(term,len(original))
        ty,left,right=(elaborate(t,world,len(original)) for t in (eq.ty,eq.lhs,eq.rhs))
        k.level_of(ctx,ty);k.check(ctx,left,ty);k.check(ctx,right,ty)
        original.append(k.Id(eq.ty,eq.lhs,eq.rhs))
        ctx=k.extend(ctx,k.Id(ty,left,right))
    current=list(source);witnesses=[]
    for position,eq in enumerate(equations):
        if position>=budget:raise InvalidInstance('equation budget exhausted')
        target_size=len(target)-len(world.entries)
        ty,left,right=(image_of(world,t,len(current),target_size,images) for t in (eq.ty,eq.lhs,eq.rhs))
        k.level_of(target,ty);k.check(target,left,ty);k.check(target,right,ty)
        witness=k.Refl(ty,left)
        try:k.check(target,witness,k.Id(ty,left,right))
        except k.KernelError as error:raise BlockedInstance((position,str(error))) from error
        current.append(k.Id(eq.ty,eq.lhs,eq.rhs));images.append(witness)
        checked_map(world,current,target,images)
        witnesses.append(witness)
    return Solution(tuple(target),tuple(images),tuple(witnesses))


SHADE=Family(1,2,0,(Constructor(3,(),G(1)),Constructor(4,(),G(1))))
PROOF_DEPENDENT=(Equation(U,V(0),STAR),
    Equation(k.Id(U,V(1),STAR),V(0),V(0)),
    Equation(k.Id(k.Id(U,V(2),STAR),V(1),V(1)),V(0),k.Refl(k.Id(U,V(2),STAR),V(1))))

class DependentSolutionExperiments(unittest.TestCase):
    def setUp(self):
        # Memoize successful validation of complete immutable contexts. The
        # unchanged checker still validates each first occurrence; errors aren't cached.
        handle=patch.object(k,'validate_context',lru_cache(maxsize=4096)(k.validate_context))
        handle.start();self.addCleanup(handle.stop)
    def test_empty_instance(self):
        result=solve(World(),(),(),(),0);self.assertEqual(result,Solution((),(),()))
    def test_instantiated_variable_is_an_actual_solution(self):
        result=solve(World(),(U,),(STAR,),(Equation(U,V(0),STAR),))
        self.assertEqual(result.images,(STAR,k.Refl(U,STAR)))
    def test_unresolved_retained_variable_is_blocked(self):
        with self.assertRaises(BlockedInstance):solve(World(),(U,),(KEEP,),(Equation(U,V(0),STAR),))
    def test_retained_reflexive_equation_has_a_witness(self):
        result=solve(World(),(U,),(KEEP,),(Equation(U,V(0),V(0)),))
        self.assertEqual(result.witnesses,(k.Refl(U,V(0)),))
    def test_every_prior_image_is_shifted_under_a_retained_binder(self):
        target,images=refine(World(),(k.Sort(0),V(0),U),(U,KEEP,KEEP))
        self.assertEqual(target,(U,U));self.assertEqual(images,[U,V(1),V(0)])
    def test_dependent_retained_domain_is_substituted(self):
        result=solve(World(),(k.Sort(0),V(0)),(U,KEEP),())
        self.assertEqual(result.target,(U,))
    def test_dependent_proof_image_uses_actual_prior_values(self):
        source=(k.Sort(0),V(0),k.Id(V(1),V(0),V(0)))
        result=solve(World(),source,(U,STAR,k.Refl(U,STAR)),())
        self.assertEqual(result.images,(U,STAR,k.Refl(U,STAR)))
    def test_wrong_dependent_proof_image_rejects(self):
        source=(k.Sort(0),V(0),k.Id(V(1),V(0),V(0)))
        with self.assertRaises(k.KernelError):solve(World(),source,(U,STAR,STAR),())
    def test_source_scope_cannot_alias_a_global_prefix_slot(self):
        world=admit(World(),SHADE)
        with self.assertRaises(InvalidInstance):solve(world,(G(1),),(V(0),),())
    def test_forward_and_self_support_escape_are_unrepresentable_in_a_refined_prefix(self):
        for candidate in (V(0),V(1),k.Lam(U,V(1))):
            with self.subTest(candidate=candidate),self.assertRaises(InvalidInstance):
                solve(World(),(U,),(candidate,),())
    def test_newer_variable_can_map_to_earlier_retained_variable(self):
        result=solve(World(),(U,U),(KEEP,V(0)),(Equation(U,V(0),V(1)),))
        self.assertEqual(result.images[:2],(V(0),V(0)))
    def test_generic_type_parameter_and_dependent_earlier_value_can_be_retained(self):
        result=solve(World(),(k.Sort(0),V(0),V(1)),(KEEP,KEEP,V(0)),
                     (Equation(V(2),V(0),V(1)),))
        self.assertEqual(result.target,(k.Sort(0),V(0)))
        self.assertEqual(result.witnesses,(k.Refl(V(1),V(0)),))
    def test_later_equations_consume_actual_earlier_proof_images(self):
        result=solve(World(),(U,),(STAR,),PROOF_DEPENDENT,3)
        first=k.Refl(U,STAR);second=k.Refl(k.Id(U,STAR,STAR),first)
        self.assertEqual(result.witnesses[:2],(first,second))
        self.assertEqual(len(result.images),4)
    def test_arbitrary_identity_loop_is_not_identified_with_refl(self):
        with self.assertRaises(BlockedInstance):
            solve(World(),(k.Id(U,STAR,STAR),),(KEEP,),
                  (Equation(k.Id(U,STAR,STAR),V(0),k.Refl(U,STAR)),))
    def test_selecting_one_loop_proof_instance_does_not_require_uip(self):
        result=solve(World(),(k.Id(U,STAR,STAR),),(k.Refl(U,STAR),),
            (Equation(k.Id(U,STAR,STAR),V(0),k.Refl(U,STAR)),))
        self.assertEqual(len(result.witnesses),1)
    def test_ill_typed_original_equation_cannot_be_hidden_by_a_good_instance(self):
        with self.assertRaises(k.KernelError):
            solve(World(),(k.Sort(0),V(0)),(U,KEEP),(Equation(U,V(0),STAR),))
    def test_native_family_instance_and_constructor_blocking_are_distinct(self):
        world=admit(World(),SHADE)
        result=solve(world,(G(1),),(G(3),),(Equation(G(1),V(0),G(3)),))
        self.assertEqual(len(result.witnesses),1)
        with self.assertRaises(BlockedInstance):solve(world,(),(),(Equation(G(1),G(3),G(4)),))
    def test_definitionally_equal_beta_endpoints(self):
        result=solve(World(),(),(),(Equation(U,k.App(k.Lam(U,V(0)),STAR),STAR),))
        self.assertEqual(result.witnesses,(k.Refl(U,STAR),))
    def test_equation_budget_and_bad_recipe_arity_reject(self):
        with self.assertRaises(InvalidInstance):solve(World(),(U,),(STAR,),PROOF_DEPENDENT,2)
        with self.assertRaises(InvalidInstance):solve(World(),(U,),(),())
    def test_two_j_motive_binders_survive_earlier_proof_substitution(self):
        requests=(Equation(U,V(0),STAR),Equation(k.Id(U,STAR,STAR),
            k.J(U,V(1),k.Id(U,V(1),V(1)),k.Refl(U,V(1)),STAR,V(0)),k.Refl(U,STAR)))
        self.assertEqual(len(solve(World(),(U,),(STAR,),requests).witnesses),2)
    def test_one_thousand_generated_full_typed_solution_maps(self):
        rng=random.Random(125)
        choices=((U,STAR),(k.Pi(U,U),k.Lam(U,V(0))),
                 (k.Sigma(U,U),k.Pair(STAR,STAR,k.Sigma(U,U))),
                 (k.Id(U,STAR,STAR),k.Refl(U,STAR)))
        for _ in range(1000):
            A,value=rng.choice(choices);retained=rng.randrange(3)
            source=(k.Sort(0),V(0),V(1))+(U,)*retained
            plan=(A,value,value)+(KEEP,)*retained
            eq=Equation(V(retained+2),V(retained+1),V(retained))
            result=solve(World(),source,plan,(eq,),1)
            self.assertEqual(len(result.target),retained)
            self.assertEqual(result.images[0],A)
            self.assertEqual(result.witnesses,(k.Refl(A,value),))
            self.assertEqual(len(result.images),len(source)+1)

if __name__=='__main__':unittest.main()
