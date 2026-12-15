"""Independent reference semantics for capture-free, typed Monad substitutions.

These tests are not native monadc execution. They check the mathematical
model and source contract of Logic.Derivation.Substitution separately.
"""
from __future__ import annotations
from dataclasses import dataclass
from itertools import product
from random import Random
import unittest

TINT = 'Int'
def ARR(a, b): return ('Arrow', a, b)
TYPES = (TINT, ARR(TINT, TINT), ARR(TINT, ARR(TINT, TINT)))


@dataclass(frozen=True)
class Var:
    index: int  # 0 = newest binder


@dataclass(frozen=True)
class Lit:
    value: int


@dataclass(frozen=True)
class Add:
    lhs: object
    rhs: object


@dataclass(frozen=True)
class Lam:
    domain: object
    body: object


@dataclass(frozen=True)
class App:
    function: object
    argument: object


def typeof(ctx: tuple, term: object):
    match term:
        case Var(i):
            if i < 0 or i >= len(ctx):
                raise ValueError('unbound variable')
            return ctx[-1-i]
        case Lit(_): return TINT
        case Add(a, b):
            if typeof(ctx, a) != TINT or typeof(ctx, b) != TINT:
                raise ValueError('bad addition')
            return TINT
        case Lam(ty, body): return ARR(ty, typeof(ctx + (ty,), body))
        case App(f, x):
            arrow = typeof(ctx, f)
            if not isinstance(arrow, tuple) or arrow[0] != 'Arrow' or arrow[1] != typeof(ctx, x):
                raise ValueError('bad application')
            return arrow[2]
    raise ValueError(term)


def weakening(term):
    """Rename source Γ to Γ ▷ B, lifting renaming under any nested binder."""
    def walk(t, depth):
        match t:
            case Var(i): return Var(i if i < depth else i+1)
            case Lit(_): return t
            case Add(a,b): return Add(walk(a,depth),walk(b,depth))
            case Lam(a,b): return Lam(a,walk(b,depth+1))
            case App(f,x): return App(walk(f,depth),walk(x,depth))
        raise TypeError(t)
    return walk(term,0)


def identity(ctx):
    return tuple(Var(len(ctx)-1-i) for i in range(len(ctx)))


def lift(images):
    return tuple(weakening(t) for t in images) + (Var(0),)


def substitute(term, images):
    match term:
        case Var(i): return images[-1-i]
        case Lit(_): return term
        case Add(a,b): return Add(substitute(a,images),substitute(b,images))
        case Lam(a,b): return Lam(a,substitute(b,lift(images)))
        case App(f,x): return App(substitute(f,images),substitute(x,images))
    raise TypeError(term)


def compose(images, after):
    return tuple(substitute(term,after) for term in images)


def top(ctx, body, value):
    return substitute(body, identity(ctx)+(value,))


def head(ctx, term):
    if isinstance(term,App) and isinstance(term.function,Lam):
        return top(ctx,term.function.body,term.argument)
    return term


def env_valid(source, target, images):
    if len(images)!=len(source): return False
    try:
        return all(typeof(target, t)==a for a,t in zip(source,images))
    except ValueError:
        return False


def typed_terms(ctx, expected, depth):
    """Build a deterministic finite, well-typed test corpus."""
    terms = [Var(i) for i,a in enumerate(reversed(ctx)) if a==expected]
    if expected == TINT:
        terms += [Lit(0),Lit(1),Lit(3)]
    if depth <= 0: return terms
    if expected == TINT:
        seed = typed_terms(ctx,TINT,depth-1)[:3]
        terms += [Add(x,y) for x in seed for y in seed]
        terms += [App(Lam(TINT,Var(0)),x) for x in seed]
    if isinstance(expected,tuple) and expected[0]=='Arrow':
        domain,codomain=expected[1:]
        bodies=typed_terms(ctx+(domain,),codomain,depth-1)[:5]
        terms += [Lam(domain,b) for b in bodies]
    return terms


@dataclass(frozen=True)
class Certificate:
    """Inspectably reconstructed object-language typing derivation."""
    rule: str
    expression: object
    ty: object
    premises: tuple = ()


