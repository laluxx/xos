"""Independent finite-rule-schema oracle for Logic.Derivation.Schema.

This test is not a Monad compiler. It checks the typed premise/conclusion
contract against Cycle 03's *separate* certificate verifier, and audits the
source for a fail-closed trust boundary.
"""
from dataclasses import dataclass
from pathlib import Path
import itertools
import re
import unittest

import test_exact_judgment_reference as j

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / 'Logic/Derivation/Schema.mon').read_text()

SCHEMAS = ('Variable', 'IntegerLiteral', 'Plus', 'Lambda', 'Application')
PREMISES = dict(zip(SCHEMAS, (0, 0, 2, 1, 2)))


@dataclass(frozen=True)
class Instance:
    gamma: tuple
    expr: j.Expr
    ty: object
    schema: str
    children: tuple
    evidence: j.Evidence


def instantiate(gamma, expr, ty, schema, child_instances=()):
    """Build a one-step rule ONLY with correctly indexed, verified premises."""
    if schema not in PREMISES or len(child_instances) != PREMISES[schema]:
        return None
    if not j.syntactic_scope(gamma, expr):
        return None
    tag = expr.tag
    if schema == 'Variable':
        if tag != 'At' or not j.type_equal(ty, expr.args[0]):
            return None
        level = len(gamma) - expr.args[1] - 1
        certificate = j.Evidence('Variable', payload=(ty, level))
    elif schema == 'IntegerLiteral':
        if tag != 'Constant' or not j.type_equal(ty, j.INT):
            return None
        certificate = j.Evidence('IntegerLiteral', payload=expr.args[0])
    elif schema == 'Plus':
        if tag != 'Sum' or not j.type_equal(ty, j.INT):
            return None
        a, b = child_instances
        if (a.gamma != gamma or b.gamma != gamma or
            a.expr != expr.args[0] or b.expr != expr.args[1] or
            not j.type_equal(a.ty, j.INT) or not j.type_equal(b.ty, j.INT)):
            return None
        certificate = j.Evidence('Plus', (a.evidence, b.evidence))
    elif schema == 'Lambda':
        if tag != 'Binder' or not (isinstance(ty, tuple) and len(ty)==3 and ty[0]=='Arrow'):
            return None
        domain, body = expr.args
        if not j.type_equal(domain, ty[1]):
            return None
        (child,) = child_instances
        if (child.gamma != gamma+(domain,) or child.expr != body or
            not j.type_equal(child.ty, ty[2])):
            return None
        certificate = j.Evidence('Lambda', (child.evidence,), domain)
    elif schema == 'Application':
        if tag != 'Call': return None
        function, argument = expr.args
        f, x = child_instances
        if (f.gamma != gamma or x.gamma != gamma or
            f.expr != function or x.expr != argument or
            not (isinstance(f.ty, tuple) and len(f.ty)==3 and f.ty[0]=='Arrow') or
            not j.type_equal(f.ty[1], x.ty) or not j.type_equal(f.ty[2], ty)):
            return None
        certificate = j.Evidence('Application', (f.evidence, x.evidence))
    else:
        return None
    if not j.verify(gamma, expr, ty, certificate):
        return None
    return Instance(gamma, expr, ty, schema, tuple(child_instances), certificate)


def root_query(gamma, expr, expected, schema, fuel):
    result = j.check(gamma, expr, expected, fuel)
    if isinstance(result, j.Unsolved):
        return ('Unknown' if result.reason == 'OutOfFuel' else 'Rejected', result.reason)
    if not j.verify(gamma, expr, expected, result.evidence):
        return 'Rejected', 'InvalidCertificate'
    if result.evidence.rule != schema:
        return 'Rejected', 'WrongRoot'
    return 'Solved', result.evidence


