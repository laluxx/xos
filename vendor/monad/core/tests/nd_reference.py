"""Cycle 18: independent *finite* intuitionistic natural-deduction model.

This is not a kernel and does not run Monad. The object calculus is intentionally
small: ⊤, ⊥, atoms, ∧, ∨, ⇒. An explicit, independently recomputed judgment
checks every subtree; a structurally recursive transform implements admissible
renaming and simultaneous substitution. A finite Kripke oracle observes
semantic soundness for finite frames only (not a mathematical proof of it).
"""
from __future__ import annotations

from dataclasses import dataclass
from itertools import product
from typing import FrozenSet


@dataclass(frozen=True)
class Formula:
    op: str
    args: tuple[object, ...] = ()

    def __str__(self) -> str:
        if self.op == 'atom':
            return str(self.args[0])
        if self.op == 'top':
            return '⊤'
        if self.op == 'bottom':
            return '⊥'
        sym = {'and': '∧', 'or': '∨', 'imp': '⇒'}[self.op]
        return f'({self.args[0]} {sym} {self.args[1]})'


TOP = Formula('top')
BOT = Formula('bottom')


def atom(name: str) -> Formula:
    if not name:
        raise ValueError('atom name must not be empty')
    return Formula('atom', (name,))


def conj(a: Formula, b: Formula) -> Formula:
    return Formula('and', (a, b))


def disj(a: Formula, b: Formula) -> Formula:
    return Formula('or', (a, b))


def imp(a: Formula, b: Formula) -> Formula:
    return Formula('imp', (a, b))


@dataclass(frozen=True)
class Term:
    kind: str
    formula: Formula
    args: tuple[object, ...] = ()


def hyp(index: int, formula: Formula) -> Term:
    return Term('hyp', formula, (index,))


def unit() -> Term:
    return Term('unit', TOP)


def abort(proof: Term, result: Formula) -> Term:
    return Term('abort', result, (proof,))


def pair(a: Term, b: Term) -> Term:
    return Term('pair', conj(a.formula, b.formula), (a, b))


def fst(p: Term) -> Term:
    assert p.formula.op == 'and'
    return Term('fst', p.formula.args[0], (p,))


def snd(p: Term) -> Term:
    assert p.formula.op == 'and'
    return Term('snd', p.formula.args[1], (p,))


def inl(p: Term, q: Formula) -> Term:
    return Term('inl', disj(p.formula, q), (p,))


def inr(q: Term, p: Formula) -> Term:
    return Term('inr', disj(p, q.formula), (q,))


def case(scrutinee: Term, left: Term, right: Term) -> Term:
    return Term('case', left.formula, (scrutinee, left, right))


def lam(p: Formula, body: Term) -> Term:
    return Term('lam', imp(p, body.formula), (body,))


def app(function: Term, argument: Term) -> Term:
    assert function.formula.op == 'imp'
    return Term('app', function.formula.args[1], (function, argument))


Context = tuple[Formula, ...]  # outermost first; de Bruijn 0 is last


class ProofError(ValueError):
    pass


def _must(predicate: bool, message: str) -> None:
    if not predicate:
        raise ProofError(message)


