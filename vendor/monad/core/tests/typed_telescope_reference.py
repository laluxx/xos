"""Cycle 28: independent, sequential checking of dependent telescope maps.

A well-formed context morphism σ : Γ ⇒ Δ is verified oldest-to-newest.
The image uⱼ of Γ's j-th binder is checked against Aⱼ[σ|Γⱼ].  This
prefix discipline prevents a circular appeal to a later substitution image.

Both checks are finite reference judgments, not authority or a proof object.
In particular, success cannot be converted to a kernel theorem certificate.
"""
from __future__ import annotations
from dataclasses import dataclass
from typing import Any

import scoped_kernel_reference as sk
import context_morphisms_reference as cm
import independent_kernel_reference as ik
import typed_preservation_reference as existing


@dataclass(frozen=True)
class TelescopeStep:
    position: int                 # oldest-first 0 ≤ j < |Γ|
    expected: sk.Expr            # in destination Δ
    image: sk.Expr               # σ (#(|Γ|-1-j))


@dataclass(frozen=True)
class TelescopeReview:
    status: str                   # AGREED_TYPED | AGREED_REJECTED | DISAGREEMENT | UNKNOWN
    primary: str
    secondary: str
    steps: tuple[TelescopeStep, ...] = ()
    detail: str = ''


def _require_budget(budget: int) -> None:
    if type(budget) is not int or budget < 1:
        raise ValueError('a positive integer work budget is required')


def _primary_spine(source: sk.Context, target: sk.Context,
                   sigma: cm.Substitution) -> tuple[TelescopeStep, ...]:
    if len(source) != sigma.source or len(target) != sigma.target:
        raise cm.IllScoped('typed telescope source/target arities disagree')
    sk.validate_context(source)
    sk.validate_context(target)
    n = len(source)
    out = []
    for j, entry in enumerate(source):
        # The prefix Γⱼ has j binders; images are stored newest-first.
        prefix = cm.Substitution(j, len(target), sigma.images[n-j:])
        expected = cm.substitute(entry, prefix)
        image = sigma.images[n-1-j]
        sk.check(target, image, expected)
        out.append(TelescopeStep(j, expected, image))
    return tuple(out)


def _independent_spine(source: sk.Context, target: sk.Context,
                       sigma: cm.Substitution, budget: int) -> tuple[tuple, ...]:
    w = ik.Work(budget)
    src = tuple(existing._tuple_tree(e) for e in source)
    dst = tuple(existing._tuple_tree(e) for e in target)
    imgs = tuple(existing._tuple_tree(e) for e in sigma.images)
    if len(src) != sigma.source or len(dst) != sigma.target:
        raise ik.BadJudgment('ill-scoped typed telescope')
    ik.verify_context(src, w)
    ik.verify_context(dst, w)
    n = len(src)
    steps = []
    for j, entry in enumerate(src):
        # Independent tuple/de Bruijn action, not cm.substitute.
        expected = existing._second_substitute(entry, imgs[n-j:], w)
        image = imgs[n-1-j]
        ik.verify(dst, image, expected, w)
        steps.append((j, expected, image))
    return tuple(steps)


def _attempt(fn):
    try:
        return 'ACCEPTED', fn(), ''
    except (sk.Unknown, ik.Indeterminate, RecursionError, MemoryError) as exc:
        return 'UNKNOWN', (), str(exc)
    except (sk.KernelError, cm.IllScoped, ik.BadJudgment,
            ValueError, TypeError, IndexError) as exc:
        return 'REJECTED', (), str(exc)


def review_spine(source: sk.Context, target: sk.Context,
                 sigma: cm.Substitution, *, budget: int = 100000) -> TelescopeReview:
    _require_budget(budget)
    a = _attempt(lambda: _primary_spine(source, target, sigma))
    b = _attempt(lambda: _independent_spine(source, target, sigma, budget))
    if 'UNKNOWN' in (a[0], b[0]):
        return TelescopeReview('UNKNOWN', a[0], b[0], detail='resource exhaustion')
    if a[0] != b[0]:
        return TelescopeReview('DISAGREEMENT', a[0], b[0], detail='admission disagreement')
    if a[0] == 'REJECTED':
        return TelescopeReview('AGREED_REJECTED', a[0], b[0], detail=a[2] + ' | ' + b[2])
    converted = tuple((step.position, existing._tuple_tree(step.expected),
                       existing._tuple_tree(step.image)) for step in a[1])
    if converted != b[1]:
        return TelescopeReview('DISAGREEMENT', a[0], b[0], detail='type/image disagreement')
    return TelescopeReview('AGREED_TYPED', a[0], b[0], a[1],
                           'finite, independently checked telescope (NO PROOF ISSUER)')


