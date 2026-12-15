"""Cycle 59 — typed HIR hand-off and separately invoked reference kernel replay.

This is NOT native monadc and cannot issue proof certificates. All authority comes
from the frozen registry and rechecking of explicit scoped terms. The frontend
may propose HIR; the verifier reconstructs everything independently of the HIR's
claimed checks, including each telescope fibre and every dependent application.
The Cycle 58 parser is re-run only to verify source-to-scope correspondence.

A digest is an integrity *observation*, never a signature or trust token.
"""
from __future__ import annotations

from dataclasses import dataclass, fields, is_dataclass, replace
from hashlib import sha256
import json
from typing import Any

import scoped_kernel_reference as k
import cycle53_agda_modules_reference as m
import cycle54_agda_scope_graph_reference as g
import cycle56_agda_dependent_modules_reference as d
import cycle58_agda_source_elaboration_reference as s

VERSION = 'monad.agda.typed-hir.cycle59.v1'
MAX_WIRE = 262144
MAX_NODES = 256
MAX_BINDERS = 64
MAX_EXPR_DEPTH = 128

class HIRError(ValueError):
    """Reject a candidate, never produce an inhabitant of its negation."""


@dataclass(frozen=True)
class HIRBinder:
    name: str
    typ: k.Expr     # in prefix context, before this binder
    identity: str


@dataclass(frozen=True)
class HIRNode:
    kind: str       # signature, body, application, scope
    owner: str
    origin: str | None
    line: int
    column: int
    end_column: int
    binders: tuple[HIRBinder, ...]
    # These are *untrusted* candidate terms and contexts to be checked.
    term: k.Expr | None = None
    typ: k.Expr | None = None
    frozen: k.Expr | None = None
    source_context: k.Context = ()
    target_context: k.Context = ()
    arguments: tuple[k.Expr, ...] = ()
    scope_revision: str = ''


@dataclass(frozen=True)
class HIRUnit:
    schema: str
    source_sha256: str
    registry_sha256: str
    base_revision: str
    result_revision: str
    nodes: tuple[HIRNode, ...]
    digest: str  # integrity only, recomputed, never trusted as evidence


@dataclass(frozen=True)
class ReferenceReview:
    source_sha256: str
    registry_sha256: str
    result_revision: str
    checked_nodes: int
    checked_declarations: int
    checked_applications: int
    status: str = 'REFERENCE_RECHECKED_NOT_KERNEL_AUTHORITY'
    trusted: bool = False


_CONSTRUCTORS = {
    'Var': (k.Var, ('index',)), 'Sort': (k.Sort, ('level',)),
    'Pi': (k.Pi, ('domain','codomain')),
    'Lam': (k.Lam, ('domain','body')),
    'App': (k.App, ('function','argument')),
    'Sigma': (k.Sigma, ('domain','codomain')),
    'Pair': (k.Pair, ('first','second','sigma')),
    'Fst': (k.Fst, ('pair',)), 'Snd': (k.Snd, ('pair',)),
    'Unit': (k.Unit, ()), 'Star': (k.Star, ()),
    'Id': (k.Id, ('ty','left','right')),
    'Refl': (k.Refl, ('ty','value')),
    'J': (k.J, ('ty','anchor','motive','base','target','path')),
    'Let': (k.Let, ('ty','value','body')),
    'Ann': (k.Ann, ('term','ty')),
}


def _expr_to_wire(expr: k.Expr | None, depth: int = 0) -> Any:
    if expr is None: return None
    if depth > MAX_EXPR_DEPTH: raise HIRError('expression too deeply nested')
    tag=type(expr).__name__
    if tag not in _CONSTRUCTORS or type(expr) is not _CONSTRUCTORS[tag][0]:
        raise HIRError('unknown scoped expression constructor')
    _, keys = _CONSTRUCTORS[tag]
    result={'tag':tag}
    for key in keys:
        value=getattr(expr,key)
        if key in ('index','level'):
            if type(value) is not int or value < 0 or value > 100000:
                raise HIRError('invalid de Bruijn index / universe level')
            result[key]=value
        else:
            result[key]=_expr_to_wire(value,depth+1)
    return result


