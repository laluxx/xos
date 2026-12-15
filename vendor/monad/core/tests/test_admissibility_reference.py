"""Independent, fail-closed reference oracle for first-class admissible schemas.

Implements a small independent interpreter for the mathematical contract
specified in Admissibility.mon. It DOES NOT execute/compile the Monad source.
The checker from Cycle 03 independently verifies all resulting certificates.
"""
from dataclasses import dataclass
from pathlib import Path
import itertools
import unittest

import test_exact_judgment_reference as j

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / 'Logic/Derivation/Admissibility.mon').read_text()
PAPER = (ROOT / 'docs/Derivation-Admissibility.org').read_text()


@dataclass(frozen=True)
class Goal:
    gamma: tuple
    expr: j.Expr
    ty: object


@dataclass(frozen=True)
class Plan:
    op: str
    goal: Goal
    children: tuple = ()
    slot: int = -1


@dataclass(frozen=True)
class Closed:
    telescope: tuple
    goal: Goal
    plan: Plan


@dataclass(frozen=True)
class Binder:
    kind: str
    name: str
    continuation: object
    gamma: tuple = ()


def expected(goal):
    return j.syntactic_scope(goal.gamma, goal.expr)


def evidence_for(goal):
    got = j.check(goal.gamma, goal.expr, goal.ty, 100)
    assert isinstance(got, j.Established), (goal, got)
    assert j.verify(goal.gamma, goal.expr, goal.ty, got.evidence)
    return got.evidence


def valid_plan(plan, telescope):
    """Check an open derivation against its exact source premises and goal."""
    if not isinstance(plan, Plan) or not expected(plan.goal):
        return False
    g, e, ty = plan.goal.gamma, plan.goal.expr, plan.goal.ty
    op, kids = plan.op, plan.children
    if op == 'UsePremise':
        return not kids and isinstance(plan.slot, int) and 0 <= plan.slot < len(telescope) and telescope[plan.slot] == plan.goal
    if op == 'Variable':
        return not kids and e.tag == 'At' and j.type_equal(ty, e.args[0])
    if op == 'IntegerLiteral':
        return not kids and e.tag == 'Constant' and j.type_equal(ty, j.INT)
    if op == 'Plus':
        return (e.tag == 'Sum' and j.type_equal(ty, j.INT) and len(kids) == 2
                and all(k.goal == Goal(g, expression, j.INT) and valid_plan(k, telescope)
                        for k, expression in zip(kids, e.args)))
    if op == 'Lambda':
        if e.tag != 'Binder' or len(kids) != 1 or not (isinstance(ty, tuple) and len(ty) == 3 and ty[0] == 'Arrow'):
            return False
        domain, body = e.args
        return (j.type_equal(ty[1], domain)
                and kids[0].goal == Goal(g + (domain,), body, ty[2])
                and valid_plan(kids[0], telescope))
    if op == 'Application':
        if e.tag != 'Call' or len(kids) != 2: return False
        f, x = kids
        return (f.goal.gamma == g and f.goal.expr == e.args[0]
                and isinstance(f.goal.ty, tuple) and len(f.goal.ty) == 3
                and f.goal.ty[0] == 'Arrow' and j.type_equal(f.goal.ty[2], ty)
                and x.goal == Goal(g, e.args[1], f.goal.ty[1])
                and valid_plan(f, telescope) and valid_plan(x, telescope))
    return False


def substitute(closed, supplied):
    """Interpret only well-formed plans with verified premise certificates."""
    if not isinstance(closed, Closed) or not valid_plan(closed.plan, closed.telescope): return None
    if closed.plan.goal != closed.goal or len(supplied) != len(closed.telescope): return None
    if any(not j.verify(p.gamma, p.expr, p.ty, evidence)
           for p, evidence in zip(closed.telescope, supplied)):
        return None
    def interpret(plan):
        g, e, ty = plan.goal.gamma, plan.goal.expr, plan.goal.ty
        if plan.op == 'UsePremise': return supplied[plan.slot]
        if plan.op == 'Variable':
            return j.Evidence('Variable', payload=(ty, len(g)-1-e.args[1]))
        if plan.op == 'IntegerLiteral':
            return j.Evidence('IntegerLiteral', payload=e.args[0])
        if plan.op == 'Lambda':
            return j.Evidence('Lambda', (interpret(plan.children[0]),), e.args[0])
        return j.Evidence(plan.op, tuple(interpret(c) for c in plan.children))
    result = interpret(closed.plan)
    return result if j.verify(closed.goal.gamma, closed.goal.expr, closed.goal.ty, result) else None


