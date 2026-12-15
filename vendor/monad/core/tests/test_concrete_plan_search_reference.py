"""Cycle 07 independent oracle for type-indexed RulePlan proof search.

The source is Monad; these tests separately implement the intended search in
Python and verify results with Cycle 05's independent plan/evidence checker.
No claim of native Monad compilation is made.
"""
from dataclasses import replace
from pathlib import Path
import itertools
import unittest

import test_exact_judgment_reference as j
import test_admissibility_reference as a

SOURCE=(Path(__file__).resolve().parents[1]/'Logic/Derivation/ConcreteSearch.mon').read_text()


def discover(telescope, goal, fuel):
    if fuel<=0:return 'OutOfFuel',None
    if not a.expected(goal):return 'InvalidScope',None
    for k,candidate in enumerate(telescope):
        if candidate==goal:return 'Found',a.Plan('UsePremise',goal,slot=k)
    g,e,ty=goal.gamma,goal.expr,goal.ty
    if e.tag=='At':
        return ('Found',a.Plan('Variable',goal)) if j.type_equal(ty,e.args[0]) else ('Impossible',None)
    if e.tag=='Constant':
        return ('Found',a.Plan('IntegerLiteral',goal)) if j.type_equal(ty,j.INT) else ('Impossible',None)
    if e.tag=='Sum':
        if not j.type_equal(ty,j.INT):return 'Impossible',None
        children=[]
        for expr in e.args:
            status,child=discover(telescope,a.Goal(g,expr,j.INT),fuel-1)
            if status!='Found':return status,None
            children.append(child)
        return 'Found',a.Plan('Plus',goal,tuple(children))
    if e.tag=='Binder':
        domain,body=e.args
        if not(isinstance(ty,tuple) and len(ty)==3 and ty[0]=='Arrow'
               and j.type_equal(ty[1],domain)):
            return 'Impossible',None
        status,child=discover(telescope,a.Goal(g+(domain,),body,ty[2]),fuel-1)
        return ('Found',a.Plan('Lambda',goal,(child,))) if status=='Found' else (status,None)
    if e.tag=='Call':
        inferred=j.derive(g,e.args[0],fuel-1)
        if isinstance(inferred,j.Unsolved):
            return ('OutOfFuel' if inferred.reason=='OutOfFuel' else 'Impossible'),None
        if not(isinstance(inferred.ty,tuple) and len(inferred.ty)==3 and inferred.ty[0]=='Arrow'
               and j.type_equal(inferred.ty[2],ty)):
            return 'Impossible',None
        _,domain,code=inferred.ty
        subgoals=(a.Goal(g,e.args[0],inferred.ty),a.Goal(g,e.args[1],domain))
        children=[]
        for sub in subgoals:
            status,child=discover(telescope,sub,fuel-1)
            if status!='Found':return status,None
            children.append(child)
        return 'Found',a.Plan('Application',goal,tuple(children))
    return 'Impossible',None