def _expr_from_wire(obj: Any, depth: int = 0) -> k.Expr | None:
    if obj is None: return None
    if depth > MAX_EXPR_DEPTH or type(obj) is not dict:
        raise HIRError('invalid expression shape or depth')
    tag=obj.get('tag')
    if type(tag) is not str or tag not in _CONSTRUCTORS:
        raise HIRError('unrecognized expression tag')
    ctor, keys=_CONSTRUCTORS[tag]
    if set(obj) != set(keys)|{'tag'}:
        raise HIRError('unexpected expression fields')
    values=[]
    for key in keys:
        if key in ('index','level'):
            val=obj[key]
            if type(val) is not int or val<0 or val>100000:
                raise HIRError('invalid index or universe')
        else:
            val=_expr_from_wire(obj[key],depth+1)
            if val is None: raise HIRError('null expression child')
        values.append(val)
    return ctor(*values)


def _decode_cycle58_expr(canon: Any) -> k.Expr | None:
    """Cycle 58's canonical format: reject all classes outside the term AST."""
    if canon is None: return None
    if type(canon) is not dict or set(canon)!= {'$', 'fields'}:
        raise HIRError('invalid source request term')
    tag=canon['$']
    if type(tag) is not str or tag not in _CONSTRUCTORS:
        raise HIRError('invalid source request constructor')
    _,keys=_CONSTRUCTORS[tag]
    ff=canon['fields']
    if type(ff) is not list or [x[0] for x in ff if type(x) is list and len(x)==2]!=list(keys) or len(ff)!=len(keys):
        raise HIRError('invalid source request constructor fields')
    args=[]
    for name, val in ff:
        if name in ('index','level'):
            if type(val) is not int or val < 0: raise HIRError('invalid index or universe')
            args.append(val)
        else:
            child=_decode_cycle58_expr(val)
            if child is None: raise HIRError('null source request expression child')
            args.append(child)
    return _CONSTRUCTORS[tag][0](*args)


def _decode_cycle58_substitution(canon: Any) -> d.ContextMorphism:
    if type(canon) is not dict or canon.get('$')!='ContextMorphism':
        raise HIRError('missing checked application substitution')
    fs=canon.get('fields')
    if type(fs) is not list or len(fs)!=3 or [x[0] for x in fs]!=['source','target','terms']:
        raise HIRError('malformed application substitution')
    def seq(x):
        if type(x) is not list or len(x)>MAX_BINDERS: raise HIRError('oversized substitution')
        return tuple(_decode_cycle58_expr(y) for y in x)
    return d.ContextMorphism(seq(fs[0][1]),seq(fs[1][1]),seq(fs[2][1]))


def _owner_binders(owner: str, registry: g.ModuleRegistry) -> tuple[HIRBinder, ...]:
    if not owner: return ()
    module=registry.fetch(owner)
    return tuple(HIRBinder(name,typ,f'{owner}#parameter{i}')
                 for i,(name,typ) in enumerate(module.parameters))


def _request_to_hir(r: s.Request, registry: g.ModuleRegistry) -> HIRNode:
    kind={'CheckedSignatureRequest':'signature','CheckedBodyRequest':'body',
          'ModuleApplication':'application','ScopeTransformation':'scope'}.get(r.tag)
    if kind is None:raise HIRError('unsupported source request')
    binders=_owner_binders(r.owner,registry)
    common=dict(kind=kind,owner=r.owner,origin=r.origin,
                line=r.span.line,column=r.span.column,end_column=r.span.end_column,
                binders=binders,scope_revision=r.scope_revision)
    if kind in ('signature','body'):
        return HIRNode(**common,term=_decode_cycle58_expr(r.source_type),
                       typ=_decode_cycle58_expr(r.checked_type))
    if kind=='application':
        subst=_decode_cycle58_substitution(r.substitution)
        return HIRNode(**common,source_context=subst.source,target_context=subst.target,
                       arguments=subst.terms)
    if any(x is not None for x in (r.source_type,r.checked_type,r.substitution)):
        raise HIRError('scope observation cannot claim proof terms')
    return HIRNode(**common)


