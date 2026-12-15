"""Independent executable reference for Cycle 03's exact-indexed calculus.

This Python checker is not Monad compilation, and does not import compiler
representations. It deliberately reconstructs types, expressions and rule
premises rather than trusting any claimed indices from the proposed GADT.
"""
from dataclasses import dataclass
from pathlib import Path
import itertools
import unittest

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT/'Logic/Derivation/Judgment.mon').read_text()
PAPER = (ROOT/'docs/Derivation-Judgment.org').read_text()
INT = 'Int'

def arrow(a, b): return ('Arrow', a, b)

@dataclass(frozen=True)
class Expr:
    tag: str
    args: tuple

def at(t, distance): return Expr('At', (t, distance))
def num(n): return Expr('Constant', (n,))
def sum_(a,b): return Expr('Sum', (a,b))
def lam(t,body): return Expr('Binder', (t,body))
def call(f,x): return Expr('Call', (f,x))

@dataclass(frozen=True)
class Evidence:
    rule: str
    premises: tuple = ()
    payload: object = None

@dataclass(frozen=True)
class Established:
    ty: object
    evidence: Evidence

@dataclass(frozen=True)
class Unsolved:
    reason: str

@dataclass(frozen=True)
class Request:
    gamma: tuple
    e: Expr
    ty: object
    fuel: int


def type_equal(a,b):
    # Constructors, not Python object identity or an untrusted Eq callback.
    if a == INT and b == INT: return True
    if isinstance(a,tuple) and isinstance(b,tuple) and len(a)==len(b)==3:
        return a[0]==b[0]=='Arrow' and type_equal(a[1],b[1]) and type_equal(a[2],b[2])
    return False


def syntactic_scope(gamma, e):
    t=e.tag
    if t=='At':
        ty,pos=e.args
        return isinstance(pos,int) and 0<=pos<len(gamma) and type_equal(gamma[-pos-1], ty)
    if t=='Constant': return isinstance(e.args[0],int)
    if t in ('Sum','Call'):
        return all(syntactic_scope(gamma,x) for x in e.args)
    if t=='Binder':
        ty,body=e.args
        return syntactic_scope(gamma+(ty,), body)
    return False


def derive(gamma,e,fuel):
    if fuel<=0: return Unsolved('OutOfFuel')
    if not syntactic_scope(gamma,e): return Unsolved('InvalidScope')
    if e.tag=='At':
        ty,distance=e.args
        return Established(ty, Evidence('Variable',payload=(ty,len(gamma)-1-distance)))
    if e.tag=='Constant': return Established(INT,Evidence('IntegerLiteral',payload=e.args[0]))
    if e.tag=='Sum':
        left,right=e.args
        a=derive(gamma,left,fuel-1)
        if isinstance(a,Unsolved): return a
        if not type_equal(a.ty,INT): return Unsolved('TypeMismatch')
        b=derive(gamma,right,fuel-1)
        if isinstance(b,Unsolved): return b
        if not type_equal(b.ty,INT): return Unsolved('TypeMismatch')
        return Established(INT,Evidence('Plus',(a.evidence,b.evidence)))
    if e.tag=='Binder':
        domain,body=e.args
        child=derive(gamma+(domain,),body,fuel-1)
        if isinstance(child,Unsolved): return child
        return Established(arrow(domain,child.ty),Evidence('Lambda',(child.evidence,),domain))
    if e.tag=='Call':
        f,x=e.args
        function=derive(gamma,f,fuel-1)
        if isinstance(function,Unsolved): return function
        if not(isinstance(function.ty,tuple) and len(function.ty)==3 and function.ty[0]=='Arrow'):
            return Unsolved('InvalidApplication')
        _,domain,codomain=function.ty
        argument=derive(gamma,x,fuel-1)
        if isinstance(argument,Unsolved): return argument
        if not type_equal(domain,argument.ty): return Unsolved('TypeMismatch')
        return Established(codomain,Evidence('Application',(function.evidence,argument.evidence)))
    return Unsolved('InvalidExpression')


def check(gamma,e,expected,fuel):
    inference=derive(gamma,e,fuel)
    if isinstance(inference,Unsolved): return inference
    return inference if type_equal(inference.ty,expected) else Unsolved('TypeMismatch')