def check(gamma: Context, proof: Term) -> Formula:
    """Reconstruct the principal conclusion, rejecting every forged index.

    No trusted status follows from a Term annotation: annotations are compared
    against reconstructed results and may not authorize a proof themselves.
    """
    k, a, expected = proof.kind, proof.args, proof.formula
    if k == 'hyp':
        n = a[0]
        _must(isinstance(n, int) and not isinstance(n, bool) and 0 <= n < len(gamma), 'unbound hypothesis')
        result = gamma[-1-n]
    elif k == 'unit':
        _must(not a, 'invalid unit payload')
        result = TOP
    elif k == 'abort':
        _must(check(gamma, a[0]) == BOT, '⊥E requires falsity')
        result = expected
    elif k == 'pair':
        result = conj(check(gamma, a[0]), check(gamma, a[1]))
    elif k == 'fst':
        source = check(gamma, a[0])
        _must(source.op == 'and', '∧E₁ requires conjunction')
        result = source.args[0]
    elif k == 'snd':
        source = check(gamma, a[0])
        _must(source.op == 'and', '∧E₂ requires conjunction')
        result = source.args[1]
    elif k == 'inl':
        _must(expected.op == 'or' and check(gamma, a[0]) == expected.args[0], '∨I₁ type mismatch')
        result = expected
    elif k == 'inr':
        _must(expected.op == 'or' and check(gamma, a[0]) == expected.args[1], '∨I₂ type mismatch')
        result = expected
    elif k == 'case':
        scrutinee = check(gamma, a[0])
        _must(scrutinee.op == 'or', '∨E requires disjunction')
        p, q = scrutinee.args
        left = check(gamma + (p,), a[1])
        right = check(gamma + (q,), a[2])
        _must(left == right, '∨E branch goals differ')
        result = left
    elif k == 'lam':
        _must(expected.op == 'imp', '⇒I requires implication goal')
        p, q = expected.args
        _must(check(gamma + (p,), a[0]) == q, '⇒I codomain mismatch')
        result = expected
    elif k == 'app':
        function = check(gamma, a[0])
        argument = check(gamma, a[1])
        _must(function.op == 'imp' and function.args[0] == argument, '⇒E domain mismatch')
        result = function.args[1]
    else:
        raise ProofError(f'unknown inference rule: {k!r}')
    _must(result == expected, f'forged annotated conclusion: {result} ≠ {expected}')
    return result


def rename(proof: Term, rho: tuple[int, ...]) -> Term:
    """Structural de Bruijn renaming: ρ maps old distances to new ones.

    Caller checks every index using check both before and after renaming.
    A transformation itself is not a kernel certificate.
    """
    k, a = proof.kind, proof.args
    if k == 'hyp':
        if a[0] < 0 or a[0] >= len(rho):
            raise ProofError('invalid embedding image')
        return hyp(rho[a[0]], proof.formula)
    if k == 'unit':
        return proof
    if k in ('abort', 'fst', 'snd', 'inl', 'inr'):
        return Term(k, proof.formula, (rename(a[0], rho),))
    if k in ('pair', 'app'):
        return Term(k, proof.formula, (rename(a[0], rho), rename(a[1], rho)))
    extended = (0,) + tuple(i + 1 for i in rho)
    if k == 'lam':
        return Term(k, proof.formula, (rename(a[0], extended),))
    if k == 'case':
        return Term(k, proof.formula, (rename(a[0], rho),
            rename(a[1], extended), rename(a[2], extended)))
    raise ProofError(f'no renaming rule for {k!r}')


def weaken(proof: Term, gamma: Context, fresh: Formula) -> Term:
    _must(check(gamma, proof) == proof.formula, 'input proof invalid')
    result = rename(proof, tuple(range(1, len(gamma) + 1)))
    check(gamma + (fresh,), result)
    return result


def identity_env(gamma: Context) -> tuple[Term, ...]:
    return tuple(hyp(len(gamma)-1-i, p) for i, p in enumerate(gamma))


def _lift(env: tuple[Term, ...], delta: Context, bound: Formula) -> tuple[Term, ...]:
    return tuple(rename(p, tuple(range(1, len(delta) + 1))) for p in env) + (hyp(0, bound),)


def _substitute(proof: Term, env: tuple[Term, ...], delta: Context) -> Term:
    k, a = proof.kind, proof.args
    if k == 'hyp':
        return env[-1-a[0]]
    if k == 'unit':
        return proof
    if k in ('abort', 'fst', 'snd', 'inl', 'inr'):
        return Term(k, proof.formula, (_substitute(a[0], env, delta),))
    if k in ('pair', 'app'):
        return Term(k, proof.formula,
                    (_substitute(a[0], env, delta), _substitute(a[1], env, delta)))
    if k == 'lam':
        bound = proof.formula.args[0]
        return Term(k, proof.formula, (_substitute(a[0], _lift(env, delta, bound), delta + (bound,)),))
    if k == 'case':
        left_bound, right_bound = a[0].formula.args
        return Term(k, proof.formula,
            (_substitute(a[0], env, delta),
             _substitute(a[1], _lift(env, delta, left_bound), delta + (left_bound,)),
             _substitute(a[2], _lift(env, delta, right_bound), delta + (right_bound,))))
    raise ProofError(f'no substitution rule for {k!r}')


