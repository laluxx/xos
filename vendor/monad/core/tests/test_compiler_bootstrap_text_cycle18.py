"""Cycle 18 independent reference model / parser and alpha-ABI tests.

This executes PYTHON, not Monad. The original Agda kernel and code generator
are not simulated or marked as validated. The model deliberately requires an
externally supplied original source IR; no source proof is inferred from text.
"""

from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import random
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "Compiler/Bootstrap/Text"


class Reject(ValueError):
    pass


@dataclass(frozen=True)
class Token:
    word: str
    offset: int
    line: int
    col: int


@dataclass(frozen=True)
class Expr:
    tag: str
    value: object
    args: tuple['Expr', ...] = ()


@dataclass(frozen=True)
class Def:
    name: str
    params: tuple[str, ...]
    types: tuple[str, ...]
    body: Expr


@dataclass(frozen=True)
class Module:
    name: str
    defs: tuple[Def, ...]


@dataclass(frozen=True)
class IR:
    name: str
    params: tuple[int, ...]
    imports: tuple[tuple[str, int], ...]
    instructions: tuple[tuple, ...]
    returned: tuple
    block: int = 0


def lex(text: str) -> list[Token]:
    """Strict scanner: Python indices are Unicode scalar positions."""
    pos = 0
    line = col = 1
    tokens: list[Token] = []

    def advance(n: int):
        nonlocal pos, line, col
        for ch in text[pos:pos+n]:
            if ch == '\n':
                line, col = line + 1, 1
            else:
                col += 1
        pos += n

    def block_comment():
        depth = 0
        while pos < len(text):
            if text.startswith('{-', pos):
                depth += 1
                advance(2)
            elif text.startswith('-}', pos):
                depth -= 1
                advance(2)
                if depth == 0:
                    return
            else:
                advance(1)
        raise Reject("unterminated comment")

    while pos < len(text):
        ch = text[pos]
        if ch in ' \t\r\n':
            advance(1)
        elif text.startswith('--', pos):
            while pos < len(text) and text[pos] != '\n':
                advance(1)
        elif text.startswith('{-', pos):
            block_comment()
        else:
            tok = Token('', pos, line, col)
            if ch in ':=(),;':
                tokens.append(Token(ch, tok.offset, tok.line, tok.col))
                advance(1)
            elif text.startswith('->', pos):
                tokens.append(Token('->', tok.offset, tok.line, tok.col))
                advance(2)
            elif ch == '-':
                tokens.append(Token('-', tok.offset, tok.line, tok.col))
                advance(1)
            elif ('A' <= ch <= 'Z') or ('a' <= ch <= 'z') or ch == '_':
                m = re.match(r'[A-Za-z_][A-Za-z0-9_.]*', text[pos:])
                assert m
                tokens.append(Token(m.group(), tok.offset, tok.line, tok.col))
                advance(len(m.group()))
            elif '0' <= ch <= '9':
                m = re.match(r'[0-9]+', text[pos:])
                assert m
                tokens.append(Token(m.group(), tok.offset, tok.line, tok.col))
                advance(len(m.group()))
            else:
                raise Reject(f"illegal Unicode scalar U+{ord(ch):04x}")
    return tokens


OPS = {'copy': 1, 'add': 2, 'sub': 2, 'mul': 2, 'negate': 1,
       'bitAnd': 2, 'bitOr': 2, 'bitXor': 2}
RESERVED = {'module', 'where', 'Signed64', 'data', 'import', 'open',
            'primitive', 'opaque', 'let', 'in', 'with', 'case', 'of'}
NAME = re.compile(r'[A-Za-z_][A-Za-z0-9_]*\Z')
MODULE_NAME = re.compile(r'[A-Za-z_][A-Za-z0-9_]*(\.[A-Za-z_][A-Za-z0-9_]*)*\Z')


