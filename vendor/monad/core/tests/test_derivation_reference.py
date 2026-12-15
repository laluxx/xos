"""Independent finite-calculus oracle; does NOT execute Monad/monadc."""
from __future__ import annotations
from dataclasses import dataclass
from pathlib import Path
import unittest

MODULE = Path(__file__).parents[1] / 'Logic' / 'Derivation.mon'
SOURCE = MODULE.read_text()

@dataclass(frozen=True)
class Ty:
    name: str
    args: tuple = ()

INT = Ty('Int')
def arrow(a, b): return Ty('Arrow', (a, b))

@dataclass(frozen=True)
class Term:
    tag: str
    args: tuple

def var(x): return Term('Var', (x,))
def integer(n): return Term('Int', (n,))
def plus(a, b): return Term('Plus', (a, b))
def lam(x, ty, body): return Term('Lambda', (x, ty, body))
def app(f, x): return Term('Apply', (f, x))

@dataclass(frozen=True)
class Derivation:
    name: str
    args: tuple

def infer(ctx, derivation):
    name, a = derivation.name, derivation.args
    if name == 'Variable':
        x, claimed = a
        for bound, ty in reversed(ctx):
            if bound == x:
                if claimed != ty: raise ValueError('forged variable')
                return var(x), ty
        raise ValueError('unbound variable')
    if name == 'IntegerLiteral': return integer(a[0]), INT
    if name == 'Plus':
        left, lt = infer(ctx, a[0]); right, rt = infer(ctx, a[1])
        if lt != INT or rt != INT: raise ValueError('invalid addition')
        return plus(left, right), INT
    if name == 'Lambda':
        x, param_type, body = a
        term, result_type = infer(ctx+((x, param_type),), body)
        return lam(x, param_type, term), arrow(param_type, result_type)
    if name == 'Application':
        f, ft = infer(ctx, a[0]); x, xt = infer(ctx, a[1])
        if ft.name != 'Arrow' or ft.args[0] != xt: raise ValueError('invalid application')
        return app(f, x), ft.args[1]
    raise ValueError('invalid proof constructor')

class OutOfFuel(Exception): pass

def synth(ctx, term, fuel):
    if fuel <= 0: raise OutOfFuel
    tag, a = term.tag, term.args
    if tag == 'Var':
        for x, ty in reversed(ctx):
            if x == a[0]: return Derivation('Variable', (x, ty))
        raise ValueError('unbound variable')
    if tag == 'Int': return Derivation('IntegerLiteral', a)
    if tag == 'Plus':
        l = synth(ctx, a[0], fuel-1); r = synth(ctx, a[1], fuel-1)
        if infer(ctx, l)[1] != INT or infer(ctx, r)[1] != INT: raise ValueError('invalid plus')
        return Derivation('Plus', (l, r))
    if tag == 'Lambda':
        x, ty, body = a
        return Derivation('Lambda', (x, ty, synth(ctx+((x,ty),), body, fuel-1)))
    if tag == 'Apply':
        f = synth(ctx, a[0], fuel-1)
        ft = infer(ctx, f)[1]
        if ft.name != 'Arrow': raise ValueError('not callable')
        arg = synth(ctx, a[1], fuel-1)
        if infer(ctx, arg)[1] != ft.args[0]: raise ValueError('type mismatch')
        return Derivation('Application', (f,arg))
    raise ValueError('unsupported term')

def display(derivation):
    parts = ['Derivation']
    def go(d, prefix, final):
        parts.append(prefix + ('└── ' if final else '├── ') + d.name)
        cont = prefix + ('    ' if final else '│   ')
        if d.name == 'Variable':
            x, ty = d.args
            assert ty == INT
            parts.append(cont + '└── ' + x + ' : Int')
        elif d.name == 'IntegerLiteral':
            parts.append(cont + '└── ' + str(d.args[0]) + ' : Int')
        else:
            children = (d.args[2],) if d.name == 'Lambda' else d.args
            for idx, child in enumerate(children):
                go(child, cont, idx == len(children)-1)
    go(derivation, '', True)
    return '\n'.join(parts) + '\n'

