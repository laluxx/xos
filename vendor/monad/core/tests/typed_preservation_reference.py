"""Cycle 25: two separately evaluated open-context transport judgments.

Finite, *untrusted* evidence only. The first reviewer is the Cycle 20 NbE
checker + Cycle 23 context morphisms. The second independently uses the Cycle
22 syntactic checker and its own de Bruijn substitution on tuple syntax.
Neither reviewer can issue Proof, Checked, or a theorem certificate.

A malformed judgment is REJECTED only when both independently reject it;
any disagreement or resource exhaustion is fail-closed. The independent
checker does not import primary model types or its context-morphism code.
"""
from __future__ import annotations
from dataclasses import dataclass
from typing import Any
import scoped_kernel_reference as primary
import context_morphisms_reference as morph
import independent_kernel_reference as independent
from kernel_artifact_reference import _encode_node

@dataclass(frozen=True)
class Verdict:
    status: str  # AGREED_PRESERVED | AGREED_REJECTED | DISAGREEMENT | UNKNOWN
    primary: str
    secondary: str
    detail: str = ''


def _tuple_tree(term: primary.Expr) -> tuple:
    """Untrusted interchange only; the second checker rechecks everything."""
    def tree(x: Any):
        if isinstance(x, list):
            return tuple(tree(y) for y in x)
        if type(x) is int or type(x) is str:
            return x
        raise ValueError('noncanonical node in reference interchange')
    return tree(_encode_node(term))


def _second_substitute(term: tuple, images: tuple[tuple, ...], work: independent.Work) -> tuple:
    """Native tuple syntax, explicit parallel substitution preserving outer context.

    Unlike Cycle 23's Python model this is expressed only through the Cycle 22
    independent structural traversal; it has no access to morph.substitute.
    Under two J binders, independent._map lifts the environment by depth 2.
    """
    def variable(index: int, depth: int) -> tuple:
        if index < depth:
            return ('var', index)
        outer = index - depth
        if outer >= len(images):
            raise independent.BadJudgment('substitution escapes source telescope')
        return independent.lift(images[outer], depth, work)
    return independent._map(term, 0, variable, work)


def _primary_transport(source, dest, sigma, term) -> tuple:
    primary.validate_context(source)
    primary.validate_context(dest)
    morph.typed_substitution(source, dest, sigma)
    source_type = primary.synth(source, term)
    target, target_type = morph.typing_transport(source, dest, sigma, term)
    primary.check(dest, target, target_type)
    return target, target_type, source_type


def _independent_transport(source, dest, sigma, term, budget) -> tuple:
    w = independent.Work(budget)
    src = tuple(_tuple_tree(entry) for entry in source)
    dst = tuple(_tuple_tree(entry) for entry in dest)
    images = tuple(_tuple_tree(image) for image in sigma.images)
    independent.verify_context(src, w)
    independent.verify_context(dst, w)
    if sigma.source != len(src) or sigma.target != len(dst) or len(images) != len(src):
        raise independent.BadJudgment('invalid independent substitution arities')
    # A source telescope entry A_i is expressed in the prefix Γ[:n-i-1].
    # Shift the entry to Γ, then transport it to Δ and check σ(#i) : A_i[σ].
    for i, image in enumerate(images):
        source_ty = independent.lift(src[-i-1], i+1, w)
        expected = _second_substitute(source_ty, images, w)
        independent.verify(dst, image, expected, w)
    syntax = _tuple_tree(term)
    src_type = independent.infer(src, syntax, w)
    after = _second_substitute(syntax, images, w)
    expected_type = _second_substitute(src_type, images, w)
    independent.verify(dst, after, expected_type, w)
    return after, expected_type, src_type


def _attempt(fn):
    try:
        return 'ACCEPTED', fn(), ''
    except (primary.Unknown, independent.Indeterminate, RecursionError, MemoryError) as ex:
        return 'UNKNOWN', None, str(ex)
    except (primary.KernelError, morph.IllScoped,
            independent.BadJudgment, ValueError, TypeError) as ex:
        return 'REJECTED', None, str(ex)


def review_transport(source: primary.Context, dest: primary.Context,
                     sigma: morph.Substitution, term: primary.Expr, *,
                     budget: int = 100000) -> Verdict:
    """The common verdict is evidence only, NEVER an authority token."""
    if type(budget) is not int or budget <= 0:
        raise ValueError('positive work budget required')
    # Every reviewer gets to check the judgment even if the other rejects it.
    a = _attempt(lambda: _primary_transport(source, dest, sigma, term))
    b = _attempt(lambda: _independent_transport(source, dest, sigma, term, budget))
    if 'UNKNOWN' in (a[0], b[0]):
        return Verdict('UNKNOWN', a[0], b[0], 'resource-bound computation')
    if a[0] != b[0]:
        return Verdict('DISAGREEMENT', a[0], b[0], 'inconsistent judgment admission')
    if a[0] == 'REJECTED':
        return Verdict('AGREED_REJECTED', a[0], b[0], a[2] + ' | ' + b[2])
    after_a, ty_a, before_a = a[1]
    after_b, ty_b, before_b = b[1]
    # The two implementations must calculate the SAME raw substitution, not
    # just agree that different answers have matching-looking types.
    if (_tuple_tree(after_a) != after_b or _tuple_tree(ty_a) != ty_b
            or _tuple_tree(before_a) != before_b):
        return Verdict('DISAGREEMENT', a[0], b[0], 'substitution or synthesis mismatch')
    return Verdict('AGREED_PRESERVED', a[0], b[0], 'finite open-context reference agreement')


def review_composition(source, middle, dest, sigma, tau, term, *,
                       budget: int = 100000) -> Verdict:
    """Compare both transport paths; a compositional counterexample blocks."""
    direct_map = morph.compose_substitution(sigma, tau)
    left = review_transport(source, middle, sigma, term, budget=budget)
    if left.status != 'AGREED_PRESERVED':
        return left
    intermediate = morph.substitute(term, sigma)
    right = review_transport(middle, dest, tau, intermediate, budget=budget)
    if right.status != 'AGREED_PRESERVED':
        return right
    direct = review_transport(source, dest, direct_map, term, budget=budget)
    if direct.status != 'AGREED_PRESERVED':
        return direct
    if morph.substitute(intermediate, tau) != morph.substitute(term, direct_map):
        return Verdict('DISAGREEMENT', 'ACCEPTED', 'ACCEPTED', 'raw composition mismatch')
    return direct