def substitute(proof: Term, gamma: Context, delta: Context, env: tuple[Term, ...]) -> Term:
    """Finite capture-free proof substitution (derived cut)."""
    check(gamma, proof)
    _must(len(gamma) == len(env), 'environment length does not match source telescope')
    for a, assigned in zip(gamma, env):
        _must(check(delta, assigned) == a, 'substitution does not preserve hypothesis type')
    result = _substitute(proof, env, delta)
    _must(check(delta, result) == proof.formula, 'substitution did not preserve theorem')
    return result


def cut(gamma: Context, lemma: Term, body: Term) -> Term:
    check(gamma, lemma)
    check(gamma + (lemma.formula,), body)
    return substitute(body, gamma + (lemma.formula,), gamma,
                      identity_env(gamma) + (lemma,))


def example_identity(p: Formula) -> Term:
    return lam(p, hyp(0, p))


def example_compose(p: Formula, q: Formula, r: Formula) -> Term:
    return lam(imp(q, r), lam(imp(p, q), lam(p,
        app(hyp(2, imp(q, r)), app(hyp(1, imp(p, q)), hyp(0, p))))))


def example_and_commutes(p: Formula, q: Formula) -> Term:
    return lam(conj(p, q), pair(snd(hyp(0, conj(p, q))), fst(hyp(0, conj(p, q)))))


def example_or_commutes(p: Formula, q: Formula) -> Term:
    return lam(disj(p, q), case(hyp(0, disj(p, q)),
        inr(hyp(0, p), q), inl(hyp(0, q), p)))


@dataclass(frozen=True)
class Kripke:
    # upper[w] includes w; transitive and reflexive, never merely reachable
    upper: tuple[FrozenSet[int], ...]
    valuations: tuple[FrozenSet[str], ...]

    def __post_init__(self) -> None:
        _must(len(self.upper) == len(self.valuations) and bool(self.upper), 'bad worlds')
        n = len(self.upper)
        for w, future in enumerate(self.upper):
            _must(w in future and all(0 <= v < n for v in future), 'not reflexive')
            for v in future:
                _must(self.upper[v] <= future, 'not transitive')
                _must(self.valuations[w] <= self.valuations[v], 'atomic forcing not persistent')

    def forces(self, w: int, p: Formula) -> bool:
        if p.op == 'top':
            return True
        if p.op == 'bottom':
            return False
        if p.op == 'atom':
            return p.args[0] in self.valuations[w]
        a, b = p.args
        if p.op == 'and':
            return self.forces(w, a) and self.forces(w, b)
        if p.op == 'or':
            return self.forces(w, a) or self.forces(w, b)
        if p.op == 'imp':
            return all(not self.forces(v, a) or self.forces(v, b) for v in self.upper[w])
        raise ValueError('unknown formula')


def finite_chain_frames(names: tuple[str, ...], length: int) -> tuple[Kripke, ...]:
    """All upward-persistent atom assignments over an n-world chain."""
    _must(1 <= length <= 5, 'bounded Kripke reference model')
    future = tuple(frozenset(range(w, length)) for w in range(length))
    # each atom starts holding at threshold 0..length, or never at length
    result = []
    for thresholds in product(range(length + 1), repeat=len(names)):
        worlds = tuple(frozenset(name for name, t in zip(names, thresholds) if w >= t)
                       for w in range(length))
        result.append(Kripke(future, worlds))
    return tuple(result)


def check_finite_soundness(gamma: Context, proof: Term, models: tuple[Kripke, ...]) -> bool:
    check(gamma, proof)
    return all((not all(model.forces(w, p) for p in gamma)) or model.forces(w, proof.formula)
               for model in models for w in range(len(model.upper)))