class SchemaReferenceTests(unittest.TestCase):
    def test_five_admissible_schemas(self):
        self.assertEqual(len(SCHEMAS), 5)
    def test_arities(self):
        self.assertEqual(PREMISES, dict(Variable=0,IntegerLiteral=0,Plus=2,Lambda=1,Application=2))
    def test_integer_intro(self):
        self.assertEqual(instantiate((),j.num(3),j.INT,'IntegerLiteral').schema,'IntegerLiteral')
    def test_variable_intro(self):
        self.assertEqual(instantiate((j.INT,),j.at(j.INT,0),j.INT,'Variable').schema,'Variable')
    def test_integer_wrong_type(self):
        self.assertIsNone(instantiate((),j.num(3),j.arrow(j.INT,j.INT),'IntegerLiteral'))
    def test_variable_wrong_scope(self):
        self.assertIsNone(instantiate((),j.at(j.INT,0),j.INT,'Variable'))
    def test_variable_wrong_type(self):
        self.assertIsNone(instantiate((j.INT,),j.at(j.INT,0),j.arrow(j.INT,j.INT),'Variable'))
    def test_plus(self):
        l=instantiate((),j.num(1),j.INT,'IntegerLiteral')
        r=instantiate((),j.num(3),j.INT,'IntegerLiteral')
        self.assertIsNotNone(instantiate((),j.sum_(j.num(1),j.num(3)),j.INT,'Plus',(l,r)))
    def test_plus_missing_premise(self):
        l=instantiate((),j.num(1),j.INT,'IntegerLiteral')
        self.assertIsNone(instantiate((),j.sum_(j.num(1),j.num(3)),j.INT,'Plus',(l,)))
    def test_plus_swapped_premises(self):
        l=instantiate((),j.num(1),j.INT,'IntegerLiteral')
        r=instantiate((),j.num(3),j.INT,'IntegerLiteral')
        self.assertIsNone(instantiate((),j.sum_(j.num(1),j.num(3)),j.INT,'Plus',(r,l)))
    def test_plus_claimed_function_type(self):
        l=instantiate((),j.num(1),j.INT,'IntegerLiteral')
        self.assertIsNone(instantiate((),j.sum_(j.num(1),j.num(1)),j.arrow(j.INT,j.INT),'Plus',(l,l)))
    def test_lambda_discharge(self):
        variable=instantiate((j.INT,),j.at(j.INT,0),j.INT,'Variable')
        body=j.at(j.INT,0)
        self.assertIsNotNone(instantiate((),j.lam(j.INT,body),j.arrow(j.INT,j.INT),'Lambda',(variable,)))
    def test_lambda_requires_extended_context(self):
        invalid=instantiate((j.INT,),j.at(j.INT,0),j.INT,'Variable')
        self.assertIsNone(instantiate((j.INT,),j.lam(j.INT,j.at(j.INT,0)),j.arrow(j.INT,j.INT),'Lambda',(invalid,)))
    def test_lambda_body_type_mismatch(self):
        variable=instantiate((j.INT,),j.at(j.INT,0),j.INT,'Variable')
        self.assertIsNone(instantiate((),j.lam(j.INT,j.at(j.INT,0)),j.arrow(j.INT,j.arrow(j.INT,j.INT)),'Lambda',(variable,)))
    def test_application(self):
        body=instantiate((j.INT,),j.at(j.INT,0),j.INT,'Variable')
        function=j.lam(j.INT,j.at(j.INT,0))
        f=instantiate((),function,j.arrow(j.INT,j.INT),'Lambda',(body,))
        x=instantiate((),j.num(2),j.INT,'IntegerLiteral')
        self.assertIsNotNone(instantiate((),j.call(function,j.num(2)),j.INT,'Application',(f,x)))
    def test_application_wrong_expected(self):
        body=instantiate((j.INT,),j.at(j.INT,0),j.INT,'Variable')
        function=j.lam(j.INT,j.at(j.INT,0))
        f=instantiate((),function,j.arrow(j.INT,j.INT),'Lambda',(body,))
        x=instantiate((),j.num(2),j.INT,'IntegerLiteral')
        self.assertIsNone(instantiate((),j.call(function,j.num(2)),j.arrow(j.INT,j.INT),'Application',(f,x)))
    def test_application_function_not_callable(self):
        a=instantiate((),j.num(1),j.INT,'IntegerLiteral')
        b=instantiate((),j.num(2),j.INT,'IntegerLiteral')
        self.assertIsNone(instantiate((),j.call(j.num(1),j.num(2)),j.INT,'Application',(a,b)))
    def test_nonexistent_schema_rejected(self):
        self.assertIsNone(instantiate((),j.num(1),j.INT,'Axiom'))
    def test_unknown_premises_rejected(self):
        self.assertIsNone(instantiate((),j.num(1),j.INT,'IntegerLiteral',(None,)))
    def test_exact_unicode_plus_tree(self):
        expression=j.sum_(j.num(1),j.num(3))
        status, result=root_query((),expression,j.INT,'Plus',16)
        self.assertEqual(status,'Solved')
        self.assertEqual(j.to_tree(result), 'Derivation\n└── Plus\n    ├── IntegerLiteral\n    │   └── 1 : Int\n    └── IntegerLiteral\n        └── 3 : Int\n')
    def test_wrong_root_rejected(self):
        self.assertEqual(root_query((),j.num(3),j.INT,'Plus',8),('Rejected','WrongRoot'))
    def test_fuel_exhaustion_unknown(self):
        self.assertEqual(root_query((),j.num(3),j.INT,'IntegerLiteral',0),('Unknown','OutOfFuel'))
    def test_mismatched_result_rejected(self):
        self.assertEqual(root_query((),j.num(3),j.arrow(j.INT,j.INT),'IntegerLiteral',8),('Rejected','TypeMismatch'))
    def test_bad_application_rejected(self):
        self.assertEqual(root_query((),j.call(j.num(3),j.num(4)),j.INT,'Application',8),('Rejected','InvalidApplication'))
    def test_shadowed_levels_distinct(self):
        ctx=(j.INT,j.INT)
        inner=instantiate(ctx,j.at(j.INT,0),j.INT,'Variable')
        outer=instantiate(ctx,j.at(j.INT,1),j.INT,'Variable')
        self.assertEqual(inner.evidence.payload[1],1)
        self.assertEqual(outer.evidence.payload[1],0)
    def test_all_two_literal_pairs(self):
        for x,y in itertools.product(range(-2,3),repeat=2):
            l=instantiate((),j.num(x),j.INT,'IntegerLiteral')
            r=instantiate((),j.num(y),j.INT,'IntegerLiteral')
            item=instantiate((),j.sum_(j.num(x),j.num(y)),j.INT,'Plus',(l,r))
            self.assertIsNotNone(item)
            self.assertTrue(j.verify(item.gamma,item.expr,item.ty,item.evidence))


