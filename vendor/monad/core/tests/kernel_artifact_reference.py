"""Cycle 21: strict CLOSED λΠΣ𝒰Id proof-artifact admission *reference model*.

Not a native Monad kernel, a certificate, or a verified implementation.
This module deliberately imports the Cycle 20 reference checker, NOT its
elaborator. No input-supplied 'checked', 'axiom', 'trust', or admission bit
is ever honored. A SHA-256 is an artifact identifier, not proof evidence.

On the wire: canonical UTF-8 JSON, exactly four named fields. The grammar is
written in docs/Derivation-Proof-Artifacts.org. All code paths are bounded
before recursive decoding; out-of-budget reference checking returns UNKNOWN.
"""
from __future__ import annotations

import hashlib
import json
from dataclasses import dataclass
from typing import Any

import scoped_kernel_reference as sc

FORMAT = 'monad.closed-judgment/1'
MAX_BYTES = 65536
MAX_DEPTH = 48
MAX_NODES = 512
MAX_LEVEL = 32


class InvalidArtifact(ValueError):
    """Untrusted syntax / false judgment. Never evidence of inconsistency."""


@dataclass(frozen=True)
class Request:
    term: sc.Expr
    goal: sc.Expr
    digest: str


@dataclass(frozen=True)
class Review:
    status: str  # REFERENCE_CHECKED | REJECTED | UNKNOWN
    reason: str
    digest: str | None = None  # identity, not a certificate


def _reject_constants(value: str) -> None:
    raise InvalidArtifact(f'non-JSON numeric constant: {value}')


def _unique_pairs(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
    result: dict[str, Any] = {}
    for k, v in pairs:
        if k in result:
            raise InvalidArtifact(f'duplicate JSON object key: {k}')
        result[k] = v
    return result


# Tag -> number of arguments. No extensibility or implicit coercions.
ARITIES = {
    'var': 1, 'sort': 1, 'pi': 2, 'lam': 2, 'app': 2,
    'sigma': 2, 'pair': 3, 'fst': 1, 'snd': 1,
    'unit': 0, 'star': 0, 'id': 3, 'refl': 2,
    'j': 6, 'let': 3, 'ann': 2,
}
CONSTRUCTORS = {
    'pi': sc.Pi, 'lam': sc.Lam, 'app': sc.App, 'sigma': sc.Sigma,
    'pair': sc.Pair, 'fst': sc.Fst, 'snd': sc.Snd,
    'unit': sc.Unit, 'star': sc.Star, 'id': sc.Id,
    'refl': sc.Refl, 'j': sc.J, 'let': sc.Let, 'ann': sc.Ann,
}
REVERSE = {v: k for k, v in CONSTRUCTORS.items()}


def _node(value: Any, depth: int, remaining: list[int]) -> sc.Expr:
    if depth > MAX_DEPTH:
        raise InvalidArtifact('structural depth exceeded')
    remaining[0] -= 1
    if remaining[0] < 0:
        raise InvalidArtifact('structural node budget exceeded')
    if not isinstance(value, list) or not value or type(value[0]) is not str:
        raise InvalidArtifact('every term must be a tagged array')
    tag = value[0]
    if tag not in ARITIES or len(value) != ARITIES[tag] + 1:
        raise InvalidArtifact(f'unknown constructor or wrong arity: {tag}')
    if tag in ('var', 'sort'):
        n = value[1]
        if type(n) is not int or n < 0:
            raise InvalidArtifact('indices and universe levels must be natural numbers, not booleans')
        if tag == 'sort':
            if n > MAX_LEVEL:
                raise InvalidArtifact('universe level exceeds wire-profile bound')
            return sc.Sort(n)
        if n > MAX_NODES:
            raise InvalidArtifact('variable index exceeds structural bound')
        return sc.Var(n)
    args = tuple(_node(x, depth + 1, remaining) for x in value[1:])
    return CONSTRUCTORS[tag](*args)


def _encode_node(value: sc.Expr) -> list[Any]:
    if isinstance(value, sc.Var):
        return ['var', value.index]
    if isinstance(value, sc.Sort):
        return ['sort', value.level]
    kind = type(value)
    if kind not in REVERSE:
        raise InvalidArtifact('unsupported in-memory candidate constructor')
    import dataclasses
    return [REVERSE[kind], *(_encode_node(getattr(value, f.name)) for f in dataclasses.fields(value))]


def canonical_bytes(term: sc.Expr, goal: sc.Expr) -> bytes:
    """Serialization does not type-check; review() must recheck the result."""
    obj = {'format': FORMAT, 'context': [], 'term': _encode_node(term), 'type': _encode_node(goal)}
    return json.dumps(obj, sort_keys=True, separators=(',', ':'), ensure_ascii=True,
                      allow_nan=False).encode('utf-8')


def decode(blob: bytes) -> Request:
    if type(blob) is not bytes or not blob or len(blob) > MAX_BYTES:
        raise InvalidArtifact('artifact must contain 1..65536 bytes')
    try:
        obj = json.loads(blob.decode('utf-8', 'strict'),
                         object_pairs_hook=_unique_pairs, parse_constant=_reject_constants)
    except (UnicodeError, json.JSONDecodeError, RecursionError, ValueError, OverflowError) as ex:
        raise InvalidArtifact(f'invalid JSON: {ex}') from ex
    if type(obj) is not dict or set(obj) != {'format', 'context', 'term', 'type'}:
        raise InvalidArtifact('envelope fields must be exactly format, context, term, type')
    if obj['format'] != FORMAT or type(obj['format']) is not str:
        raise InvalidArtifact('unsupported format version')
    if type(obj['context']) is not list or obj['context']:
        raise InvalidArtifact('theorem admission requires a closed, empty context')
    expected = json.dumps(obj, sort_keys=True, separators=(',', ':'),
                          ensure_ascii=True, allow_nan=False).encode('utf-8')
    if expected != blob:
        raise InvalidArtifact('noncanonical serialization')
    remaining = [MAX_NODES]
    try:
        term = _node(obj['term'], 0, remaining)
        goal = _node(obj['type'], 0, remaining)
    except (RecursionError, TypeError) as ex:
        raise InvalidArtifact(f'invalid term structure: {ex}') from ex
    # No claim of type correctness follows from parsing or mere closedness.
    try:
        sc.require_scoped(term, 0)
        sc.require_scoped(goal, 0)
    except sc.KernelError as ex:
        raise InvalidArtifact(str(ex)) from ex
    return Request(term, goal, hashlib.sha256(blob).hexdigest())


def review(blob: bytes) -> Review:
    try:
        request = decode(blob)
    except InvalidArtifact as ex:
        return Review('REJECTED', str(ex))
    try:
        # A candidate is not a theorem merely because it has an inferred type:
        # first check the declared proposition/type really inhabits a universe.
        inferred_kind = sc.synth((), request.goal)
        if not isinstance(inferred_kind, sc.Sort):
            raise sc.KernelError('declared theorem type does not inhabit a universe')
        sc.check_closed(request.term, request.goal)
    except sc.Unknown as ex:
        return Review('UNKNOWN', str(ex), request.digest)
    except RecursionError:
        return Review('UNKNOWN', 'reference checker recursion bound', request.digest)
    except sc.KernelError as ex:
        return Review('REJECTED', str(ex), request.digest)
    return Review('REFERENCE_CHECKED', 'independent-from-elaborator Python reference recheck; NOT a native certificate', request.digest)
