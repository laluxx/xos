"""Cycle 50 — reference rechecking of contextual code in λΠΣ𝒰IdJ.

A boxed candidate is NOT an opaque theorem or a kernel certificate.  There
are two distinct Python checkers: the closure/NbE checker of Cycle 20 and the
syntactic independent checker of Cycle 22. Both must accept every judgment.

Evaluation produces a closed normalized TERM and its closed instantiated TYPE,
not an arbitrary Python inhabitant of a dependent family.  The native kernel
must provide a sealed, separately verified admission boundary.
"""
from __future__ import annotations

from dataclasses import dataclass

import scoped_kernel_reference as sk
import independent_kernel_reference as ik
import typed_preservation_reference as tp
import context_morphisms_reference as cm


class DependentModalError(ValueError):
    pass


@dataclass(frozen=True)
class Review:
    status: str                    # AGREED_TYPED | AGREED_REJECTED | DISAGREEMENT | UNKNOWN
    primary: str
    independent: str
    detail: str = ''


@dataclass(frozen=True)
class DependentBox:
    """Immutable *candidate*; every use rechecks, including after user forging."""
    context: sk.Context
    term: sk.Expr
    type: sk.Expr


@dataclass(frozen=True)
class Evaluated:
    """Closed normalized observation; NEVER a theorem, Checked, or Proof."""
    status: str
    term: sk.Expr
    type: sk.Expr
    checker: str = 'two-python-reference-checkers / no-proof-authority'


def _require_budget(budget: int) -> None:
    if type(budget) is not int or not 1 <= budget <= 1_000_000:
        raise DependentModalError('budget must be a positive bounded integer')


def _profile(ctx: sk.Context, term: sk.Expr, ty: sk.Expr, budget: int) -> None:
    """Reject oversized/unknown syntax before calling the unbounded primary API.

    16 constructors, explicit two-binder J motive; early size/depth bounds
    protect the reference checkers, not an attempt at a kernel complexity proof.
    """
    if type(ctx) is not tuple or len(ctx) > 24:
        raise DependentModalError('invalid contextual telescope')
    count = [0]
    def visit(t, d):
        count[0] += 1
        if count[0] > 400 or d > 55: raise DependentModalError('syntax limit exceeded')
        if isinstance(t, sk.Var):
            if type(t.index) is not int or t.index < 0: raise DependentModalError('bad index')
        elif isinstance(t, sk.Sort):
            if type(t.level) is not int or t.level < 0 or t.level > 32:
                raise DependentModalError('unsupported universe level')
        elif isinstance(t, (sk.Star, sk.Unit)):
            return
        elif isinstance(t, (sk.Pi, sk.Sigma, sk.Lam)):
            visit(t.domain, d + 1)
            visit(t.codomain if not isinstance(t, sk.Lam) else t.body, d + 1)
        elif isinstance(t, sk.J):
            for e in (t.ty,t.anchor,t.base,t.target,t.path):visit(e,d+1)
            visit(t.motive,d+2)
        elif isinstance(t, sk.Let):
            for e in (t.ty,t.value,t.body):visit(e,d+1)
        elif isinstance(t, (sk.App,)):
            visit(t.function,d+1); visit(t.argument,d+1)
        elif isinstance(t, sk.Pair):
            for e in (t.first,t.second,t.sigma):visit(e,d+1)
        elif isinstance(t, (sk.Fst,sk.Snd)):
            visit(t.pair,d+1)
        elif isinstance(t, sk.Id):
            for e in (t.ty,t.left,t.right):visit(e,d+1)
        elif isinstance(t,sk.Refl):
            visit(t.ty,d+1);visit(t.value,d+1)
        elif isinstance(t,sk.Ann):
            visit(t.term,d+1);visit(t.ty,d+1)
        else:
            raise DependentModalError('unsupported raw syntax constructor')
    for i,e in enumerate(ctx):
        visit(e,0)
        if not sk.scoped(e,i):raise DependentModalError('escaped telescope variable')
    visit(term,0);visit(ty,0)
    _require_budget(budget)


def _attempt_primary(ctx, term, ty):
    try:
        sk.check(ctx,term,ty)
        return 'ACCEPTED',''
    except sk.Unknown as e:
        return 'UNKNOWN', str(e)
    except (sk.KernelError, ValueError, TypeError, IndexError, RecursionError) as e:
        return 'REJECTED',str(e)


def _attempt_secondary(ctx, term, ty, budget):
    try:
        w = ik.Work(budget)
        ictx = tuple(tp._tuple_tree(t) for t in ctx)
        ik.verify_context(ictx,w)
        ik.verify(ictx,tp._tuple_tree(term),tp._tuple_tree(ty),w)
        return 'ACCEPTED',''
    except ik.Indeterminate as e:
        return 'UNKNOWN',str(e)
    except (ik.BadJudgment, ValueError, TypeError, IndexError, RecursionError) as e:
        return 'REJECTED',str(e)