class Parser:
    def __init__(self, tokens: list[Token], fuel=100):
        self.tokens = tokens
        self.index = 0
        self.fuel = fuel

    def peek(self):
        return self.tokens[self.index].word if self.index < len(self.tokens) else None

    def take(self):
        if self.index >= len(self.tokens):
            raise Reject('unexpected end of source')
        word = self.tokens[self.index].word
        self.index += 1
        return word

    def expect(self, expected):
        if self.take() != expected:
            raise Reject(f'expected {expected}')

    def expression(self, fuel):
        if not fuel:
            raise Reject('expression fuel exhausted')
        token = self.take()
        if token == '-':
            number = self.take()
            if not number.isascii() or not number.isdecimal():
                raise Reject('malformed signed literal')
            return Expr('lit', -int(number))
        if token.isascii() and token.isdecimal():
            return Expr('lit', int(token))
        if not NAME.fullmatch(token):
            raise Reject('malformed expression')
        if self.peek() != '(':
            return Expr('var', token)
        self.take()
        args = []
        if self.peek() != ')':
            while True:
                args.append(self.expression(fuel - 1))
                if self.peek() != ',':
                    break
                self.take()
        self.expect(')')
        return Expr('op' if token in OPS else 'call', token, tuple(args))

    def parse(self):
        self.expect('module')
        name = self.take()
        if not MODULE_NAME.fullmatch(name):
            raise Reject('invalid module name')
        self.expect('where')
        defs = []
        while self.peek() is not None:
            fname = self.take()
            if not NAME.fullmatch(fname) or fname in RESERVED or fname in OPS:
                raise Reject('invalid function name')
            self.expect(':')
            types = [self.take()]
            while self.peek() == '->':
                self.take()
                types.append(self.take())
            impl = self.take()
            if fname != impl:
                raise Reject('signature/definition name mismatch')
            params = []
            while self.peek() != '=':
                if self.peek() is None:
                    raise Reject('missing equals')
                params.append(self.take())
            self.expect('=')
            body = self.expression(self.fuel)
            if self.peek() == ';':
                self.take()
            if any(typ != 'Signed64' for typ in types):
                raise Reject('unsupported type')
            if len(params) != len(types) - 1:
                raise Reject('type arity does not match binders')
            if any(not NAME.fullmatch(p) or p in RESERVED or p in OPS for p in params):
                raise Reject('invalid binder')
            if len(set(params)) != len(params):
                raise Reject('duplicate binder')
            defs.append(Def(fname, tuple(params), tuple(types), body))
        if not defs or len({d.name for d in defs}) != len(defs):
            raise Reject('empty or duplicate module definitions')
        return Module(name, tuple(defs))


def lower(mod: Module) -> tuple[IR, ...]:
    providers = {d.name: len(d.params) for d in mod.defs}
    out = []
    for definition in mod.defs:
        instr = []
        imports = []
        params = {name: i for i, name in enumerate(definition.params)}

        def visit(expr: Expr):
            if expr.tag == 'lit':
                if not -(1 << 63) <= expr.value < (1 << 63):
                    raise Reject('out of range Signed64 literal')
                return ('lit', expr.value)
            if expr.tag == 'var':
                if expr.value not in params:
                    raise Reject('unbound variable')
                return ('param', params[expr.value])
            evaluated = tuple(visit(arg) for arg in expr.args)
            if expr.tag == 'op':
                if len(evaluated) != OPS[expr.value]:
                    raise Reject('primitive arity')
                tag = 'prim'
            else:
                if expr.value not in providers:
                    raise Reject('unknown callee')
                if len(evaluated) != providers[expr.value]:
                    raise Reject('call arity')
                tag = 'call'
                if expr.value not in imports:
                    imports.append(expr.value)
            target = len(instr)
            instr.append((tag, target, expr.value, evaluated))
            return ('local', target)

        result = visit(definition.body)
        out.append(IR(definition.name, tuple(range(len(params))),
                      tuple((n, providers[n]) for n in imports),
                      tuple(instr), result))
    return tuple(out)


def alpha_equal(text: IR, original: IR) -> bool:
    if text.name != original.name or len(text.params) != len(original.params):
        return False
    if len(set(text.params)) != len(text.params) or len(set(original.params)) != len(original.params):
        return False
    if len(set(text.imports)) != len(text.imports) or len(set(original.imports)) != len(original.imports):
        return False
    if set(text.imports) != set(original.imports):
        return False
    if len(text.instructions) != len(original.instructions):
        return False
    renaming = dict(zip(text.params, original.params))
    local = {}
    used_orig = set()

    def atom_eq(a, b):
        if a[0] != b[0]:
            return False
        if a[0] == 'lit':
            return a[1] == b[1]
        if a[0] == 'param':
            return renaming.get(a[1]) == b[1]
        if a[0] == 'local':
            return local.get(a[1]) == b[1]
        return False

    for a, b in zip(text.instructions, original.instructions):
        tag, tid, op, args = a
        otag, oid, oop, oargs = b
        if tag != otag or op != oop or len(args) != len(oargs):
            return False
        if not all(atom_eq(x, y) for x, y in zip(args, oargs)):
            return False
        if tid in local or oid in used_orig:
            return False
        local[tid] = oid
        used_orig.add(oid)
    return atom_eq(text.returned, original.returned)


