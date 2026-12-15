"""Cycle 51 — reference-only transactional dependent elaboration.

This is a deliberately independent *simulation*, not a trusted TC interpreter.
All candidate terms are rechecked with Cycle 50's TWO dependent reviewers.
No Python object, quoted term, saved state or declaration can issue a proof.

Agda: https://agda.github.io/agda-stdlib/v2.2/Agda.Builtin.Reflection.html
Lean: https://github.com/leanprover/lean4/blob/master/src/Lean/Meta/Basic.lean
"""
from __future__ import annotations

from dataclasses import dataclass, field, replace
import unicodedata
from collections.abc import Callable
from typing import Any

import cycle50_dependent_modal_reference as dm
import scoped_kernel_reference as sk
import universe_constraints_reference as uc


class Rejected(Exception):
    """Ordinary elaboration error: may be caught transactionally."""


class Blocked(Exception):
    """Unresolved constraints or budget: NOT an ordinary catchable error."""


@dataclass(frozen=True)
class Symbol:
    namespace: str
    stamp: int
    hint: str


@dataclass(frozen=True)
class Binding:
    """A binder's actual identity, not its Unicode display hint."""
    mark: Symbol
    type: sk.Expr


@dataclass(frozen=True)
class Quoted:
    """Untrusted source syntax. Scoping marks are revalidated at each use."""
    context: sk.Context
    term: sk.Expr
    type: sk.Expr
    binders: tuple[Binding, ...]


@dataclass(frozen=True)
class Definition:
    name: Symbol
    type: sk.Expr
    term: sk.Expr | None
    state: str  # DECLARED | DEFINED; state is never proof authority


@dataclass(frozen=True)
class Outcome:
    status: str  # REFERENCE_ACCEPTED | REJECTED | BLOCKED
    value: Any = None
    detail: str = ''
    revision: int = 0


@dataclass
class _Draft:
    """Unpublished compiler state, copied at transaction boundaries."""
    signatures: dict[Symbol, Definition] = field(default_factory=dict)
    namespace: dict[str, Symbol] = field(default_factory=dict)
    constraints: list[uc.Constraint] = field(default_factory=list)
    assignments: dict[int, uc.LevelTerm] = field(default_factory=dict)
    scopes: set[Symbol] = field(default_factory=set)
    commit_on_block_requested: bool = False

    def fork(self) -> '_Draft':
        return _Draft(dict(self.signatures), dict(self.namespace),
                      list(self.constraints), dict(self.assignments),
                      set(self.scopes), self.commit_on_block_requested)


class Elaborator:
    """Atomic experimental elaboration with a fail-closed admission boundary.

    A successful transaction publishes CLOSED, independently rechecked
    declarations only. Merely obtaining a Python Definition/Quoted/Outcome
    is not a proof. External I/O and opaque TC capabilities are absent.
    """
    def __init__(self):
        self._published = _Draft()
        self._stamps: set[Symbol] = set()
        self._next = 0  # Never restored on rollback: freshness survives failure.
        self.revision = 0
        self._running = False

    def fresh_name(self, namespace: str, hint: str) -> Symbol:
        if (not isinstance(namespace, str) or not namespace
                or not isinstance(hint, str) or not hint
                or any(unicodedata.normalize('NFC', n) != n for n in (namespace,hint))):
            raise Rejected('qualified names must be nonempty NFC text')
        mark = Symbol(namespace, self._next, hint)
        self._next += 1
        self._stamps.add(mark)
        return mark

    def _require_symbol(self, sym: Symbol) -> None:
        if type(sym) is not Symbol or sym not in self._stamps:
            raise Rejected('forged or foreign name identity')

    def run(self, action: Callable[['Transaction'], Any], *, fuel: int = 100000) -> Outcome:
        """All-or-nothing public transaction. No partial definitions escape."""
        if self._running:
            return Outcome('REJECTED', None, 'nested top-level transaction forbidden', self.revision)
        draft = self._published.fork()
        self._running = True
        try:
            tx = Transaction(self, draft, fuel)
            val = action(tx)
            tx.finish()
            self._published = draft
            self.revision += 1
            return Outcome('REFERENCE_ACCEPTED', val, 'NOT a proof certificate', self.revision)
        except Blocked as exc:
            return Outcome('BLOCKED', None, str(exc), self.revision)
        except (Rejected, dm.DependentModalError) as exc:
            return Outcome('REJECTED', None, str(exc), self.revision)
        finally:
            self._running = False

    def published(self) -> tuple[Definition, ...]:
        return tuple(self._published.signatures.values())

    def get(self, symbol: Symbol) -> Definition | None:
        self._require_symbol(symbol)
        return self._published.signatures.get(symbol)


