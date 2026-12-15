"""Cycle 26: executable *finite* adversarial instances of the Agda proof targets.

This file is deliberately independent of the Agda source. It does not perform
structural induction, certify typing, or issue trusted theorem tokens.
"""
from __future__ import annotations
from itertools import product
import context_morphisms_reference as cm
import scoped_kernel_reference as sk


CONSTRUCTORS = ('Var','Sort','Pi','Lam','App','Sigma','Pair','Fst','Snd',
                'Unit','Star','Id','Refl','J','Let','Ann')


def representative_terms(n: int) -> dict[str, sk.Expr]:
    """A nontrivial well-scoped representative per constructor, n ≥ 1.

    Under binders we simultaneously mention newly introduced indices and
    previous free variables. J's motive references #0, #1, AND #2.
    """
    if type(n) is not int or n < 1:
        raise ValueError('representatives require a nonempty outer scope')
    v = sk.Var(0)
    local = sk.App(sk.Var(0), sk.Var(1))
    j_motive = sk.Id(sk.Var(2), sk.Var(0), sk.Var(1))
    return {
        'Var': v,
        'Sort': sk.Sort(2),
        'Pi': sk.Pi(v, local),
        'Lam': sk.Lam(v, local),
        'App': sk.App(v, v),
        'Sigma': sk.Sigma(v, local),
        'Pair': sk.Pair(v, sk.Star(), sk.Sigma(v, local)),
        'Fst': sk.Fst(sk.Pair(v, v, sk.Sigma(v, sk.Var(1)))),
        'Snd': sk.Snd(sk.Pair(v, v, sk.Sigma(v, sk.Var(1)))),
        'Unit': sk.Unit(),
        'Star': sk.Star(),
        'Id': sk.Id(sk.Unit(), v, v),
        'Refl': sk.Refl(sk.Unit(), v),
        'J': sk.J(sk.Unit(), v, j_motive, v, v, v),
        'Let': sk.Let(sk.Unit(), v, local),
        'Ann': sk.Ann(v, sk.Unit()),
    }


def all_renamings(n: int, m: int):
    if n < 0 or m < 0:
        raise ValueError('negative scope')
    yield from (cm.Renaming(n, m, tuple(im)) for im in product(range(m), repeat=n))


def first_order_laws(term: sk.Expr, n: int, r: cm.Renaming,
                     t: cm.Renaming) -> bool:
    """Four concrete equations; errors mean a counterexample, not UNKNOWN."""
    if r.source != n or t.source != r.target:
        raise ValueError('invalid renaming composition')
    ids = cm.identity_renaming(n)
    sids = cm.identity_substitution(n)
    return (
        cm.rename(term, ids) == term
        and cm.substitute(term, sids) == term
        and cm.rename(cm.rename(term, r), t)
            == cm.rename(term, cm.compose_renaming(r, t))
        and cm.rename(term, r)
            == cm.substitute(term, cm.renaming_as_substitution(r))
    )


def lift_comp_pointwise(r: cm.Renaming, t: cm.Renaming, *, depth: int) -> bool:
    if type(depth) is not int or depth < 0:
        raise ValueError('negative binder depth')
    if r.target != t.source:
        raise ValueError('mismatched scopes')
    c = cm.compose_renaming(r, t)
    for _ in range(depth):
        r, t, c = cm.lift_renaming(r), cm.lift_renaming(t), cm.lift_renaming(c)
    return all(cm.compose_renaming(r, t).images[i] == c.images[i]
               for i in range(c.source))


def lift_sub_id(n: int, depth: int) -> bool:
    if type(n) is not int or type(depth) is not int or min(n, depth) < 0:
        raise ValueError('negative scopes')
    sigma = cm.identity_substitution(n)
    for _ in range(depth):
        sigma = cm.lift_substitution(sigma)
    return sigma == cm.identity_substitution(n+depth)