def instantiate_family(family, args, evidence):
    """A dynamic reference to the dependent binder application; rejects wrong kinds."""
    current = family
    for kind, value in args:
        if not isinstance(current, Binder) or kind != current.kind: return None
        if kind == 'Context':
            if not isinstance(value, tuple): return None
        elif kind == 'Type':
            if value != j.INT and not (isinstance(value, tuple) and len(value) == 3 and value[0] == 'Arrow'):
                return None
        elif kind == 'Expression':
            if not isinstance(value, j.Expr) or not j.syntactic_scope(current.gamma, value): return None
        else: return None
        current = current.continuation(value)
    if not isinstance(current, Closed): return None
    return substitute(current, evidence)


def plus_family():
    return Binder('Context', 'Γ', lambda gamma: Binder(
        'Expression', 'e₁', lambda left: Binder(
            'Expression', 'e₂', lambda right: make_plus_closed(gamma, left, right), gamma), gamma))


def make_plus_closed(gamma, left, right):
    left_goal, right_goal = Goal(gamma,left,j.INT), Goal(gamma,right,j.INT)
    goal = Goal(gamma, j.sum_(left,right), j.INT)
    return Closed((left_goal,right_goal),goal,
                  Plan('Plus',goal,(Plan('UsePremise',left_goal,slot=0),Plan('UsePremise',right_goal,slot=1))))


def lambda_family():
    return Binder('Context', 'Γ', lambda gamma: Binder(
        'Type', 'A', lambda domain: Binder(
            'Expression', 'body', lambda body: make_lambda_closed(gamma,domain,body),gamma+(domain,))))


def make_lambda_closed(gamma,domain,body):
    premise=Goal(gamma+(domain,),body,j.INT)
    goal=Goal(gamma,j.lam(domain,body),j.arrow(domain,j.INT))
    return Closed((premise,),goal,Plan('Lambda',goal,(Plan('UsePremise',premise,slot=0),)))


