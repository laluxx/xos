"""Independent finite lambda/substitution experiments; NOT a Monad interpreter.

Exercises binding in motive instantiation and branch-goal formation. Does not
establish kernel soundness or execute the Monad checker.
"""
import random
import unittest

class Exhausted(Exception):
    pass

def var(i):
    return ('var', i)

def shift(t, delta, cutoff=0):
    if t[0] == 'var':
        return var(t[1] + delta if t[1] >= cutoff else t[1])
    if t[0] == 'global':
        return t
    if t[0] in ('lam', 'pi'):
        return (t[0], shift(t[1], delta, cutoff), shift(t[2], delta, cutoff+1))
    return (t[0], *(shift(x, delta, cutoff) for x in t[1:]))

def substitute(t, index, replacement, depth=0):
    if t[0] == 'var':
        return shift(replacement, depth) if t[1] == index+depth else t
    if t[0] == 'global':
        return t
    if t[0] in ('lam', 'pi'):
        return (t[0], substitute(t[1], index, replacement, depth),
                substitute(t[2], index, replacement, depth+1))
    return (t[0], *(substitute(x, index, replacement, depth) for x in t[1:]))

def instantiate(body, argument):
    return shift(substitute(body, 0, shift(argument, 1)), -1)

def normal(t, budget=128):
    if budget <= 0:
        raise Exhausted()
    if t[0] in ('var', 'global'):
        return t
    if t[0] == 'app':
        f, x = normal(t[1], budget-1), normal(t[2], budget-1)
        if f[0] == 'lam':
            return normal(instantiate(f[2], x), budget-1)
        return ('app', f, x)
    return (t[0], *(normal(x, budget-1) for x in t[1:]))

PIGMENT = ('global', 8711)
SHADE = ('global', 8701)
DARK = ('global', 8703)
INK = ('global', 8712)
P = ('id', PIGMENT, var(0), var(0))
Q = ('id', PIGMENT, ('app', ('lam', PIGMENT, var(0)), var(0)), var(0))

def ink(x):
    return ('app', INK, x)

def branch_goal(motive):
    # Lift Γ,p:D across Γ,x:Shade,p:D before replacing p by ink x.
    lifted = shift(motive, 1, cutoff=1)
    return ('pi', SHADE, instantiate(lifted, ink(var(0))))

class MotiveBindingExperiments(unittest.TestCase):
    def test_distinct_dependent_motives_normalize_together(self):
        self.assertNotEqual(P, Q)
        self.assertEqual(normal(P), normal(Q))

    def test_open_result_fibres(self):
        s = ('app', var(0), DARK)
        self.assertEqual(normal(instantiate(P, s)), normal(instantiate(Q, s)))
        self.assertEqual(normal(instantiate(Q, s)), ('id', PIGMENT, s, s))

    def test_constructor_goal_retains_field_binder(self):
        self.assertEqual(normal(branch_goal(P)), normal(branch_goal(Q)))
        self.assertEqual(normal(branch_goal(Q)),
                         ('pi', SHADE, ('id', PIGMENT, ink(var(0)), ink(var(0)))))

    def test_outer_context_is_not_captured_by_field(self):
        outer = ('id', PIGMENT, var(0), var(1))
        self.assertEqual(branch_goal(outer),
                         ('pi', SHADE, ('id', PIGMENT, ink(var(0)), var(1))))

    def test_beta_under_binder_avoids_capture(self):
        body = ('lam', SHADE, var(1))
        self.assertEqual(instantiate(body, var(0)), ('lam', SHADE, var(1)))

    def test_replacing_motive_variable_is_observable(self):
        wrong = ('id', PIGMENT, var(1), var(1))
        self.assertNotEqual(normal(P), normal(wrong))
        self.assertNotEqual(normal(branch_goal(P)), normal(branch_goal(wrong)))

    def test_exhaustion_is_not_inequality_or_equality(self):
        with self.assertRaises(Exhausted):
            normal(Q, 0)
        self_app = ('lam', SHADE, ('app', var(0), var(0)))
        with self.assertRaises(Exhausted):
            normal(('app', self_app, self_app), 12)

    def test_seeded_open_instantiation_and_nested_fields(self):
        rng = random.Random(110)
        for _ in range(300):
            depth = rng.randrange(1, 7)
            x = var(rng.randrange(depth))
            for _ in range(rng.randrange(1, 5)):
                x = ('app', ('lam', SHADE, var(0)), x)
            self.assertEqual(normal(instantiate(P, x)), normal(instantiate(Q, x)))
            t = var(depth)
            for _ in range(depth):
                t = ('lam', SHADE, t)
            self.assertEqual(instantiate(t, var(0)), t)

if __name__ == '__main__':
    unittest.main()