def verify(gamma,e,expected,proof):
    """Independent checker: rejects malformed evidence and misclaimed indices."""
    if not syntactic_scope(gamma,e): return False
    if e.tag=='At':
        return proof.rule=='Variable' and proof.premises==() and proof.payload==(e.args[0],len(gamma)-1-e.args[1]) and type_equal(e.args[0],expected)
    if e.tag=='Constant':
        return proof.rule=='IntegerLiteral' and proof.premises==() and proof.payload==e.args[0] and type_equal(expected,INT)
    if e.tag=='Sum':
        return proof.rule=='Plus' and len(proof.premises)==2 and type_equal(expected,INT) and all(
            verify(gamma,sub,INT,p) for sub,p in zip(e.args,proof.premises))
    if e.tag=='Binder':
        domain,body=e.args
        return (proof.rule=='Lambda' and len(proof.premises)==1 and proof.payload==domain
                and isinstance(expected,tuple) and len(expected)==3 and expected[0]=='Arrow'
                and type_equal(expected[1],domain)
                and verify(gamma+(domain,),body,expected[2],proof.premises[0]))
    if e.tag=='Call':
        function,arg=e.args
        if proof.rule!='Application' or len(proof.premises)!=2: return False
        inferred=derive(gamma,function,1000)
        if not isinstance(inferred,Established) or not isinstance(inferred.ty,tuple) or inferred.ty[0]!='Arrow': return False
        domain,codomain=inferred.ty[1:]
        return (type_equal(codomain,expected)
                and verify(gamma,function,arrow(domain,codomain),proof.premises[0])
                and verify(gamma,arg,domain,proof.premises[1]))
    return False


def to_tree(proof):
    lines=['Derivation']
    def descend(d,prefix,last):
        glyph='└── ' if last else '├── '
        lines.append(prefix+glyph+d.rule)
        nextprefix=prefix+('    ' if last else '│   ')
        if d.rule=='Variable':
            ty, level=d.payload
            # Canonical names are lexical levels, not de Bruijn distances.
            lines.append(nextprefix+'└── '+f'v{level} : {ty}')
        elif d.rule=='IntegerLiteral':
            lines.append(nextprefix+'└── '+str(d.payload)+' : Int')
        else:
            for i,p in enumerate(d.premises): descend(p,nextprefix,i==len(d.premises)-1)
    descend(proof,'',True)
    return '\n'.join(lines)+'\n'

EXAMPLE=lam(INT,sum_(at(INT,0),num(3)))
EXPECTED=('Derivation\n└── Lambda\n    └── Plus\n'
          '        ├── Variable\n        │   └── v0 : Int\n'
          '        └── IntegerLiteral\n            └── 3 : Int\n')