class ConstructiveAdmissibilityTests(unittest.TestCase):
    def test_plus_example(self):
        x,y=j.num(1),j.num(3)
        result=instantiate_family(plus_family(),[('Context',()),('Expression',x),('Expression',y)],
                                  (evidence_for(Goal((),x,j.INT)),evidence_for(Goal((),y,j.INT))))
        self.assertIsNotNone(result)
        self.assertEqual(j.to_tree(result),'Derivation\n└── Plus\n    ├── IntegerLiteral\n    │   └── 1 : Int\n    └── IntegerLiteral\n        └── 3 : Int\n')

    def test_lambda_example(self):
        body=j.sum_(j.at(j.INT,0),j.num(3))
        instance=instantiate_family(lambda_family(),[('Context',()),('Type',j.INT),('Expression',body)],
                                    (evidence_for(Goal((j.INT,),body,j.INT)),))
        self.assertIsNotNone(instance)
        self.assertEqual(j.to_tree(instance),j.EXPECTED)

    def test_scope_dependent_metavariable_rejects_wrong_context(self):
        self.assertIsNone(instantiate_family(lambda_family(),[('Context',()),('Type',j.INT),('Expression',j.at(j.INT,1))],()))

    def test_missing_metavariable(self):
        self.assertIsNone(instantiate_family(plus_family(),[('Context',()),('Expression',j.num(1))],()))

    def test_extra_metavariable(self):
        self.assertIsNone(instantiate_family(plus_family(),[('Context',()),('Expression',j.num(1)),('Expression',j.num(2)),('Expression',j.num(3))],()))

    def test_misordered_metavariable(self):
        self.assertIsNone(instantiate_family(plus_family(),[('Expression',j.num(1)),('Context',()),('Expression',j.num(2))],()))

    def test_kind_mismatch_type_instead_of_context(self):
        self.assertIsNone(instantiate_family(plus_family(),[('Type',j.INT),('Expression',j.num(1)),('Expression',j.num(2))],()))

    def test_kind_mismatch_scope_instead_of_expression(self):
        self.assertIsNone(instantiate_family(plus_family(),[('Context',()),('Expression',()),('Expression',j.num(2))],()))

    def test_missing_premise_rejected(self):
        self.assertIsNone(instantiate_family(plus_family(),[('Context',()),('Expression',j.num(1)),('Expression',j.num(2))],(evidence_for(Goal((),j.num(1),j.INT)),)))

    def test_extra_premise_rejected(self):
        p=evidence_for(Goal((),j.num(1),j.INT))
        self.assertIsNone(instantiate_family(plus_family(),[('Context',()),('Expression',j.num(1)),('Expression',j.num(2))],(p,p,p)))

    def test_swapped_premise_rejected(self):
        p=evidence_for(Goal((),j.num(1),j.INT))
        q=evidence_for(Goal((),j.num(2),j.INT))
        self.assertIsNone(instantiate_family(plus_family(),[('Context',()),('Expression',j.num(1)),('Expression',j.num(2))],(q,p)))

    def test_wrong_premise_payload_rejected(self):
        bogus=j.Evidence('IntegerLiteral',payload=100)
        self.assertIsNone(instantiate_family(plus_family(),[('Context',()),('Expression',j.num(1)),('Expression',j.num(2))],(bogus,evidence_for(Goal((),j.num(2),j.INT)))))

    def test_wrong_premise_rule_rejected(self):
        bogus=j.Evidence('Axiom')
        self.assertIsNone(instantiate_family(plus_family(),[('Context',()),('Expression',j.num(1)),('Expression',j.num(2))],(bogus,bogus)))

    def test_refutable_plus_expression_has_no_int_proof(self):
        func=j.lam(j.INT,j.at(j.INT,0))
        self.assertIsNone(instantiate_family(plus_family(),[('Context',()),('Expression',func),('Expression',j.num(3))],(evidence_for(Goal((),func,j.arrow(j.INT,j.INT))),evidence_for(Goal((),j.num(3),j.INT)))))

    def test_plan_missing_slot(self):
        closed=make_plus_closed((),j.num(1),j.num(2))
        plan=Plan('UsePremise',closed.goal,slot=2)
        self.assertFalse(valid_plan(plan,closed.telescope))

    def test_plan_wrong_goal(self):
        closed=make_plus_closed((),j.num(1),j.num(2))
        self.assertIsNone(substitute(Closed(closed.telescope,Goal((),j.num(3),j.INT),closed.plan),
                                    (evidence_for(closed.telescope[0]),evidence_for(closed.telescope[1]))))

    def test_plan_unknown_rule_is_not_axiom(self):
        goal=Goal((),j.num(4),j.INT)
        self.assertFalse(valid_plan(Plan('AssumeWithoutPremise',goal),()))

    def test_plan_unsound_type_is_rejected(self):
        target=Goal((),j.num(4),j.arrow(j.INT,j.INT))
        self.assertFalse(valid_plan(Plan('IntegerLiteral',target),()))

    def test_closed_plan_without_premises(self):
        goal=Goal((),j.num(42),j.INT)
        closed=Closed((),goal,Plan('IntegerLiteral',goal))
        self.assertTrue(j.verify((),goal.expr,goal.ty,substitute(closed,())))

    def test_lambda_premise_cannot_live_in_outer_context(self):
        body=j.num(3)
        closed=make_lambda_closed((),j.INT,body)
        wrong=Plan('Lambda',closed.goal,(Plan('UsePremise',Goal((),body,j.INT),slot=0),))
        self.assertFalse(valid_plan(wrong,closed.telescope))

    def test_lambda_wrong_codomain(self):
        body=j.at(j.INT,0)
        closed=make_lambda_closed((),j.INT,body)
        wrong=Goal((),closed.goal.expr,j.arrow(j.INT,j.arrow(j.INT,j.INT)))
        self.assertFalse(valid_plan(Plan('Lambda',wrong,closed.plan.children),closed.telescope))

    def test_premise_slot_is_positional_not_by_name(self):
        g=Goal((),j.num(2),j.INT)
        self.assertTrue(valid_plan(Plan('UsePremise',g,slot=0),(g,g)))
        self.assertTrue(valid_plan(Plan('UsePremise',g,slot=1),(g,g)))
        self.assertFalse(valid_plan(Plan('UsePremise',g,slot=2),(g,g)))

    def test_reject_wrong_shadowed_variable(self):
        g=(j.INT,j.INT)
        first=j.at(j.INT,0)
        second=j.at(j.INT,1)
        p=Goal(g,first,j.INT)
        q=Goal(g,second,j.INT)
        self.assertFalse(valid_plan(Plan('UsePremise',p,slot=1),(p,q)))

    def test_shadowing_lambda_checked(self):
        g=(j.INT,)
        body=j.sum_(j.at(j.INT,1),j.at(j.INT,0))
        closed=make_lambda_closed(g,j.INT,body)
        actual=instantiate_family(lambda_family(),[('Context',g),('Type',j.INT),('Expression',body)],(evidence_for(closed.telescope[0]),))
        self.assertTrue(j.verify(g,closed.goal.expr,closed.goal.ty,actual))
        tree=j.to_tree(actual)
        self.assertIn('v0 : Int',tree)
        self.assertIn('v1 : Int',tree)

    def test_type_metas_constrain_expression_scope(self):
        fun_ty=j.arrow(j.INT,j.INT)
        body=j.num(1)
        closed=make_lambda_closed((),fun_ty,body)
        actual=instantiate_family(lambda_family(),[('Context',()),('Type',fun_ty),('Expression',body)],(evidence_for(closed.telescope[0]),))
        self.assertTrue(j.verify((),closed.goal.expr,closed.goal.ty,actual))

    def test_variable_only_plan(self):
        g=(j.INT,)
        goal=Goal(g,j.at(j.INT,0),j.INT)
        result=substitute(Closed((),goal,Plan('Variable',goal)),())
        self.assertTrue(j.verify(g,goal.expr,j.INT,result))

    def test_application_plan(self):
        fun=j.lam(j.INT,j.at(j.INT,0))
        arg=j.num(4)
        f=Goal((),fun,j.arrow(j.INT,j.INT))
        x=Goal((),arg,j.INT)
        goal=Goal((),j.call(fun,arg),j.INT)
        plan=Plan('Application',goal,(Plan('UsePremise',f,slot=0),Plan('UsePremise',x,slot=1)))
        evidence=substitute(Closed((f,x),goal,plan),(evidence_for(f),evidence_for(x)))
        self.assertTrue(j.verify((),goal.expr,j.INT,evidence))

    def test_application_wrong_domain(self):
        fun=j.lam(j.INT,j.at(j.INT,0)); arg=j.num(3)
        f=Goal((),fun,j.arrow(j.arrow(j.INT,j.INT),j.INT))
        x=Goal((),arg,j.INT)
        goal=Goal((),j.call(fun,arg),j.INT)
        self.assertFalse(valid_plan(Plan('Application',goal,(Plan('UsePremise',f,slot=0),Plan('UsePremise',x,slot=1))),(f,x)))

    def test_625_concrete_plus_instantiations(self):
        fam=plus_family()
        for n,m in itertools.product(range(-12,13),repeat=2):
            a,b=j.num(n),j.num(m)
            got=instantiate_family(fam,[('Context',()),('Expression',a),('Expression',b)],
                                   (evidence_for(Goal((),a,j.INT)),evidence_for(Goal((),b,j.INT))))
            self.assertTrue(j.verify((),j.sum_(a,b),j.INT,got))

    def test_nested_plan_composition(self):
        a,b,c=j.num(1),j.num(2),j.num(3)
        pa,pb,pc=Goal((),a,j.INT),Goal((),b,j.INT),Goal((),c,j.INT)
        inner=Goal((),j.sum_(a,b),j.INT)
        outer=Goal((),j.sum_(inner.expr,c),j.INT)
        root=Plan('Plus',outer,(
            Plan('Plus',inner,(Plan('UsePremise',pa,slot=0),Plan('UsePremise',pb,slot=1))),
            Plan('UsePremise',pc,slot=2)))
        evidence=substitute(Closed((pa,pb,pc),outer,root),tuple(evidence_for(p) for p in (pa,pb,pc)))
        self.assertTrue(j.verify((),outer.expr,j.INT,evidence))

    def test_wrong_context_does_not_count_as_premise(self):
        p=Goal((j.INT,),j.num(1),j.INT)
        plan=Plan('UsePremise',Goal((),j.num(1),j.INT),slot=0)
        self.assertFalse(valid_plan(plan,(p,)))


