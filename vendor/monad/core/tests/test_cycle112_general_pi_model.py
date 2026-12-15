"""Independent normal-form experiments for general Pi and motive preconditions.

Does not execute Monad or model its evidence constructors/case checker.
"""
import unittest
from test_cycle110_motive_model import var, normal, Exhausted
from test_cycle111_pi_model import (
    U0, U1, SHADE, PIGMENT, COMPUTED, BODY, BETA_BODY,
    infer, same, valid, Rejected,
)

def equal_at(ctx, left, right, expected, budget=128):
    valid(ctx)
    if not same(infer(ctx, left, budget), expected, budget):
        raise Rejected('left type')
    if not same(infer(ctx, right, budget), expected, budget):
        raise Rejected('right type')
    return normal(left, budget) == normal(right, budget)

class GeneralPiExperiments(unittest.TestCase):
    def test_general_type_request_accepts_changed_domain(self):
        self.assertTrue(equal_at((), ('pi', COMPUTED, BODY), ('pi', SHADE, BETA_BODY), U0))

    def test_nested_converted_products_have_one_normal_form(self):
        outer_body=('id',SHADE,var(1),var(1))
        left=('pi',COMPUTED,('pi',COMPUTED,outer_body))
        right=('pi',SHADE,('pi',SHADE,outer_body))
        self.assertTrue(equal_at((),left,right,U0))

    def test_product_domain_can_itself_be_a_converted_product(self):
        left=('pi',('pi',COMPUTED,BODY),SHADE)
        right=('pi',('pi',SHADE,BODY),SHADE)
        self.assertTrue(equal_at((),left,right,U0))

    def test_neutral_constructor_method_checks_at_both_motive_products(self):
        # Γ=(g : Πx:Shade.Id Shade x x, p: Pigment).
        fn=('pi',SHADE,BODY)
        ctx=(fn,PIGMENT)
        P=('pi',SHADE,BODY)
        Q=('pi',COMPUTED,BODY)
        self.assertTrue(equal_at(ctx+(PIGMENT,),P,Q,U0))
        # Add the constructor field x:Shade. The method result is g, index 2.
        method_ctx=ctx+(SHADE,)
        inferred=infer(method_ctx,var(2))
        self.assertTrue(same(inferred,P))
        self.assertTrue(same(inferred,Q))
        # Capturing that reference as index 0 would return a Shade value.
        self.assertFalse(same(infer(method_ctx,var(0)),Q))

    def test_general_request_preserves_outer_variable_identity(self):
        outer=('id',SHADE,var(1),var(1))
        captured=('id',SHADE,var(0),var(0))
        self.assertFalse(equal_at((SHADE,),('pi',COMPUTED,outer),
                                 ('pi',SHADE,captured),U0))

    def test_wrong_requested_sort_and_budget_remain_failures(self):
        with self.assertRaisesRegex(Rejected,'left type'):
            equal_at((),('pi',COMPUTED,BODY),('pi',SHADE,BODY),U1)
        with self.assertRaises(Exhausted):
            equal_at((),('pi',COMPUTED,BODY),('pi',SHADE,BODY),U0,0)

    def test_general_equal_nonproduct_still_works(self):
        self.assertTrue(equal_at((),SHADE,SHADE,U0))
        self.assertFalse(equal_at((),SHADE,PIGMENT,U0))

if __name__=='__main__':unittest.main()