def _node_to_wire(n: HIRNode) -> dict[str, Any]:
    return {
        'kind':n.kind,'owner':n.owner,'origin':n.origin,
        'span':[n.line,n.column,n.end_column],
        'binders':[{'name':b.name,'identity':b.identity,'typ':_expr_to_wire(b.typ)} for b in n.binders],
        'term':_expr_to_wire(n.term),'typ':_expr_to_wire(n.typ),
        'frozen':_expr_to_wire(n.frozen),
        'source_context':[_expr_to_wire(x) for x in n.source_context],
        'target_context':[_expr_to_wire(x) for x in n.target_context],
        'arguments':[_expr_to_wire(x) for x in n.arguments],
        'scope_revision':n.scope_revision,
    }


def _node_from_wire(x: Any) -> HIRNode:
    keys={'kind','owner','origin','span','binders','term','typ','frozen',
          'source_context','target_context','arguments','scope_revision'}
    if type(x) is not dict or set(x)!=keys: raise HIRError('unknown HIR node fields')
    span=x['span']
    if type(span) is not list or len(span)!=3 or any(type(z) is not int or z<1 for z in span):
        raise HIRError('invalid source span')
    binders=x['binders']
    if type(binders) is not list or len(binders)>MAX_BINDERS:
        raise HIRError('invalid binder list')
    bs=[]
    for b in binders:
        if type(b) is not dict or set(b)!= {'name','identity','typ'} or any(type(b[y]) is not str for y in ('name','identity')):
            raise HIRError('malformed binder')
        bs.append(HIRBinder(b['name'],_expr_from_wire(b['typ']),b['identity']))
    def seq(label):
        val=x[label]
        if type(val) is not list or len(val)>MAX_BINDERS:raise HIRError('invalid context/argument sequence')
        return tuple(_expr_from_wire(item) for item in val)
    if type(x['kind']) is not str or type(x['owner']) is not str or type(x['scope_revision']) is not str or (x['origin'] is not None and type(x['origin']) is not str):
        raise HIRError('invalid node metadata')
    return HIRNode(x['kind'],x['owner'],x['origin'],*span,tuple(bs),
                   _expr_from_wire(x['term']),_expr_from_wire(x['typ']),
                   _expr_from_wire(x['frozen']),seq('source_context'),
                   seq('target_context'),seq('arguments'),x['scope_revision'])


def _payload(unit: HIRUnit, digest: bool = True) -> dict:
    result={'schema':unit.schema,'source_sha256':unit.source_sha256,
            'registry_sha256':unit.registry_sha256,'base_revision':unit.base_revision,
            'result_revision':unit.result_revision,
            'nodes':[_node_to_wire(x) for x in unit.nodes]}
    if digest:result['digest']=unit.digest
    return result


def _canonical(x: Any) -> bytes:
    return json.dumps(x,sort_keys=True,ensure_ascii=False,separators=(',',':'),allow_nan=False).encode('utf-8')


def _fingerprint(unit: HIRUnit) -> str:
    return sha256(_canonical(_payload(unit,False))).hexdigest()


def propose(source: str, graph: g.ScopeGraph) -> HIRUnit:
    """Frontend output: always untrusted; recomputed from immutable C58 requests."""
    observed=s.elaborate(source,graph)
    if len(observed.requests)>MAX_NODES:raise HIRError('too many HIR requests')
    nodes=tuple(_request_to_hir(r,graph.registry) for r in observed.requests)
    draft=HIRUnit(VERSION,observed.source_digest,graph.registry.fingerprint,
                  observed.original_revision,observed.graph.revision,nodes,'')
    return replace(draft,digest=_fingerprint(draft))