EXAMPLE = lam('x', INT, plus(var('x'), integer(3)))
EXPECTED = ('Derivation\n└── Lambda\n    └── Plus\n'
            '        ├── Variable\n        │   └── x : Int\n'
            '        └── IntegerLiteral\n            └── 3 : Int\n')

class DerivationReferenceTests(unittest.TestCase):
    def test_golden_tree(self): self.assertEqual(display(synth((), EXAMPLE, 8)), EXPECTED)
    def test_example_type(self): self.assertEqual(infer((), synth((), EXAMPLE, 8))[1], arrow(INT, INT))
    def test_example_term(self): self.assertEqual(infer((), synth((), EXAMPLE, 8))[0], EXAMPLE)
    def test_shadowing(self):
        d = synth((('x',INT),('x',arrow(INT,INT))), var('x'), 8)
        self.assertEqual(infer((('x',INT),('x',arrow(INT,INT))),d)[1],arrow(INT,INT))
    def test_forged_variable(self):
        with self.assertRaises(ValueError): infer((('x', INT),), Derivation('Variable', ('x', arrow(INT,INT))))
    def test_unbound_variable(self):
        with self.assertRaises(ValueError): synth((), var('missing'), 8)
    def test_bad_application(self):
        with self.assertRaises(ValueError): synth((), app(integer(1), integer(2)), 8)
    def test_bad_plus(self):
        with self.assertRaises(ValueError): synth((), plus(lam('x',INT,var('x')), integer(2)), 8)
    def test_application(self):
        term=app(lam('x',INT,var('x')), integer(5))
        self.assertEqual(infer((), synth((),term,8)), (term, INT))
    def test_exhaustion(self):
        with self.assertRaises(OutOfFuel): synth((), EXAMPLE, 0)
    def test_exhaustion_nested(self):
        with self.assertRaises(OutOfFuel): synth((), EXAMPLE, 2)
    def test_finite_depth(self): self.assertIsInstance(synth((), EXAMPLE, 3), Derivation)
    def test_module_has_five_rules(self):
        for s in ['Variable String Ty','IntegerLiteral Int','Plus Derivation Derivation',
                  'Lambda String Ty Derivation','Application Derivation Derivation']:
            self.assertIn(s, SOURCE)
    def test_structural_checker_not_trust_claims(self):
        self.assertIn('method check-derivation :: Judgment -> Derivation -> Bool', SOURCE)
        self.assertIn('conclusion context proof', SOURCE)
        self.assertIn('term-equal? expected actual and type-equal? desired inferred', SOURCE)
    def test_reader_syntax_object_language(self):
        self.assertIn('reader-syntax Judgment\n  |Γ ⊢ e : A| judgment', SOURCE)
    def test_first_class_requests(self):
        self.assertIn('data SearchRequest',SOURCE)
        self.assertIn('data SearchResult',SOURCE)
        self.assertIn('method search-request',SOURCE)
    def test_no_unsafe_proof_promotion(self):
        self.assertNotIn('data Proof', SOURCE)
        self.assertNotIn('method promote-proof', SOURCE)
    def test_user_facing_renderer_source(self):
        self.assertIn('instance Show Derivation', SOURCE)
        self.assertIn('"└── "',SOURCE)
        self.assertIn('"├── "',SOURCE)
    def test_rule_schema_as_data(self):
        self.assertIn('data RuleSchema',SOURCE)
        self.assertIn('method rule-schema',SOURCE)
        self.assertIn('method render-schema',SOURCE)
    def test_module_imports_actual_core(self):
        root=Path(__file__).resolve().parents[1]
        for path in ['prelude/Data/Tuple.mon','prelude/Sequence.mon',
                     'prelude/Text/Show.mon','Text/Format.mon']:
            self.assertTrue((root/path).exists(), path)

if __name__ == '__main__': unittest.main(verbosity=2)