def review_lift(source: sk.Context, target: sk.Context, sigma: cm.Substitution,
                domain: sk.Expr, *, budget: int = 100000) -> TelescopeReview:
    """Recheck σ↑ : Γ▷A ⇒ Δ▷A[σ] in BOTH typing implementations."""
    _require_budget(budget)
    initial = review_spine(source, target, sigma, budget=budget)
    if initial.status != 'AGREED_TYPED':
        return initial

    def left():
        transported = cm.substitute(domain, sigma)
        return sk.extend(source, domain), sk.extend(target, transported), transported

    def right():
        w = ik.Work(budget)
        src = tuple(existing._tuple_tree(e) for e in source)
        dst = tuple(existing._tuple_tree(e) for e in target)
        raw_domain = existing._tuple_tree(domain)
        images = tuple(existing._tuple_tree(e) for e in sigma.images)
        transported = existing._second_substitute(raw_domain, images, w)
        ik.verify_context(src + (raw_domain,), w)
        ik.verify_context(dst + (transported,), w)
        return transported

    a = _attempt(left)
    b = _attempt(right)
    if 'UNKNOWN' in (a[0], b[0]):
        return TelescopeReview('UNKNOWN', a[0], b[0], detail='extension budget exhausted')
    if a[0] != b[0]:
        return TelescopeReview('DISAGREEMENT', a[0], b[0], detail='extension formation disagreement')
    if a[0] == 'REJECTED':
        return TelescopeReview('AGREED_REJECTED', a[0], b[0], detail=a[2] + ' | ' + b[2])
    src_ext, dst_ext, transported = a[1]
    if existing._tuple_tree(transported) != b[1]:
        return TelescopeReview('DISAGREEMENT', a[0], b[0], detail='extension fibre mismatch')
    return review_spine(src_ext, dst_ext, cm.lift_substitution(sigma), budget=budget)


def review_double_lift(source: sk.Context, target: sk.Context,
                       sigma: cm.Substitution, domain: sk.Expr,
                       second_domain: sk.Expr, *, budget: int = 100000) -> TelescopeReview:
    """Recheck two dependent binder extensions, as required by J's motive.

    `second_domain` is expressed in Γ ▷ domain (not in Γ).  For a genuine
    equality motive it may mention the endpoint y in that extended context.
    """
    _require_budget(budget)
    first = review_lift(source, target, sigma, domain, budget=budget)
    if first.status != 'AGREED_TYPED':
        return first
    try:
        src_one = sk.extend(source, domain)
        dst_one = sk.extend(target, cm.substitute(domain, sigma))
        return review_lift(src_one, dst_one, cm.lift_substitution(sigma),
                           second_domain, budget=budget)
    except (sk.KernelError, cm.IllScoped, ValueError, TypeError) as exc:
        return TelescopeReview('UNKNOWN', 'REJECTED', 'NOT_RUN',
                               detail='second binder requires independent review: ' + str(exc))


def review_composition(source: sk.Context, middle: sk.Context, target: sk.Context,
                       sigma: cm.Substitution, tau: cm.Substitution, *,
                       budget: int = 100000) -> TelescopeReview:
    """Recheck Γ⇒Δ, Δ⇒Θ and the composed Γ⇒Θ; compare candidate fibres."""
    _require_budget(budget)
    for src, dst, morph in ((source, middle, sigma), (middle, target, tau)):
        checked = review_spine(src, dst, morph, budget=budget)
        if checked.status != 'AGREED_TYPED':
            return checked
    try:
        composite = cm.compose_substitution(sigma, tau)
    except (sk.KernelError, cm.IllScoped, ValueError, TypeError) as exc:
        return TelescopeReview('UNKNOWN', 'REJECTED', 'NOT_RUN',
                               detail='composition construction requires independent review: ' + str(exc))
    direct = review_spine(source, target, composite, budget=budget)
    if direct.status != 'AGREED_TYPED':
        return direct
    # A separate structural comparison of image composition ensures the
    # reported composite is not silently replaced with another typed map.
    for i, image in enumerate(sigma.images):
        if cm.substitute(image, tau) != composite.images[i]:
            return TelescopeReview('DISAGREEMENT', 'ACCEPTED', 'ACCEPTED',
                                   detail='composite map changes a variable image')
    return direct
