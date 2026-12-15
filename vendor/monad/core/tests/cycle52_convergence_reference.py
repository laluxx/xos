"""Cycle 52 — complete bounded reference path for contextual dependent programs.

Canonical user *candidates* only → checked contextual quotation → atomic TC
transaction → independently checked dependent evaluation → canonical closed
artifact → TWO independent reference artifact reviewers.

This does not parse Monad source, lower HIR, invoke monadc, execute IO, or issue
kernel proof certificates. In particular hashes and successful comparison
results are identifiers/observations, NEVER proof authority.
"""
from __future__ import annotations

from dataclasses import dataclass
import json
import unicodedata
from typing import Any

import cycle50_dependent_modal_reference as modal
import cycle51_transactional_reference as tc
import dual_kernel_reference as dual
import kernel_artifact_reference as wire
import scoped_kernel_reference as sk

FORMAT = 'monad.modal-convergence/1'
MAX_BYTES = 65536
MAX_DECLARATIONS = 16


@dataclass(frozen=True)
class Verdict:
    status: str  # REFERENCE_EVALUATED | REFERENCE_PUBLISHED | REJECTED | UNKNOWN | DISAGREEMENT
    phase: str
    detail: str
    artifacts: tuple[bytes, ...] = ()  # Untrusted canonical transport, NOT certificates.
    revision: int = 0


@dataclass(frozen=True)
class _Evaluation:
    context: tuple[sk.Expr, ...]
    term: sk.Expr
    typ: sk.Expr
    environment: tuple[sk.Expr, ...]


@dataclass(frozen=True)
class _Publication:
    declarations: tuple[tuple[str, sk.Expr, sk.Expr], ...]


def _canonical(obj: dict[str, Any]) -> bytes:
    return json.dumps(obj, sort_keys=True, separators=(',', ':'),
                      ensure_ascii=True, allow_nan=False).encode('utf-8')


def _node(term: sk.Expr) -> list[Any]:
    return wire._encode_node(term)  # Pure serialization; cannot issue authority.


def evaluation_request(context: tuple[sk.Expr, ...], term: sk.Expr,
                       typ: sk.Expr, environment: tuple[sk.Expr, ...]) -> bytes:
    return _canonical({'format': FORMAT, 'operation': 'eval',
                       'context': [_node(x) for x in context],
                       'term': _node(term), 'type': _node(typ),
                       'environment': [_node(x) for x in environment]})


def publication_request(items: tuple[tuple[str, sk.Expr, sk.Expr], ...]) -> bytes:
    return _canonical({'format': FORMAT, 'operation': 'publish',
                       'declarations': [{'name': name, 'type': _node(typ),
                                         'term': _node(term)}
                                        for name, typ, term in items]})


def _decode(blob: bytes) -> _Evaluation | _Publication:
    if type(blob) is not bytes or not 0 < len(blob) <= MAX_BYTES:
        raise tc.Rejected('request exceeds strict wire bounds')
    try:
        obj = json.loads(blob.decode('utf-8', 'strict'),
                         object_pairs_hook=wire._unique_pairs,
                         parse_constant=wire._reject_constants)
    except (UnicodeError, ValueError, TypeError, RecursionError) as exc:
        raise tc.Rejected('invalid JSON input') from exc
    if type(obj) is not dict or obj.get('format') != FORMAT:
        raise tc.Rejected('unsupported envelope or format version')
    if _canonical(obj) != blob:
        raise tc.Rejected('noncanonical request')
    op = obj.get('operation')
    remaining = [wire.MAX_NODES]

    def term(value: Any) -> sk.Expr:
        try:
            return wire._node(value, 0, remaining)
        except (wire.InvalidArtifact, TypeError, ValueError, RecursionError) as exc:
            raise tc.Rejected('malformed expression') from exc

    if op == 'eval' and set(obj) == {'format','operation','context','term','type','environment'}:
        ctx, env = obj['context'], obj['environment']
        if type(ctx) is not list or type(env) is not list or len(ctx) > 24 or len(env) != len(ctx):
            raise tc.Rejected('context / environment mismatch')
        return _Evaluation(tuple(term(x) for x in ctx), term(obj['term']),
                           term(obj['type']), tuple(term(x) for x in env))
    if op == 'publish' and set(obj) == {'format','operation','declarations'}:
        decls = obj['declarations']
        if type(decls) is not list or not 1 <= len(decls) <= MAX_DECLARATIONS:
            raise tc.Rejected('invalid declaration group size')
        result = []
        seen = set()
        for entry in decls:
            if type(entry) is not dict or set(entry) != {'name','term','type'}:
                raise tc.Rejected('malformed declaration')
            name = entry['name']
            if (type(name) is not str or not name or len(name) > 128
                    or not name.isidentifier() or unicodedata.normalize('NFC',name) != name
                    or name in seen):
                raise tc.Rejected('duplicate, invalid or non-NFC declaration name')
            seen.add(name)
            result.append((name,term(entry['type']),term(entry['term'])))
        return _Publication(tuple(result))
    raise tc.Rejected('unexpected fields or operation')