class Transaction:
    """Reference transactional TC operations; not an ordinary effect monad."""
    def __init__(self, owner: Elaborator, state: _Draft, fuel: int):
        if type(fuel) is not int or fuel < 1 or fuel > 1_000_000:
            raise Rejected('invalid transaction work budget')
        self.owner = owner
        self.state = state
        self.fuel = fuel

    def _tick(self) -> None:
        if self.fuel == 0: raise Blocked('elaboration work budget exhausted')
        self.fuel -= 1

    def _name(self, symbol: Symbol) -> str:
        self.owner._require_symbol(symbol)
        return f'{symbol.namespace}.{symbol.hint}'

    def declare_def(self, symbol: Symbol, typ: sk.Expr) -> None:
        self._tick()
        name = self._name(symbol)
        if name in self.state.namespace or symbol in self.state.signatures:
            raise Rejected('duplicate declaration: ' + name)
        status = dm.review((), typ, sk.Sort(0), budget=max(1,self.fuel))
        # Some types live in higher universes; accept only when a predicative
        # universe can actually be inferred by the independent checkers.
        if status.status != 'AGREED_TYPED':
            try:
                for level in range(1, 9):
                    status = dm.review((), typ, sk.Sort(level), budget=max(1,self.fuel))
                    if status.status == 'AGREED_TYPED': break
                    if status.status in ('UNKNOWN','DISAGREEMENT'): break
            except (ValueError,TypeError,RecursionError) as exc:
                raise Rejected('invalid declaration type') from exc
        if status.status in ('UNKNOWN','DISAGREEMENT'):
            raise Blocked('unresolved or inconsistent type formation')
        if status.status != 'AGREED_TYPED':
            raise Rejected('declaration type is ill formed')
        self.state.namespace[name] = symbol
        self.state.signatures[symbol] = Definition(symbol, typ, None, 'DECLARED')

    def define_fun(self, symbol: Symbol, term: sk.Expr) -> None:
        self._tick()
        self.owner._require_symbol(symbol)
        info = self.state.signatures.get(symbol)
        if info is None or info.state != 'DECLARED':
            raise Rejected('definition lacks an open signature')
        verdict = dm.review((), term, info.type, budget=max(1,self.fuel))
        if verdict.status in ('UNKNOWN','DISAGREEMENT'):
            raise Blocked('definition could not be independently rechecked')
        if verdict.status != 'AGREED_TYPED':
            raise Rejected('term does not inhabit its declared type')
        self.state.signatures[symbol] = replace(info, term=term, state='DEFINED')

    def declare_postulate(self, *_args: Any) -> None:
        raise Rejected('axiom-free declaration policy forbids postulates')

    def quote(self, ctx: sk.Context, term: sk.Expr, typ: sk.Expr,
              *, hints: tuple[str, ...] = ()) -> Quoted:
        self._tick()
        if not hints: hints = tuple('x' for _ in ctx)
        if type(hints) is not tuple or len(hints) != len(ctx):
            raise Rejected('binder hint arity mismatch')
        try:
            dm.quote(ctx,term,typ,budget=max(1,self.fuel))
        except dm.DependentModalError as exc:
            if 'UNKNOWN' in str(exc) or 'DISAGREEMENT' in str(exc):
                raise Blocked('quoted source not decisively typed') from exc
            raise Rejected('invalid quoted source') from exc
        binders = tuple(Binding(self.owner.fresh_name('binder',hint),ty)
                        for hint,ty in zip(hints,ctx))
        self.state.scopes.update(b.mark for b in binders)
        return Quoted(ctx,term,typ,binders)

    def unquote(self, q: Quoted, expected: sk.Expr,
                *, scope: tuple[Symbol, ...] = ()) -> dm.DependentBox:
        self._tick()
        if not isinstance(q, Quoted) or not isinstance(scope, tuple):
            raise Rejected('malformed reflected quotation')
        if len(q.binders) != len(q.context) or len(scope) != len(q.context):
            raise Rejected('quotation has wrong scope')
        for b, entry, identity in zip(q.binders,q.context,scope):
            if (not isinstance(b,Binding) or b.type != entry
                    or b.mark != identity):
                raise Rejected('hygienic binder identity mismatch')
            self.owner._require_symbol(identity)
            if identity not in self.state.scopes:
                raise Rejected('quotation scope was rolled back or is stale')
        status = dm.review(q.context,q.term,expected,budget=max(1,self.fuel))
        if status.status in ('UNKNOWN','DISAGREEMENT'):
            raise Blocked('unquotation constraint unresolved')
        if status.status != 'AGREED_TYPED':
            raise Rejected('unquoted term has wrong dependent type')
        try:
            return dm.quote(q.context,q.term,expected,budget=max(1,self.fuel))
        except dm.DependentModalError as exc:
            raise Rejected('unquotation rechecking rejected') from exc

    def add_universe_constraint(self, constraint: uc.Constraint) -> None:
        self._tick()
        if not isinstance(constraint,uc.Constraint):raise Rejected('malformed universe constraint')
        self.state.constraints.append(constraint)

    def assign_universe(self, index: int, level: uc.LevelTerm) -> None:
        self._tick()
        if type(index) is not int or index < 0:raise Rejected('bad universe metavariable')
        if index in self.state.assignments and self.state.assignments[index] != level:
            raise Rejected('conflicting universe assignment')
        self.state.assignments[index] = level

    def no_constraints(self) -> None:
        self._tick()
        verdict = uc.judge_all(self.state.constraints,self.state.assignments,fuel=max(1,self.fuel))
        if verdict.status is uc.Status.UNKNOWN: raise Blocked('unresolved universe constraints')
        if verdict.status is uc.Status.REJECTED: raise Rejected('inconsistent universe constraints')

    def block(self, reason: str) -> None:
        raise Blocked(reason)

    def commit_tc(self) -> None:
        """Record an Agda-style commit-on-block request; NEVER certify a term.

        In this conservative model, even a commitTC request cannot publish
        incomplete declarations when a blocker aborts the transaction.
        Agda's finer-grained metavariable rollback is a compiler obligation.
        """
        self._tick()
        self.state.commit_on_block_requested = True

    def catch(self, primary: Callable[['Transaction'], Any],
              fallback: Callable[['Transaction'], Any]) -> Any:
        """catchTC catches type errors only, restoring all failed writes."""
        snapshot = self.state.fork()
        try: return primary(self)
        except Rejected:
            self._restore(snapshot)
            return fallback(self)

    def speculative(self, action: Callable[['Transaction'], tuple[Any,bool]]) -> Any:
        """Agda runSpeculative: False restores declarations and constraints."""
        snapshot = self.state.fork()
        try:
            result = action(self)
            if (not isinstance(result,tuple) or len(result)!=2
                    or type(result[1]) is not bool):
                raise Rejected('runSpeculative must return (value, Bool)')
            value, keep = result
            if not keep:self._restore(snapshot)
            return value
        except (Rejected,Blocked):
            self._restore(snapshot)
            raise

    def _restore(self, snapshot: _Draft) -> None:
        self.state.signatures = snapshot.signatures
        self.state.namespace = snapshot.namespace
        self.state.constraints = snapshot.constraints
        self.state.assignments = snapshot.assignments
        self.state.scopes = snapshot.scopes
        self.state.commit_on_block_requested = snapshot.commit_on_block_requested

    def finish(self) -> None:
        self.no_constraints()
        for declaration in self.state.signatures.values():
            if declaration.state != 'DEFINED' or declaration.term is None:
                raise Blocked('unresolved declaration awaiting definition')
            status = dm.review((),declaration.term,declaration.type,budget=max(1,self.fuel))
            if status.status in ('UNKNOWN','DISAGREEMENT'):
                raise Blocked('final independent recheck inconclusive')
            if status.status != 'AGREED_TYPED':
                raise Rejected('final independent type checking failed')