class ConcretePlanSearchReference(unittest.TestCase):
    def check(self,telescope,goal,fuel=64):
        status,plan=discover(telescope,goal,fuel)
        if status=='Found':
            self.assertTrue(a.valid_plan(plan,telescope))
            evidences=tuple(a.evidence_for(g) for g in telescope)
            self.assertIsNotNone(a.substitute(a.Closed(telescope,goal,plan),evidences))
        return status,plan

    def test_integer(self):self.assertEqual(self.check((),a.Goal((),j.num(3),j.INT))[0],'Found')
    def test_negative_integer(self):self.assertEqual(self.check((),a.Goal((),j.num(-3),j.INT))[0],'Found')
    def test_variable(self):self.assertEqual(self.check((),a.Goal((j.INT,),j.at(j.INT,0),j.INT))[0],'Found')
    def test_outer_variable(self):
        t=j.arrow(j.INT,j.INT)
        self.assertEqual(self.check((),a.Goal((j.INT,t),j.at(j.INT,1),j.INT))[0],'Found')
    def test_zero_fuel(self):self.assertEqual(self.check((),a.Goal((),j.num(3),j.INT),0)[0],'OutOfFuel')
    def test_wrong_result_type(self):
        self.assertEqual(self.check((),a.Goal((),j.num(3),j.arrow(j.INT,j.INT)))[0],'Impossible')
    def test_shallow_fuel(self):
        self.assertEqual(self.check((),a.Goal((),j.sum_(j.num(3),j.num(7)),j.INT),1)[0],'OutOfFuel')
    def test_plus(self):
        self.assertEqual(self.check((),a.Goal((),j.sum_(j.num(3),j.num(7)),j.INT))[0],'Found')
    def test_lambda(self):
        self.assertEqual(self.check((),a.Goal((),j.lam(j.INT,j.at(j.INT,0)),j.arrow(j.INT,j.INT)))[0],'Found')
    def test_lambda_int_plus_three(self):
        term=j.lam(j.INT,j.sum_(j.at(j.INT,0),j.num(3)))
        self.assertEqual(self.check((),a.Goal((),term,j.arrow(j.INT,j.INT)))[0],'Found')
    def test_lambda_type_mismatch(self):
        term=j.lam(j.INT,j.at(j.INT,0))
        self.assertEqual(self.check((),a.Goal((),term,j.arrow(j.INT,j.arrow(j.INT,j.INT))))[0],'Impossible')
    def test_lambda_second_variable(self):
        t=j.lam(j.INT,j.lam(j.INT,j.at(j.INT,1)))
        self.assertEqual(self.check((),a.Goal((),t,j.arrow(j.INT,j.arrow(j.INT,j.INT))))[0],'Found')
    def test_invalid_scope(self):
        self.assertEqual(self.check((),a.Goal((),j.at(j.INT,0),j.INT))[0],'InvalidScope')
    def test_application(self):
        iden=j.lam(j.INT,j.at(j.INT,0))
        self.assertEqual(self.check((),a.Goal((),j.call(iden,j.num(8)),j.INT))[0],'Found')
    def test_application_wrong_codom(self):
        iden=j.lam(j.INT,j.at(j.INT,0))
        self.assertEqual(self.check((),a.Goal((),j.call(iden,j.num(8)),j.arrow(j.INT,j.INT)))[0],'Impossible')
    def test_bad_application(self):
        self.assertEqual(self.check((),a.Goal((),j.call(j.num(4),j.num(8)),j.INT))[0],'Impossible')
    def test_exact_premise_preferred(self):
        goal=a.Goal((),j.num(3),j.INT)
        status,plan=self.check((goal,),goal)
        self.assertEqual((status,plan.op,plan.slot),('Found','UsePremise',0))
    def test_duplicate_premise_first(self):
        goal=a.Goal((),j.num(3),j.INT)
        self.assertEqual(self.check((goal,goal),goal)[1].slot,0)
    def test_same_type_different_expression_is_not_same_premise(self):
        wrong=a.Goal((),j.num(3),j.INT); goal=a.Goal((),j.num(4),j.INT)
        self.assertEqual(self.check((wrong,),goal)[1].op,'IntegerLiteral')
    def test_same_expression_different_type_is_not_same_premise(self):
        wrong=a.Goal((),j.num(3),j.arrow(j.INT,j.INT)); goal=a.Goal((),j.num(3),j.INT)
        status,plan=discover((wrong,),goal,12)
        self.assertEqual((status,plan.op),('Found','IntegerLiteral'))
    def test_premise_context_not_coerced(self):
        g=a.Goal((j.INT,),j.num(3),j.INT);goal=a.Goal((),j.num(3),j.INT)
        self.assertEqual(self.check((g,),goal)[1].op,'IntegerLiteral')
    def test_wrong_debruijn_not_equal(self):
        g=(j.INT,j.INT)
        x=a.Goal(g,j.at(j.INT,0),j.INT); y=a.Goal(g,j.at(j.INT,1),j.INT)
        self.assertEqual(self.check((x,),y)[1].op,'Variable')
    def test_invalid_premise_evidence_rejected(self):
        goal=a.Goal((),j.num(3),j.INT)
        status,plan=discover((goal,),goal,8)
        forged=j.Evidence('Axiom')
        self.assertIsNone(a.substitute(a.Closed((goal,),goal,plan),(forged,)))
    def test_wrong_premise_evidence_rejected(self):
        goal=a.Goal((),j.num(3),j.INT)
        status,plan=discover((goal,),goal,8)
        wrong=j.Evidence('IntegerLiteral',payload=4)
        self.assertIsNone(a.substitute(a.Closed((goal,),goal,plan),(wrong,)))
    def test_all_24_permutations_as_type_heterogeneous_scope(self):
        types=(j.INT,j.arrow(j.INT,j.INT),j.arrow(j.INT,j.arrow(j.INT,j.INT)),j.arrow(j.arrow(j.INT,j.INT),j.INT))
        for order in itertools.permutations(types):
            for distance,expected in enumerate(reversed(order)):
                with self.subTest(order=order,distance=distance):
                    self.assertEqual(self.check((),a.Goal(order,j.at(expected,distance),expected))[0],'Found')
    def test_all_8_int_trees(self):
        base=(j.num(1),j.num(2))
        for depth in range(8):
            term=j.num(depth)
            for i in range(depth):term=j.sum_(term,j.num(i))
            self.assertEqual(self.check((),a.Goal((),term,j.INT),depth+1)[0],'Found')
    def test_source_contains_constructive_equality(self):
        for needle in ('data SameScope','data SameMember','data SameExpr','ScopeRefl','MemberRefl','ExprRefl','method decide-expr'):
            self.assertIn(needle,SOURCE)
    def test_source_contains_typed_plan_output(self):
        self.assertIn('PlanFound : RulePlan tel gamma expression ty',SOURCE)
    def test_source_execution_checks_certificate(self):
        self.assertIn('execute-plan tel gamma expression ty values plan',SOURCE)
        self.assertIn('checked-evidence gamma expression ty witness',SOURCE)
    def test_no_unsafe_cast(self):
        for forbidden in ('unsafe-coerce','assume-axiom','trust-me','SealedProof'):
            self.assertNotIn(forbidden,SOURCE)


if __name__=='__main__':unittest.main()
