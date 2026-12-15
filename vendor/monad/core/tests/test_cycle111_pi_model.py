"""Finite dependent lambda-calculus experiments; NOT a Monad implementation.

Uses capture-avoiding operations from the independent Cycle 110 model. The
reference type checker exercises convertible-domain contexts and rejects
mistyped/captured codomains. It does not validate the new kernel rule.
"""
import random
import unittest
from test_cycle110_motive_model import var, shift, instantiate, normal, Exhausted


def global_(name):
    return ('global', name)

U0, U1, U2 = (global_('U'+str(i)) for i in range(3))
SHADE, PIGMENT = global_('Shade'), global_('Pigment')
DARK = global_('dark')
GLOBALS = {'U0': U1, 'U1': U2, 'Shade': U0, 'Pigment': U0, 'dark': SHADE}
COMPUTED = ('app', ('lam', U0, var(0)), SHADE)
BODY = ('id', SHADE, var(0), var(0))
BETA_BODY = ('id', SHADE, ('app', ('lam', SHADE, var(0)), var(0)), var(0))

class Rejected(Exception):
    pass

def same(a, b, budget=128):
    return normal(a, budget) == normal(b, budget)

def level(t):
    if t[0] == 'global' and str(t[1]).startswith('U'):
        return int(t[1][1:])
    raise Rejected('expected a universe')

def infer(ctx, term, budget=128):
    if budget <= 0:
        raise Exhausted()
    budget -= 1
    tag = term[0]
    if tag == 'global':
        try:
            return GLOBALS[term[1]]
        except KeyError:
            raise Rejected('unknown global') from None
    if tag == 'var':
        i = term[1]
        if i < 0 or i >= len(ctx):
            raise Rejected('unbound variable')
        return shift(ctx[-1-i], i+1)
    if tag in ('pi', 'lam'):
        A, B = term[1:]
        a_sort = infer(ctx, A, budget)
        a_level = level(normal(a_sort, budget))
        b_sort = infer(ctx+(A,), B, budget)
        if tag == 'lam':
            return ('pi', A, b_sort)
        b_level = level(normal(b_sort, budget))
        return global_('U'+str(max(a_level, b_level)))
    if tag == 'app':
        f, x = term[1:]
        fn = normal(infer(ctx, f, budget), budget)
        if fn[0] != 'pi':
            raise Rejected('not a function')
        if not same(infer(ctx, x, budget), fn[1], budget):
            raise Rejected('wrong argument type')
        return instantiate(fn[2], x)
    if tag == 'id':
        A, x, y = term[1:]
        sort = infer(ctx, A, budget)
        level(normal(sort, budget))
        if not same(infer(ctx, x, budget), A, budget):
            raise Rejected('wrong left endpoint')
        if not same(infer(ctx, y, budget), A, budget):
            raise Rejected('wrong right endpoint')
        return sort
    raise Rejected('unsupported form')

def valid(ctx):
    for i, A in enumerate(ctx):
        level(normal(infer(ctx[:i], A)))

def identity_map(source, target):
    valid(source)
    valid(target)
    if len(source) != len(target):
        raise Rejected('different scope')
    for i in range(len(source)):
        expected = shift(source[-1-i], i+1)
        if not same(infer(target, var(i)), expected):
            raise Rejected('ill-typed variable image')
    return True

def compare_products(ctx, left, right):
    valid(ctx)
    if left[0] != 'pi' or right[0] != 'pi':
        raise Rejected('shape')
    A, B = left[1:]
    D, C = right[1:]
    if not same(infer(ctx, A), infer(ctx, D)) or not same(A, D):
        raise Rejected('domains')
    if not same(infer(ctx+(A,), B), infer(ctx+(D,), C)):
        raise Rejected('codomain sorts')
    identity_map(ctx+(A,), ctx+(D,))
    identity_map(ctx+(D,), ctx+(A,))
    infer(ctx+(A,), C)
    if not same(B, C):
        raise Rejected('codomains')
    return infer(ctx, left), infer(ctx, right)

class ConvertedPiExperiments(unittest.TestCase):
    def test_type_level_beta_has_a_checked_universe(self):
        self.assertEqual(infer((), COMPUTED), U0)
        self.assertEqual(normal(COMPUTED), SHADE)

    def test_dependent_products_have_common_sort(self):
        self.assertEqual(compare_products((), ('pi', COMPUTED, BODY),
                                          ('pi', SHADE, BODY)), (U0, U0))

    def test_both_domain_directions_and_codomain_beta(self):
        self.assertEqual(compare_products((), ('pi', SHADE, BETA_BODY),
                                          ('pi', COMPUTED, BODY)), (U0, U0))

    def test_identity_maps_preserve_outer_variable_images(self):
        left = (SHADE, COMPUTED)
        right = (SHADE, SHADE)
        self.assertTrue(identity_map(left, right))
        self.assertTrue(identity_map(right, left))
        self.assertEqual(infer(left, var(1)), SHADE)
        self.assertNotEqual(var(0), var(1))

    def test_nested_codomain_refers_to_converted_outer_binder(self):
        nested = ('pi', SHADE, ('id', SHADE, var(1), var(1)))
        self.assertEqual(compare_products((), ('pi', COMPUTED, nested),
                                          ('pi', SHADE, nested)), (U0, U0))

    def test_captured_outer_variable_is_well_typed_but_not_equal(self):
        outer = ('id', SHADE, var(1), var(1))
        captured = ('id', SHADE, var(0), var(0))
        self.assertEqual(infer((SHADE, SHADE), outer), U0)
        self.assertEqual(infer((SHADE, SHADE), captured), U0)
        with self.assertRaisesRegex(Rejected, 'codomains'):
            compare_products((SHADE,), ('pi', COMPUTED, outer),
                             ('pi', SHADE, captured))

    def test_incompatible_domains_and_variable_images_reject(self):
        with self.assertRaisesRegex(Rejected, 'domains'):
            compare_products((), ('pi', SHADE, SHADE), ('pi', PIGMENT, SHADE))
        with self.assertRaisesRegex(Rejected, 'variable image'):
            identity_map((SHADE,), (PIGMENT,))

    def test_ill_formed_type_application_rejects(self):
        with self.assertRaisesRegex(Rejected, 'argument type'):
            infer((), ('app', ('lam', U0, var(0)), DARK))
        with self.assertRaisesRegex(Rejected, 'not a function'):
            infer((), ('app', SHADE, SHADE))

    def test_ill_formed_context_and_codomain_reject(self):
        with self.assertRaises(Rejected):
            compare_products((DARK,), ('pi', SHADE, SHADE), ('pi', SHADE, SHADE))
        with self.assertRaises(Rejected):
            compare_products((), ('pi', SHADE, BODY),
                             ('pi', COMPUTED, ('id', PIGMENT, var(0), var(0))))

    def test_exhaustion_is_separate_from_rejection(self):
        with self.assertRaises(Exhausted):
            infer((), COMPUTED, 0)
        with self.assertRaises(Exhausted):
            normal(COMPUTED, 0)

    def test_seeded_dependent_context_replay(self):
        rng = random.Random(111)
        for _ in range(200):
            ctx = (SHADE,) * rng.randrange(5)
            i = rng.randrange(len(ctx)+1)
            C = ('id', SHADE, var(i), var(i))
            A = SHADE
            for _ in range(rng.randrange(1, 5)):
                A = ('app', ('lam', U0, var(0)), A)
            self.assertEqual(compare_products(ctx, ('pi', A, C), ('pi', SHADE, C)),
                             (U0, U0))

if __name__ == '__main__':
    unittest.main()