def review(context: sk.Context, term: sk.Expr, ty: sk.Expr, *, budget=100000) -> Review:
    """Reviewer agreements are *observations*, not trusted theorem issuance."""
    try:
        _profile(context,term,ty,budget)
    except (DependentModalError, RecursionError) as e:
        return Review('AGREED_REJECTED','REJECTED','REJECTED',str(e))
    left, why_left = _attempt_primary(context,term,ty)
    right, why_right = _attempt_secondary(context,term,ty,budget)
    if 'UNKNOWN' in (left,right):return Review('UNKNOWN',left,right,why_left or why_right)
    if left != right:return Review('DISAGREEMENT',left,right,why_left+' | '+why_right)
    if left == 'REJECTED':return Review('AGREED_REJECTED',left,right,why_left+' | '+why_right)
    return Review('AGREED_TYPED',left,right,'reference rechecking, NO PROOF AUTHORITY')


def quote(context: sk.Context, term: sk.Expr, ty: sk.Expr, *, budget=100000) -> DependentBox:
    status = review(context,term,ty,budget=budget)
    if status.status != 'AGREED_TYPED':
        raise DependentModalError('quotation rejected or unknown: '+status.status+' '+status.detail)
    return DependentBox(context,term,ty)


def syntax_head(q: DependentBox) -> str:
    """Pure syntactic analysis; MUST NOT normalize before inspection."""
    if not isinstance(q,DependentBox):raise DependentModalError('not contextual code')
    tags = (sk.Var,sk.Sort,sk.Pi,sk.Lam,sk.App,sk.Sigma,sk.Pair,
            sk.Fst,sk.Snd,sk.Unit,sk.Star,sk.Id,sk.Refl,sk.J,sk.Let,sk.Ann)
    if not isinstance(q.term,tags):raise DependentModalError('unsupported syntax')
    return type(q.term).__name__


def _require_box(q: DependentBox, budget:int) -> None:
    if not isinstance(q,DependentBox):raise DependentModalError('not a modal candidate')
    r=review(q.context,q.term,q.type,budget=budget)
    if r.status != 'AGREED_TYPED':raise DependentModalError('recheck failed: '+r.status)


def splice(q: DependentBox, target:sk.Context, sigma:cm.Substitution, *, budget=100000)->DependentBox:
    """Dependent contextual splice σ: Γ→Δ with type A[σ] (not original A)."""
    _require_box(q,budget)
    import typed_telescope_reference as tt
    check=tt.review_spine(q.context,target,sigma,budget=budget)
    if check.status != 'AGREED_TYPED':
        raise DependentModalError('dependent substitution not checked: '+check.status)
    return quote(target, cm.substitute(q.term,sigma),cm.substitute(q.type,sigma),budget=budget)


def _close(q:DependentBox, env:tuple[sk.Expr,...], budget:int)->DependentBox:
    if type(env) is not tuple or len(env)!=len(q.context):
        raise DependentModalError('dependent environment has wrong shape')
    # The newest variable is #0; environment is ordered oldest-first.
    try:
        sigma=cm.Substitution(len(q.context),0,tuple(reversed(env)))
    except (cm.IllScoped, ValueError, TypeError) as exc:
        raise DependentModalError('closing substitution escapes its empty context') from exc
    return splice(q,(),sigma,budget=budget)


def eval(q:DependentBox, env:tuple[sk.Expr,...], *, budget=100000)->Evaluated:
    """Evaluate a typed open code candidate under a checked closing telescope.

    Output is a *closed* β/Σ/J/ζ normal form, never an untrusted Python value
    or sealed theorem; recheck the normalized result and its instantiated type.
    """
    _require_budget(budget)
    closed = _close(q,env,budget)
    try:
        term = sk.normal(closed.term,0,fuel=budget)
        typ = sk.normal(closed.type,0,fuel=budget)
        w=ik.Work(budget)
        right_term=ik.normal(tp._tuple_tree(closed.term),w)
        right_type=ik.normal(tp._tuple_tree(closed.type),w)
        if tp._tuple_tree(term)!=right_term or tp._tuple_tree(typ)!=right_type:
            raise DependentModalError('normalizer disagreement')
        accepted=review((),term,typ,budget=budget)
        if accepted.status!='AGREED_TYPED':
            raise DependentModalError('normal form recheck: '+accepted.status)
        return Evaluated('AGREED_NORMAL',term,typ)
    except (sk.Unknown,ik.Indeterminate) as e:
        raise DependentModalError('UNKNOWN evaluation budget exhausted') from e
    except (sk.KernelError,ik.BadJudgment) as e:
        raise DependentModalError('REJECTED normalization') from e


def eval_closed(q:DependentBox, *, budget=100000)->Evaluated:
    if q.context != ():raise DependentModalError('eval-closed requires empty Γ')
    return eval(q,(),budget=budget)