def _comparison(term: sk.Expr, typ: sk.Expr, budget: int) -> tuple[str, bytes]:
    artifact = wire.canonical_bytes(term,typ)
    if len(artifact) > wire.MAX_BYTES:
        raise tc.Blocked('closed artifact exceeds transport budget')
    result = dual.compare(artifact,second_budget=budget)
    if result.status == 'UNKNOWN':
        raise tc.Blocked('independent artifact review is unknown')
    if result.status == 'DISAGREEMENT':
        raise tc.Rejected('independent artifact reviewers disagree')
    if result.status != 'AGREED_REFERENCE_CHECKED':
        raise tc.Rejected('independent artifact review rejected')
    return result.status,artifact


def run(blob: bytes, *, budget: int = 100000,
        engine: tc.Elaborator | None = None) -> Verdict:
    """Reference only. Engine injection permits verifying atomic rollback.

    Native compiler/toolchain is deliberately NOT used by this API. The
    separate native gate requires an actual monadc integration driver.
    """
    compiler = engine if engine is not None else tc.Elaborator()
    if type(budget) is not int or not 1 <= budget <= 1_000_000:
        return Verdict('REJECTED','transport','invalid work budget',revision=compiler.revision)
    try:
        request = _decode(blob)
    except tc.Rejected as exc:
        return Verdict('REJECTED','transport',str(exc),revision=compiler.revision)
    phase = 'elaboration'
    artifacts: list[bytes] = []
    try:
        if isinstance(request,_Evaluation):
            def action(tx: tc.Transaction):
                q = tx.quote(request.context,request.term,request.typ)
                source = tx.unquote(q,request.typ,scope=tuple(b.mark for b in q.binders))
                value = modal.eval(source,request.environment,budget=max(1,min(budget,tx.fuel)))
                _,art = _comparison(value.term,value.type,max(1,min(budget,tx.fuel)))
                artifacts.append(art)
                return value
            result = compiler.run(action,fuel=budget)
            accepted = 'REFERENCE_EVALUATED'
            phase = 'evaluation+dual-review'
        else:
            def action(tx: tc.Transaction):
                for name, typ, term in request.declarations:
                    symbol = compiler.fresh_name('Monad.Generated',name)
                    tx.declare_def(symbol,typ)
                    tx.define_fun(symbol,term)
                    _, art = _comparison(term,typ,max(1,min(budget,tx.fuel)))
                    artifacts.append(art)
            result = compiler.run(action,fuel=budget)
            accepted = 'REFERENCE_PUBLISHED'
            phase = 'atomic-declaration+dual-review'
    except tc.Blocked as exc:
        return Verdict('UNKNOWN',phase,str(exc),revision=compiler.revision)
    except (tc.Rejected,modal.DependentModalError,ValueError,TypeError,RecursionError) as exc:
        return Verdict('REJECTED',phase,str(exc),revision=compiler.revision)
    if result.status == 'REFERENCE_ACCEPTED':
        if len(artifacts) != (1 if isinstance(request,_Evaluation) else len(request.declarations)):
            return Verdict('DISAGREEMENT',phase,'missing independent replay',revision=compiler.revision)
        return Verdict(accepted,phase,'reference observations only; no native proof authority',
                       tuple(artifacts),compiler.revision)
    return Verdict(('UNKNOWN' if result.status == 'BLOCKED' else
                    'DISAGREEMENT' if 'independent artifact reviewers disagree' in result.detail
                    else 'REJECTED'), phase,result.detail,revision=compiler.revision)
