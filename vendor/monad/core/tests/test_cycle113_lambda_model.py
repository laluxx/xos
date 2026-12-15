"""Independent finite annotated-lambda experiments, not a Monad interpreter."""
import random
import unittest
from test_cycle110_motive_model import var, normal, instantiate, Exhausted
from test_cycle111_pi_model import (
    U0, SHADE, PIGMENT, DARK, COMPUTED, BODY, infer as base_infer,
    same, valid, level, identity_map, Rejected,
)

def infer(ctx,t,budget=128):
    if budget<=0:raise Exhausted()
    tag=t[0];budget-=1
    if tag=='refl':
        A,x=t[1:]
        level(normal(infer(ctx,A,budget),budget))
        if not same(infer(ctx,x,budget),A,budget):raise Rejected('reflexivity endpoint')
        return ('id',A,x,x)
    if tag=='lam':
        D,body=t[1:]
        level(normal(infer(ctx,D,budget),budget))
        return ('pi',D,infer(ctx+(D,),body,budget))
    if tag=='app':
        f,x=t[1:];T=normal(infer(ctx,f,budget),budget)
        if T[0]!='pi':raise Rejected('not a function')
        if not same(infer(ctx,x,budget),T[1],budget):raise Rejected('argument')
        return instantiate(T[2],x)
    return base_infer(ctx,t,budget)

def check_lambda(ctx,t,T,budget=128):
    valid(ctx)
    level(normal(base_infer(ctx,T,budget),budget))
    if not same(infer(ctx,t,budget),T,budget):raise Rejected('function type')
    return True

def lambda_equal(ctx,l,r,T,budget=128):
    check_lambda(ctx,l,T,budget);check_lambda(ctx,r,T,budget)
    A,B=T[1:]
    for term in (l,r):
        D,body=term[1:]
        if not same(D,A,budget):raise Rejected('domain')
        identity_map(ctx+(D,),ctx+(A,))
        identity_map(ctx+(A,),ctx+(D,))
        if not same(infer(ctx+(D,),body,budget),B,budget):raise Rejected('original body')
        if not same(infer(ctx+(A,),body,budget),B,budget):raise Rejected('common body')
    return normal(l[2],budget)==normal(r[2],budget)

class ConvertedLambdaExperiments(unittest.TestCase):
    def test_lambda_checks_with_computed_annotation(self):
        self.assertTrue(check_lambda((),('lam',COMPUTED,var(0)),('pi',SHADE,SHADE)))

    def test_lambda_checks_at_computed_expected_domain(self):
        self.assertTrue(check_lambda((),('lam',SHADE,var(0)),('pi',COMPUTED,SHADE)))

    def test_dependent_body_and_beta_computation(self):
        left=('lam',COMPUTED,('refl',SHADE,var(0)))
        right=('lam',SHADE,('refl',SHADE,('app',('lam',SHADE,var(0)),var(0))))
        self.assertTrue(lambda_equal((),left,right,('pi',SHADE,BODY)))

    def test_both_original_body_contexts_and_common_context(self):
        self.assertTrue(same(infer((COMPUTED,),var(0)),COMPUTED))
        self.assertTrue(same(infer((SHADE,),var(0)),SHADE))
        self.assertTrue(identity_map((COMPUTED,),(SHADE,)))
        self.assertTrue(identity_map((SHADE,),(COMPUTED,)))

    def test_capture_is_well_typed_but_not_equal(self):
        left=('lam',COMPUTED,var(1));right=('lam',SHADE,var(0))
        T=('pi',SHADE,SHADE)
        self.assertTrue(check_lambda((SHADE,),left,T))
        self.assertTrue(check_lambda((SHADE,),right,T))
        self.assertFalse(lambda_equal((SHADE,),left,right,T))

    def test_incompatible_domain_is_rejected(self):
        with self.assertRaisesRegex(Rejected,'function type'):
            check_lambda((),('lam',PIGMENT,var(0)),('pi',SHADE,SHADE))

    def test_bad_body_and_unformed_expected_type_are_rejected(self):
        with self.assertRaises(Rejected):
            check_lambda((),('lam',COMPUTED,PIGMENT),('pi',SHADE,SHADE))
        with self.assertRaises(Rejected):
            check_lambda((),('lam',COMPUTED,var(0)),('pi',DARK,SHADE))

    def test_zero_budget_has_no_semantic_equality_status(self):
        with self.assertRaises(Exhausted):
            check_lambda((),('lam',COMPUTED,var(0)),('pi',SHADE,SHADE),0)

    def test_actual_lambda_valued_constructor_method(self):
        method=('lam',SHADE,('lam',COMPUTED,('refl',SHADE,var(0))))
        left_goal=('pi',SHADE,('pi',SHADE,BODY))
        right_goal=('pi',SHADE,('pi',COMPUTED,BODY))
        self.assertTrue(check_lambda((PIGMENT,),method,left_goal))
        self.assertTrue(check_lambda((PIGMENT,),method,right_goal))

    def test_seeded_outer_scope_images_are_not_captured(self):
        rng=random.Random(113)
        for _ in range(150):
            depth=rng.randrange(1,6);ctx=(SHADE,)*depth
            i=rng.randrange(1,depth+1)
            left=('lam',COMPUTED,var(i));right=('lam',SHADE,var(i))
            self.assertTrue(lambda_equal(ctx,left,right,('pi',SHADE,SHADE)))
            self.assertFalse(lambda_equal(ctx,left,('lam',SHADE,var(0)),('pi',SHADE,SHADE)))

if __name__=='__main__':unittest.main()