def derive(ctx, expression):
    match expression:
        case Var(index):
            return Certificate('Variable',expression,typeof(ctx,expression))
        case Lit(_):
            return Certificate('IntegerLiteral',expression,TINT)
        case Add(left,right):
            return Certificate('Plus',expression,TINT,(derive(ctx,left),derive(ctx,right)))
        case Lam(domain,body):
            return Certificate('Lambda',expression,typeof(ctx,expression),
                               (derive(ctx+(domain,),body),))
        case App(function,argument):
            return Certificate('Application',expression,typeof(ctx,expression),
                               (derive(ctx,function),derive(ctx,argument)))
    raise ValueError(expression)


def independently_check(ctx, claimed):
    """Do not trust the conclusion: recompute every premise and typing index."""
    try:
        match claimed:
            case Certificate('Variable',Var(i),ty,()):
                return typeof(ctx,Var(i))==ty
            case Certificate('IntegerLiteral',Lit(_),ty,()):
                return ty==TINT
            case Certificate('Plus',Add(x,y),ty,(left,right)):
                return ty==TINT and left.expression==x and right.expression==y and \
                    left.ty==TINT and right.ty==TINT and \
                    independently_check(ctx,left) and independently_check(ctx,right)
            case Certificate('Lambda',Lam(domain,body),ty,(proof,)):
                return ty==ARR(domain,proof.ty) and proof.expression==body and \
                    independently_check(ctx+(domain,),proof)
            case Certificate('Application',App(fun,arg),ty,(lhs,rhs)):
                return lhs.expression==fun and rhs.expression==arg and \
                    lhs.ty==ARR(rhs.ty,ty) and independently_check(ctx,lhs) and \
                    independently_check(ctx,rhs)
    except (ValueError,IndexError):
        return False
    return False