class ExactJudgmentTests(unittest.TestCase):
    def test_example_synthesized(self): self.assertEqual(derive((),EXAMPLE,16).ty,arrow(INT,INT))
    def test_exact_tree(self): self.assertEqual(to_tree(derive((),EXAMPLE,16).evidence),EXPECTED)
    def test_example_independently_checked(self):
        result=check((),EXAMPLE,arrow(INT,INT),16)
        self.assertTrue(verify((),EXAMPLE,arrow(INT,INT),result.evidence))
    def test_first_class_request(self):
        request=Request((),EXAMPLE,arrow(INT,INT),16)
        self.assertEqual(check(request.gamma,request.e,request.ty,request.fuel).ty,request.ty)
    def test_type_mismatch_expected(self): self.assertEqual(check((),EXAMPLE,INT,16).reason,'TypeMismatch')
    def test_wrong_arithmetic(self): self.assertEqual(derive((),sum_(EXAMPLE,num(1)),16).reason,'TypeMismatch')
    def test_wrong_application(self): self.assertEqual(derive((),call(num(3),num(4)),16).reason,'InvalidApplication')
    def test_application_domain_mismatch(self):
        self.assertEqual(derive((),call(lam(INT,at(INT,0)),EXAMPLE),16).reason,'TypeMismatch')
    def test_function_application(self):
        e=call(lam(INT,sum_(at(INT,0),num(1))),num(22))
        r=check((),e,INT,16)
        self.assertTrue(verify((),e,INT,r.evidence))
    def test_empty_fuel_unknown(self): self.assertEqual(derive((),EXAMPLE,0).reason,'OutOfFuel')
    def test_negative_fuel_unknown(self): self.assertEqual(derive((),EXAMPLE,-5).reason,'OutOfFuel')
    def test_insufficient_child_fuel_unknown(self): self.assertEqual(derive((),EXAMPLE,2).reason,'OutOfFuel')
    def test_deep_enough_fuel(self): self.assertIsInstance(derive((),EXAMPLE,4),Established)
    def test_invalid_scope_rejected(self): self.assertEqual(derive((),at(INT,0),15).reason,'InvalidScope')
    def test_negative_position_rejected(self): self.assertEqual(derive((INT,),at(INT,-1),16).reason,'InvalidScope')
    def test_wrong_variable_type_rejected(self):
        self.assertEqual(derive((INT,),at(arrow(INT,INT),0),16).reason,'InvalidScope')
    def test_distinct_same_type_positions(self):
        e=lam(INT,lam(INT,sum_(at(INT,1),at(INT,0))))
        self.assertTrue(verify((),e,arrow(INT,arrow(INT,INT)),derive((),e,20).evidence))
    def test_renderer_distinguishes_shadowed_coordinates(self):
        e=lam(INT,lam(INT,sum_(at(INT,1),at(INT,0))))
        tree=to_tree(derive((),e,16).evidence)
        self.assertIn('v0 : Int',tree)
        self.assertIn('v1 : Int',tree)
    def test_nested_mismatched_scope(self):
        e=lam(INT,lam(arrow(INT,INT),sum_(at(INT,0),num(1))))
        self.assertEqual(derive((),e,20).reason,'InvalidScope')
    def test_open_context(self):
        e=sum_(at(INT,0),num(3))
        r=check((INT,),e,INT,16)
        self.assertTrue(verify((INT,),e,INT,r.evidence))
    def test_long_context(self):
        for depth in range(1,24):
            for pos in range(depth):
                e=at(INT,pos)
                self.assertTrue(verify((INT,)*depth,e,INT,derive((INT,)*depth,e,4).evidence))
    def test_forged_rule_name_rejected(self):
        self.assertFalse(verify((),num(3),INT,Evidence('Lambda')))
    def test_forged_leaf_payload_rejected(self):
        self.assertFalse(verify((),num(3),INT,Evidence('IntegerLiteral',payload=4)))
    def test_wrong_premises_rejected(self):
        self.assertFalse(verify((INT,),sum_(at(INT,0),num(3)),INT,
                                Evidence('Plus',(Evidence('IntegerLiteral',payload=1),Evidence('IntegerLiteral',payload=3)))))
    def test_wrong_conclusion_rejected(self):
        self.assertFalse(verify((),EXAMPLE,INT,derive((),EXAMPLE,10).evidence))
    def test_arity_two_call_is_not_unary(self):
        self.assertEqual(derive((),call(lam(INT,lam(INT,at(INT,1))),num(4)),10).ty,arrow(INT,INT))
    def test_equality_is_structural(self):
        self.assertTrue(type_equal(arrow(INT,arrow(INT,INT)),arrow(INT,arrow(INT,INT))))
        self.assertFalse(type_equal(arrow(INT,INT),arrow(arrow(INT,INT),INT)))
    def test_uses_all_five_rules(self):
        e=call(lam(INT,sum_(at(INT,0),num(2))),num(4))
        r=derive((),e,16)
        self.assertTrue(verify((),e,INT,r.evidence))
        self.assertEqual({v for v in ['Application','Lambda','Plus','Variable','IntegerLiteral']
                          if v in to_tree(r.evidence)},set(['Application','Lambda','Plus','Variable','IntegerLiteral']))
    def test_type_check_on_many_terms(self):
        for n in range(-10,11):
            e=lam(INT,sum_(at(INT,0),num(n)))
            r=check((),e,arrow(INT,INT),8)
            self.assertTrue(verify((),e,arrow(INT,INT),r.evidence))
    def test_source_has_real_expression_index(self):
        self.assertIn('data Derives :: (gamma : Scope) -> JudgedExpr gamma -> Ty -> Type',SOURCE)
        self.assertIn('Derives gamma (Sum left right) TInt',SOURCE)
        self.assertIn('Derives gamma (Call function argument) codomain',SOURCE)
        self.assertIn('Derives gamma (Binder domain body) (Arrow domain codomain)',SOURCE)
    def test_source_has_constructive_equality_not_boolean_cast(self):
        self.assertIn('data SameTy :: Ty -> Ty -> Type',SOURCE)
        self.assertIn('ReflTy : SameTy ty ty',SOURCE)
        self.assertIn('decide-type actual expected',SOURCE)
        self.assertIn('| ReflTy -> Solved derivation',SOURCE)
    def test_unicode_renderer_is_show_instance_for_search_outcome(self):
        self.assertIn('instance Show JudgmentOutcome',SOURCE)
        self.assertIn('render result -> render-outcome result',SOURCE)
        self.assertIn('Unknown: OutOfFuel',SOURCE)
    def test_first_class_goal_packages_indices(self):
        self.assertIn('data JudgmentRequest :: Type',SOURCE)
        self.assertIn('CheckedJudgment gamma expression expected ->',SOURCE)
    def test_independent_cycle01_gate(self):
        self.assertIn('if check-derivation',SOURCE)
        self.assertIn('(quote-expression gamma expression) ty)',SOURCE)
        self.assertNotIn('data Proof',SOURCE)
        self.assertNotIn('promote-proof',SOURCE)
    def test_source_uses_one_binding_for_named_params(self):
        self.assertIn('method decide-type :: (left : Ty) -> (right : Ty)',SOURCE)
        self.assertIn('  TInt TInt -> ReflTy',SOURCE)
        self.assertNotIn('case (left, right) of',SOURCE)
    def test_source_has_unicode_rule_not_ascii_bars(self):
        self.assertIn('────────────────────────────',SOURCE)
        self.assertIn('Γ ⊢',SOURCE)
        self.assertIn('=SameTy A B=',SOURCE)
    def test_paper_separates_proofs_and_search(self):
        self.assertIn('NOT evidence',PAPER)
        self.assertIn('OutOfFuel',PAPER)
        self.assertIn('native monadc',PAPER)

if __name__ == '__main__': unittest.main(verbosity=2)