def to_json(unit: HIRUnit) -> str:
    raw=_canonical(_payload(unit)).decode('utf-8')
    if len(raw.encode('utf-8'))>MAX_WIRE:raise HIRError('serialized HIR exceeds size budget')
    return raw


def from_json(raw: str | bytes) -> HIRUnit:
    if not isinstance(raw,(str,bytes)) or len(raw.encode('utf-8') if isinstance(raw,str) else raw)>MAX_WIRE:
        raise HIRError('invalid or oversized HIR input')
    def unique(pairs):
        result={}
        for key,value in pairs:
            if key in result: raise HIRError('duplicate JSON field')
            result[key]=value
        return result
    try:
        x=json.loads(raw,object_pairs_hook=unique,parse_constant=lambda _ : (_ for _ in ()).throw(HIRError('nonfinite number')))
    except (ValueError,TypeError,UnicodeError,RecursionError) as exc:
        raise HIRError('malformed HIR JSON') from exc
    keys={'schema','source_sha256','registry_sha256','base_revision','result_revision','nodes','digest'}
    if type(x) is not dict or set(x)!=keys or any(type(x[y]) is not str for y in keys-{'nodes'}):
        raise HIRError('invalid HIR envelope')
    if type(x['nodes']) is not list or len(x['nodes'])>MAX_NODES:raise HIRError('invalid HIR node count')
    unit=HIRUnit(x['schema'],x['source_sha256'],x['registry_sha256'],x['base_revision'],
                 x['result_revision'],tuple(_node_from_wire(n) for n in x['nodes']),x['digest'])
    if unit.schema != VERSION: raise HIRError('unsupported HIR schema')
    if unit.digest != _fingerprint(unit):raise HIRError('HIR integrity mismatch (not proof authority)')
    return unit


def _validate_telescope(binders: tuple[HIRBinder,...],expected: tuple[HIRBinder,...]) -> k.Context:
    if binders != expected:raise HIRError('telescope identity/type mismatch')
    ctx:k.Context=()
    for i,b in enumerate(binders):
        m._identifier(b.name)
        if b.typ is None:raise HIRError('missing binder type')
        if b.name in [old.name for old in binders[:i]]:raise HIRError('duplicate binder')
        ctx=k.extend(ctx,b.typ)
    return ctx


def _validate_node(node: HIRNode,registry: g.ModuleRegistry) -> None:
    if node.kind not in ('signature','body','application','scope'):
        raise HIRError('unknown typed-HIR request')
    if node.line<1 or node.column<1 or node.end_column<=node.column:
        raise HIRError('invalid source span')
    if node.scope_revision and (len(node.scope_revision)!=64 or any(x not in '0123456789abcdef' for x in node.scope_revision)):
        raise HIRError('invalid revision')
    ctx=_validate_telescope(node.binders,_owner_binders(node.owner,registry))
    if node.kind in ('signature','body'):
        if not node.owner or not node.origin or node.term is None or node.typ is None:
            raise HIRError('incomplete declaration request')
        if node.arguments or node.source_context or node.target_context or node.frozen is not None:
            raise HIRError('unexpected declaration fields')
        interface=registry.fetch(node.owner)
        matches=[e for e in interface.exports if e.kind=='name' and e.identity==node.origin]
        if len(matches)!=1:raise HIRError('not an authentic registered declaration')
        entry=matches[0]
        k.level_of(ctx,entry.typ)
        if entry.body is not None:k.check(ctx,entry.body,entry.typ)
        if node.kind=='signature':
            if node.typ != entry.typ:raise HIRError('declared type differs from registered type')
            k.level_of(ctx,node.term)
            if not k.convertible(node.term,entry.typ,len(ctx)):
                raise HIRError('declaration type not convertible')
        else:
            if entry.body is None:raise HIRError('body missing from frozen signature')
            if node.typ != entry.body:raise HIRError('frozen body differs from registered body')
            k.check(ctx,node.term,entry.typ)
            if not k.convertible(node.term,entry.body,len(ctx)):
                raise HIRError('body not definitionally equal to registered implementation')
        return
    if node.term is not None or node.typ is not None or node.frozen is not None:
        raise HIRError('scope and application requests cannot carry theorem terms')
    if node.kind=='scope':
        if not node.origin or node.arguments or node.source_context or node.target_context:
            raise HIRError('invalid scope transaction')
        return
    # The context morphism must be checked from all fibres, irrespective of
    # the frontend's claim that it already checked those arguments.
    if not node.origin:raise HIRError('missing module application target')
    sigma=d.ContextMorphism(node.source_context,node.target_context,node.arguments)
    family=d.family_from_registered(registry.fetch(node.origin))
    if sigma.source != family.telescope.context:
        raise HIRError('module application telescope boundary mismatch')
    # Recompute every instantiated declaration, with its dependent type.
    for member in family.exports:
        ty=sigma.apply(member.typ)
        k.level_of(sigma.target,ty)
        if member.body is not None:
            body,typ=sigma.transport(member.body,member.typ)
            if typ!=ty:k.check(sigma.target,body,ty)