class SubstitutionReference(unittest.TestCase):
    def test_beta_example(self):
        body=Add(Var(0),Lit(3))
        self.assertEqual(top((),body,Lit(4)),Add(Lit(4),Lit(3)))
        self.assertEqual(head((),App(Lam(TINT,body),Lit(4))),Add(Lit(4),Lit(3)))

    def test_shadowing_and_capture(self):
        open_lam=Lam(TINT,Add(Var(1),Var(0)))
        self.assertEqual(top((),open_lam,Lit(7)),Lam(TINT,Add(Lit(7),Var(0))))
        self.assertEqual(typeof((),top((),open_lam,Lit(7))),ARR(TINT,TINT))

    def test_substituting_lambda_does_not_capture_free_inner_term(self):
        # Outer target context has z; under lambda, its image moves from 0 to 1.
        source=(TINT,)
        target=(TINT,)
        image=Add(Var(0),Lit(2))
        term=Lam(TINT,Add(Var(1),Var(0)))
        result=substitute(term,(image,))
        self.assertEqual(result,Lam(TINT,Add(Add(Var(1),Lit(2)),Var(0))))
        self.assertEqual(typeof(target,result),ARR(TINT,TINT))

    def test_substitution_identity_for_multiple_contexts(self):
        for ctx in ((),(TINT,),(TINT,TINT),(ARR(TINT,TINT),TINT)):
            for expected in (TINT,ARR(TINT,TINT)):
                for term in typed_terms(ctx,expected,2):
                    with self.subTest(ctx=ctx,term=term):
                        self.assertEqual(substitute(term,identity(ctx)),term)

    def test_type_preservation_exhaustive_small_corpus(self):
        for ctx in ((),(TINT,),(TINT,TINT),(ARR(TINT,TINT),TINT)):
            target=(TINT,)
            images=tuple(Lit(2) if ty==TINT else Lam(TINT,Var(0)) for ty in ctx)
            self.assertTrue(env_valid(ctx,target,images))
            for expected in (TINT,ARR(TINT,TINT)):
                for term in typed_terms(ctx,expected,2):
                    with self.subTest(ctx=ctx,term=term):
                        self.assertEqual(typeof(target,substitute(term,images)),expected)

    def test_composition_law_under_binders(self):
        source=(TINT,TINT)
        mid=(TINT,)
        target=()
        first=(Add(Var(0),Lit(2)),Var(0))
        second=(Lit(3),)
        self.assertTrue(env_valid(source,mid,first))
        self.assertTrue(env_valid(mid,target,second))
        merged=compose(first,second)
        self.assertTrue(env_valid(source,target,merged))
        for expected in (TINT,ARR(TINT,TINT)):
            for t in typed_terms(source,expected,2):
                self.assertEqual(substitute(t,merged),substitute(substitute(t,first),second))

    def test_three_stage_composition_associative(self):
        a=(TINT,TINT); b=(TINT,); c=(TINT,); d=()
        f=(Add(Var(0),Lit(2)),Var(0))
        g=(Add(Var(0),Lit(3)),)
        h=(Lit(4),)
        self.assertEqual(compose(compose(f,g),h),compose(f,compose(g,h)))
        for t in typed_terms(a,TINT,2):
            self.assertEqual(substitute(t,compose(compose(f,g),h)),
                             substitute(t,compose(f,compose(g,h))))

    def test_weakening_respects_nested_lambda(self):
        t=Lam(TINT,Add(Var(1),Var(0)))
        self.assertEqual(weakening(t), Lam(TINT,Add(Var(2),Var(0))))
        self.assertEqual(typeof((TINT,TINT),weakening(t)),ARR(TINT,TINT))

    def test_closed_term_invariant_under_any_source_renaming(self):
        t=Lam(TINT,Add(Var(0),Lit(3)))
        self.assertEqual(substitute(t,()),t)
        self.assertEqual(weakening(t),t)

    def test_random_nested_binder_properties(self):
        rng=Random(20261029)
        gamma=(TINT,TINT)
        sigma=(Add(Var(0),Lit(3)),Var(0))
        tau=(Lit(5),)
        for _ in range(350):
            depth=rng.randrange(0,5)
            expected=rng.choice((TINT,ARR(TINT,TINT)))
            candidates=typed_terms(gamma,expected,depth)
            if not candidates: continue
            term=rng.choice(candidates)
            self.assertEqual(substitute(term,compose(sigma,tau)),
                             substitute(substitute(term,sigma),tau))
            self.assertEqual(substitute(term,identity(gamma)),term)
            self.assertEqual(typeof((),substitute(term,compose(sigma,tau))),typeof(gamma,term))

    def test_transported_derivation_reconstructs_exact_conclusion(self):
        gamma=(TINT,)
        expr=Add(Var(0),Lit(3))
        image=(Lit(4),)
        certificate=derive((),substitute(expr,image))
        self.assertEqual(certificate.expression,Add(Lit(4),Lit(3)))
        self.assertTrue(independently_check((),certificate))
        self.assertEqual(certificate.ty,derive(gamma,expr).ty)

    def test_nested_lambda_transport_rechecks_every_premise(self):
        old=Lam(TINT,Add(Var(1),Var(0)))
        expr=substitute(old,(Add(Lit(3),Lit(4)),))
        cert=derive((),expr)
        self.assertTrue(independently_check((),cert))
        self.assertEqual(cert.ty,ARR(TINT,TINT))

    def test_independent_checker_rejects_forged_conclusion(self):
        expr=Add(Lit(4),Lit(3))
        good=derive((),expr)
        forged=Certificate('Plus',expr,ARR(TINT,TINT),good.premises)
        self.assertFalse(independently_check((),forged))

    def test_independent_checker_rejects_forged_premise(self):
        expr=Add(Lit(4),Lit(3))
        good=derive((),expr)
        forged=Certificate('Plus',expr,TINT,(good.premises[1],good.premises[0]))
        self.assertFalse(independently_check((),forged))

    def test_independent_checker_rejects_variable_scope_escape(self):
        forged=Certificate('Variable',Var(0),TINT)
        self.assertFalse(independently_check((),forged))

    def test_invalid_environment_not_accepted(self):
        self.assertFalse(env_valid((TINT,),(TINT,),()))
        self.assertFalse(env_valid((TINT,),(),(Var(0),)))
        self.assertFalse(env_valid((ARR(TINT,TINT),),(),(Lit(1),)))


if __name__=='__main__': unittest.main()