class MonadSourceContractTests(unittest.TestCase):
    def test_real_dependent_indices(self):
        for fragment in ('data PremiseMember :: PremiseTel -> (gamma : Scope) -> JudgedExpr gamma -> Ty -> Type',
                         'data RulePlan :: PremiseTel -> (gamma : Scope) -> JudgedExpr gamma -> Ty -> Type',
                         'data Instantiation :: (family : SchemaFamily) -> Type'):
            self.assertIn(fragment,SOURCE)

    def test_three_metavariable_kinds(self):
        for fragment in ('BindContext : String -> (Scope -> SchemaFamily)',
                         'BindType : String -> (Ty -> SchemaFamily)',
                         'BindExpression : (gamma : Scope) -> String ->'):
            self.assertIn(fragment,SOURCE)

    def test_only_existing_derives_constructors(self):
        for fragment in ('DVariable a position','DInteger n','DPlus left right','DLambda domain body codomain',
                         'DApplication function argument domain codomain'):
            self.assertIn(fragment,SOURCE)

    def test_exact_evidence_spine(self):
        self.assertIn('PremiseEvidence (AddPremise gamma expression ty rest)',SOURCE)
        self.assertIn('PremiseMember (AddPremise gamma expression ty rest)',SOURCE)

    def test_independent_checker_boundary(self):
        self.assertIn('checked-evidence gamma expression ty candidate',SOURCE)
        self.assertNotIn('Proof -> Proof',SOURCE)

    def test_schema_rules_still_come_from_existing_indexed_calculus(self):
        source=(ROOT/'Logic/Derivation/Schema.mon').read_text()
        for ctor in ('DVariable a position','DInteger n',
                     'DPlus left right lhs rhs','DLambda domain body codomain premise',
                     'DApplication function argument domain codomain'):
            self.assertIn(ctor,source)
        self.assertIn('checked-evidence gamma expression ty',source)

    def test_unicode_paper_org_highlighting(self):
        self.assertNotIn('`',SOURCE)
        self.assertIn('────────────────────────',SOURCE)
        self.assertIn('=RulePlan Π Γ e A=',SOURCE)

    def test_no_unsound_assertion(self):
        for text in ('axiom ', 'postulate ', 'unsafe-cast ', 'assume-derives '):
            self.assertNotIn('\n'+text,SOURCE)
        self.assertIn('no new ambient axioms',PAPER.lower())

    def test_pretty_source_examples(self):
        self.assertIn('define plus-family :: SchemaFamily',SOURCE)
        self.assertIn('define lambda-family :: SchemaFamily',SOURCE)
        self.assertIn('instance Show SchemaEvaluation',SOURCE)

    def test_binder_aware_premise(self):
        self.assertIn('AddPremise (Push domain gamma) body TInt',SOURCE)
        self.assertIn('BindExpression (Push domain gamma)',SOURCE)


if __name__ == '__main__':
    unittest.main()