def replay(candidate: HIRUnit, source: str, graph: g.ScopeGraph) -> ReferenceReview:
    """Fail-closed review. No candidate authority; all outputs are observations.

    The source parser is replayed for scoping, while typing is rechecked by
    explicit calls to the reference calculus against frozen declarations.
    This is NOT an independently developed or certified native kernel.
    """
    if not isinstance(candidate,HIRUnit) or candidate.schema!=VERSION:
        raise HIRError('unsupported or absent HIR schema')
    if candidate.registry_sha256!=graph.registry.fingerprint or candidate.base_revision!=graph.revision:
        raise HIRError('stale scope or signature')
    if len(candidate.nodes)>MAX_NODES or candidate.digest!=_fingerprint(candidate):
        raise HIRError('untrusted HIR integrity mismatch')
    observed=s.elaborate(source,graph)
    if candidate.source_sha256!=observed.source_digest or candidate.result_revision!=observed.graph.revision:
        raise HIRError('source or result revision differs')
    if len(candidate.nodes)!=len(observed.requests):raise HIRError('request count mismatch')
    expected=tuple(_request_to_hir(r,graph.registry) for r in observed.requests)
    if candidate.nodes != expected:raise HIRError('HIR/source correspondence rejected')
    # The type checker runs *after* all source comparison, and success only
    # materializes once every node has been independently reviewed.
    for node in candidate.nodes:
        try:_validate_node(node,graph.registry)
        except (m.ModuleError,d.DependentError,k.KernelError,RecursionError,TypeError,ValueError) as exc:
            raise HIRError(f'kernel reference rejected {node.kind}: {exc}') from exc
    return ReferenceReview(observed.source_digest,graph.registry.fingerprint,
                           observed.graph.revision,len(candidate.nodes),
                           sum(x.kind in ('signature','body') for x in candidate.nodes),
                           sum(x.kind=='application' for x in candidate.nodes))


def review_wire(wire: str | bytes,source: str,graph:g.ScopeGraph) -> ReferenceReview:
    return replay(from_json(wire),source,graph)


def check_substitution_square(term:k.Expr,typ:k.Expr,
                              first:d.ContextMorphism,second:d.ContextMorphism) -> tuple[k.Expr,k.Expr]:
    """Check a dependent substitution fusion square under a real type judgment.

    This may include J's two-binder motive; never infer that equality of
    untyped syntax alone entails type-preservation.
    """
    if first.target!=second.source:raise HIRError('noncomposable morphisms')
    k.check(first.source,term,typ)
    a,at=first.transport(term,typ)
    b,bt=second.transport(a,at)
    fused=first.compose(second)
    c,ct=fused.transport(term,typ)
    if not k.convertible(b,c,len(second.target)) or not k.convertible(bt,ct,len(second.target)):
        raise HIRError('dependent substitution fusion failed')
    return b,bt