def compare_to_frozen(text: str, original: tuple[IR, ...], fuel=100):
    module = Parser(lex(text), fuel=fuel).parse()
    functions = lower(module)
    if len(functions) != len(original):
        raise Reject('missing/extra source export')
    frozen = {f.name: f for f in original}
    if len(frozen) != len(original):
        raise Reject('duplicate original export')
    for f in functions:
        if f.name not in frozen or not alpha_equal(f, frozen[f.name]):
            raise Reject('source differs from frozen original')
    return True


SAMPLE = """module Bootstrap where
leaf : Signed64 -> Signed64
leaf x = add(x, 1)
main : Signed64
main = leaf(41)
"""
ORIGINAL = (
    IR('leaf', (37,), (), (('prim', 90, 'add', (('param', 37), ('lit', 1))),), ('local', 90), block=7),
    IR('main', (), (('leaf', 1),), (('call', 5, 'leaf', (('lit', 41),)),), ('local', 5), block=3),
)


class Cycle18ReferenceTests(unittest.TestCase):
    def test_real_module_declarations_resolve_and_match_original(self):
        self.assertTrue(compare_to_frozen(SAMPLE, ORIGINAL))

    def test_arbitrary_alpha_ids_do_not_matter(self):
        self.assertTrue(alpha_equal(lower(Parser(lex(SAMPLE)).parse())[0], ORIGINAL[0]))

    def test_whitespace_and_nested_comments_preserve_semantics(self):
        code = SAMPLE.replace('main :', '{- outer {- nested -} -}\nmain :')
        self.assertTrue(compare_to_frozen('-- header\n' + code, ORIGINAL))

    def test_nested_prefix_expressions_and_evaluation_order(self):
        text = 'module Test where\nf : Signed64\nf = sub(add(8, 3), negate(2))'
        f, = lower(Parser(lex(text)).parse())
        self.assertEqual([i[2] for i in f.instructions], ['add', 'negate', 'sub'])
        self.assertEqual(f.instructions[2][3], (('local', 0), ('local', 1)))

    def test_substitution_attack_changes_result(self):
        with self.assertRaises(Reject):
            compare_to_frozen(SAMPLE.replace('add(x, 1)', 'sub(x, 1)'), ORIGINAL)

    def test_call_argument_change(self):
        with self.assertRaises(Reject):
            compare_to_frozen(SAMPLE.replace('leaf(41)', 'leaf(42)'), ORIGINAL)

    def test_manifest_must_be_bijective(self):
        with self.assertRaises(Reject):
            compare_to_frozen(SAMPLE, ORIGINAL[:1])
        with self.assertRaises(Reject):
            compare_to_frozen(SAMPLE, ORIGINAL + ORIGINAL)

    def test_original_reordering_is_irrelevant(self):
        self.assertTrue(compare_to_frozen(SAMPLE, tuple(reversed(ORIGINAL))))

    def test_unbound_reference_rejected(self):
        with self.assertRaises(Reject):
            compare_to_frozen(SAMPLE.replace('add(x, 1)', 'add(y, 1)'), ORIGINAL)

    def test_shadowing_and_duplicate_definition_rejected(self):
        with self.assertRaises(Reject):
            compare_to_frozen(SAMPLE + '\nleaf : Signed64\nleaf = 0', ORIGINAL)
        with self.assertRaises(Reject):
            Parser(lex('module M where\nf : Signed64 -> Signed64 -> Signed64\nf x x = x')).parse()

    def test_signature_must_match_implementation(self):
        with self.assertRaises(Reject):
            Parser(lex('module M where\nf : Signed64\ng = 1')).parse()
        with self.assertRaises(Reject):
            Parser(lex('module M where\nf : Signed64\nf x = 1')).parse()

    def test_unsupported_types_and_constructs_rejected(self):
        for code in ['module M where\nf : Bool\nf = 1',
                     'module M where\nf : Signed64\nf = case x of x',
                     'module M where\nf : Signed64\nf = λ',
                     'module M where\nf : Signed64\nf = 1.0']:
            with self.subTest(code=code), self.assertRaises(Reject):
                lower(Parser(lex(code)).parse())

    def test_literal_exact_signed_64_bounds(self):
        for number in (-(1 << 63), (1 << 63) - 1):
            code = f'module M where\nf : Signed64\nf = {number}'
            self.assertEqual(lower(Parser(lex(code)).parse())[0].returned,
                             ('lit', number))
        for number in (-(1 << 63) - 1, (1 << 63)):
            with self.assertRaises(Reject):
                lower(Parser(lex(f'module M where\nf : Signed64\nf = {number}')).parse())

    def test_malformed_comments_and_chars(self):
        for code in ['module M where\nf : Signed64\nf = 1 {-',
                     'module M where\nf : Signed64\nf = 1 + 1',
                     'module M where\nf : Signed64\nf = (1)']:
            with self.subTest(code=code), self.assertRaises(Reject):
                Parser(lex(code)).parse()

    def test_source_span_scalar_not_utf8_byte(self):
        self.assertEqual((lex('module M where')[0].offset, lex('module M where')[0].line), (0, 1))
        with self.assertRaisesRegex(Reject, 'Unicode scalar'):
            lex('module M where\nf : Signed64\nf = α')

    def test_expression_depth_fuel(self):
        nested = 'f(' * 15 + '0' + ')' * 15
        with self.assertRaises(Reject):
            Parser(lex('module M where\nf : Signed64\nf = ' + nested), fuel=4).parse()

    def test_forged_renaming_and_forward_use_rejected(self):
        f = ORIGINAL[0]
        forged = IR(f.name, f.params, f.imports,
                    (('prim', 90, 'add', (('local', 90), ('lit', 1))),), f.returned)
        self.assertFalse(alpha_equal(forged, f))
        swapped = IR(f.name, f.params, f.imports,
                    (('prim', 90, 'add', (('param', 37), ('lit', 2))),), f.returned)
        self.assertFalse(alpha_equal(swapped, f))

    def test_many_random_renamings(self):
        rng = random.Random(1801)
        txt, = lower(Parser(lex('module M where\nf : Signed64 -> Signed64 -> Signed64\nf x y = sub(add(x, y), 17)')).parse())
        for _ in range(250):
            a, b, i, j = rng.sample(range(1000, 2000), 4)
            original = IR('f', (a, b), (), (
                ('prim', i, 'add', (('param', a), ('param', b))),
                ('prim', j, 'sub', (('local', i), ('lit', 17))),
            ), ('local', j))
            self.assertTrue(alpha_equal(txt, original))
            changed = IR('f', (a, b), (), (
                ('prim', i, 'add', (('param', b), ('param', a))),
                ('prim', j, 'sub', (('local', i), ('lit', 17))),
            ), ('local', j))
            self.assertFalse(alpha_equal(txt, changed))

    def test_source_contract_uses_original_kernel_driver(self):
        driver = (SRC / 'Driver.mon').read_text()
        self.assertIn('audit-source-projection originalSource', driver)
        self.assertIn('alpha-runtime-function? text', driver)
        self.assertIn('compile-kernel-executable fuel Σ Γ original entry', driver)
        self.assertNotIn('compile-runtime-object fuel', driver)

    def test_all_new_modules_have_declared_imports(self):
        for path in SRC.glob('*.mon'):
            content = path.read_text()
            self.assertIn('module Compiler.Bootstrap.Text.' + path.stem, content)
            self.assertNotIn('opaque primitive', content)
            self.assertNotIn('|' * 3, content)
            for module in re.findall(r'^import\s+([\w.]+)', content, re.M):
                loc = Path(*module.split('.')).with_suffix('.mon')
                if module.startswith(('Builtin.', 'Primitive')):
                    continue
                self.assertTrue((ROOT / loc).exists() or (ROOT / 'prelude' / loc).exists(), (path, module))


if __name__ == '__main__':
    unittest.main()