class SourceContractTests(unittest.TestCase):
    def test_true_indexed_family(self):
        self.assertIn('data RuleInstance :: (gamma : Scope) -> JudgedExpr gamma -> Ty -> Type',SOURCE)
    def test_untrusted_code_cannot_create_derivation(self):
        self.assertNotRegex(SOURCE, r'method instantiate\s*::[^;]+?Rule\s*->')
    def test_canonical_unicode_diagram(self):
        self.assertIn('render-schema-diagram :: Rule -> String', SOURCE)
        self.assertIn('instance Show Rule', SOURCE)
        self.assertIn('render-schema (rule-schema code)', SOURCE)
    def test_no_ambient_sealed_proof(self):
        self.assertNotRegex(SOURCE, r'(?m)^\s*(?:method|define)\s+\S+\s*::[^\n]*->\s*Proof\b')
    def test_body_built_only_from_known_rules(self):
        for name in ('DVariable','DInteger','DPlus','DLambda','DApplication'):
            self.assertRegex(SOURCE, r'(?s)\b'+name+r'\b')
    def test_right_structure(self):
        for tag in ('ByVariable','ByInteger','ByPlus','ByLambda','ByApplication'):
            self.assertGreaterEqual(SOURCE.count(tag),4)
    def test_explicit_search_uncertainty(self):
        self.assertIn('SearchFailed OutOfFuel',SOURCE)
    def test_source_uses_org_markers(self):
        self.assertNotIn('`',SOURCE)
    def test_bars_are_unicode(self):
        self.assertIn('Unicode ───',SOURCE)
    def test_declaration_has_no_ambient_schema_axiom(self):
        self.assertNotRegex(SOURCE,r'(?m)^\s*axiom\s+')
    def test_existing_judgment_remains_indexed_and_checked(self):
        src=(ROOT/'Logic/Derivation/Judgment.mon').read_text()
        for fragment in ('data Derives :: (gamma : Scope)',
                         'method decide-type ::',
                         'DApplication function argument domain codomain',
                         'check-derivation'):
            self.assertIn(fragment,src)


if __name__=='__main__':
    unittest.main()
