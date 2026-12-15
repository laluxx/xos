"""Cycle 57 — checked nested-module applications and substitution fusion.

Executable reference, *not* Monad's native kernel or a source parser. The
trusted input is the frozen ModuleRegistry and the Cycle 56 checked context
maps. Decoding is REPLAY, not deserialization of proof authority. All module
fibres are rechecked on construction. Contexts are oldest-first; indices are
newest-first. The relation is a small, explicit fragment of Agda 2.10.
"""
from __future__ import annotations
from dataclasses import dataclass
from hashlib import sha256
import json, re
import scoped_kernel_reference as k
import cycle53_agda_modules_reference as m
import cycle54_agda_scope_graph_reference as g
import cycle56_agda_dependent_modules_reference as d

SCHEMA = 'monad.agda.checked-nested-module'
VERSION = 1
MAX_BYTES = 131072
MAX_DEPTH = 96
EXPR = {t.__name__:t for t in (k.Var,k.Sort,k.Pi,k.Lam,k.App,k.Sigma,k.Pair,
                               k.Fst,k.Snd,k.Unit,k.Star,k.Id,k.Refl,k.J,k.Let,k.Ann)}

def _eq(ctx, left, right, label):
    try:
        if not k.convertible(left,right,len(ctx)):
            raise m.ModuleError(f'{label}: not definitionally equal')
    except (k.KernelError,RecursionError) as exc:
        raise m.ModuleError(f'{label}: conversion failed closed') from exc

def _identical_declarations(left, right, sigma, label):
    if len(left.members)!=len(right.members):raise m.ModuleError(label+': arity changed')
    for a,b in zip(left.members,right.members):
        if (a.name,a.origin)!=(b.name,b.origin):
            raise m.ModuleError(label+': origin changed')
        _eq(right.substitution.target,sigma.apply(a.typ),b.typ,label+': type')
        if (a.body is None)!=(b.body is None):raise m.ModuleError(label+': body erased')
        if a.body is not None:_eq(right.substitution.target,sigma.apply(a.body),b.body,label+': term')

@dataclass(frozen=True)
class NestedFamily:
    """Child telescope starts with precisely the outer telescope.

    Syntactic nesting is represented by the *registered qualified path*;
    this fragment does not claim to elaborate nested Agda source blocks.
    """
    outer:d.ModuleFamily
    inner:d.ModuleFamily
    def confirm(self,registry:g.ModuleRegistry):
        if d.family_from_registered(registry.fetch(self.outer.path))!=self.outer or \
           d.family_from_registered(registry.fetch(self.inner.path))!=self.inner:
            raise m.ModuleError('nested family differs from frozen signatures')
        a,b=self.outer,self.inner
        if b.path.rsplit('.',1)[0]!=a.path:
            raise m.ModuleError('child not registered directly beneath parent namespace')
        n=len(a.telescope.parameters)
        if a.telescope.base!=b.telescope.base or len(b.telescope.parameters)<n or \
           b.telescope.parameters[:n]!=a.telescope.parameters:
            raise m.ModuleError('child does not extend complete dependent outer telescope')
        return self
    @property
    def capture_count(self):return len(self.outer.telescope.parameters)

@dataclass(frozen=True)
class NestedApplication:
    family:NestedFamily
    outer:d.ModuleApplication
    inner:d.ModuleApplication
    extra:tuple[k.Expr,...]
    def __post_init__(self):
        if self.outer.substitution.target!=self.inner.substitution.target:
            raise m.ModuleError('nested applications have different lexical contexts')
        if self.inner.arguments!=self.outer.arguments+self.extra:
            raise m.ModuleError('nested application lost captured substitution')
    @property
    def ambient(self):return self.outer.substitution.target
    @property
    def resolved(self):return m.ResolvedModule(self.inner.family.path, tuple(m.Binding(
            e.name,'name',e.origin,self.inner.arguments,e.typ) for e in self.inner.members),
            self.inner.arguments)
    def hir_inputs(self):
        return tuple({'tag':'DependentNestedMemberObservation',
                      'origin_module':self.outer.family.path,
                      'nested_origin_module':self.inner.family.path,
                      'captured_arity':self.family.capture_count,
                      'name':x.name,'origin':x.origin,'type':g._canon(x.typ),
                      'body':g._canon(x.body),'ambient':g._canon(self.ambient),
                      'admission':'independent-kernel-required',
                      'stage':'cycle57-reference-only'} for x in self.inner.members)


def apply_nested(family:NestedFamily, registry:g.ModuleRegistry, ambient:k.Context,
                 outer_arguments:tuple[k.Expr,...],inner_arguments:tuple[k.Expr,...]):
    family.confirm(registry)
    outer=d.apply_module(family.outer,ambient,outer_arguments)
    inner=d.apply_module(family.inner,ambient,outer_arguments+inner_arguments)
    return NestedApplication(family,outer,inner,tuple(inner_arguments))


def check_nested(app:NestedApplication,registry:g.ModuleRegistry):
    if not isinstance(app,NestedApplication):raise m.ModuleError('not a nested application')
    expected=apply_nested(app.family,registry,app.ambient,app.outer.arguments,app.extra)
    if app!=expected:raise m.ModuleError('forged nested application or changed registry')
    return expected


def reindex_nested(app:NestedApplication,sub:d.ContextMorphism,registry:g.ModuleRegistry):
    check_nested(app,registry)
    if sub.source!=app.ambient:raise m.ModuleError('nested reindexing context mismatch')
    result=apply_nested(app.family,registry,sub.target,
        tuple(sub.apply(x) for x in app.outer.arguments),
        tuple(sub.apply(x) for x in app.extra))
    _identical_declarations(app.outer,result.outer,sub,'outer naturality')
    _identical_declarations(app.inner,result.inner,sub,'inner naturality')
    return result


def fusion_square(app:NestedApplication,first:d.ContextMorphism,second:d.ContextMorphism,registry:g.ModuleRegistry):
    """Computational naturality, checked independently on the entire square."""
    if first.target!=second.source:raise m.ModuleError('fusion map endpoints disagree')
    lhs=reindex_nested(reindex_nested(app,first,registry),second,registry)
    rhs=reindex_nested(app,first.compose(second),registry)
    _identical_declarations(lhs.outer,rhs.outer,d.ContextMorphism.identity(rhs.ambient),'fusion outer')
    _identical_declarations(lhs.inner,rhs.inner,d.ContextMorphism.identity(rhs.ambient),'fusion inner')
    return lhs,rhs

@dataclass(frozen=True)
class PartialNested:
    family:NestedFamily
    outer:d.ModuleApplication
    inner_prefix:tuple[k.Expr,...]
    residual:tuple[tuple[str,k.Expr],...]


def _residual(family:d.ModuleFamily,ambient:k.Context,prefix:tuple[k.Expr,...]):
    """Reindex a *dependent telescope* over the checked prefix.

    Unlike shifting a flat list, every residual binder changes the target
    context and must extend the checked source context morphism.
    """
    parameters=family.telescope.parameters
    if len(prefix)>len(parameters):raise m.ModuleError('overapplied child telescope')
    accepted=tuple(prefix)
    full=family.telescope.base+tuple(p.typ for p in parameters[:len(accepted)])
    d.ContextMorphism(full,ambient,accepted) # checks the provided prefix
    extended=ambient
    remaining=[]
    for j,param in enumerate(parameters[len(accepted):]):
        n=len(accepted)
        source=family.telescope.base+tuple(p.typ for p in parameters[:n+j])
        # Older captured parameters are lifted past all newly residual binders;
        # later residual binders are the newest variables in that extension.
        images=tuple(k.shift(t,j) for t in accepted)+tuple(k.Var(j-i-1) for i in range(j))
        sigma=d.ContextMorphism(source,extended,images)
        typ=sigma.apply(param.typ)
        extended=k.extend(extended,typ)
        remaining.append((param.name,typ))
    return tuple(remaining)


def partial_nested(family,registry,ambient,outer_arguments,inner_prefix=()):
    family.confirm(registry)
    outer=d.apply_module(family.outer,ambient,outer_arguments)
    prefix=outer_arguments+inner_prefix
    if len(prefix)>len(family.inner.telescope.parameters):raise m.ModuleError('overapplied child telescope')
    residual=_residual(family.inner,ambient,prefix)
    return PartialNested(family,outer,tuple(inner_prefix),residual)


def finish_partial(partial,registry,arguments):
    expected=partial_nested(partial.family,registry,partial.outer.substitution.target,
                            partial.outer.arguments,partial.inner_prefix)
    if expected!=partial:raise m.ModuleError('stale or forged partial application')
    if len(arguments)!=len(partial.residual):raise m.ModuleError('residual argument arity')
    return apply_nested(partial.family,registry,partial.outer.substitution.target,
                        partial.outer.arguments,partial.inner_prefix+tuple(arguments))


def reindex_partial(partial,sub,registry):
    expected=partial_nested(partial.family,registry,partial.outer.substitution.target,
                            partial.outer.arguments,partial.inner_prefix)
    if partial!=expected or sub.source!=partial.outer.substitution.target:
        raise m.ModuleError('invalid partial reindex')
    return partial_nested(partial.family,registry,sub.target,
        tuple(sub.apply(x) for x in partial.outer.arguments),
        tuple(sub.apply(x) for x in partial.inner_prefix))

@dataclass(frozen=True)
class PublicNestedView:
    application:NestedApplication
    path:str
    spec:m.Modifiers
    signature:str
    members:tuple[m.Binding,...]


def public_nested(app,registry,path,spec=m.Modifiers()):
    check_nested(app,registry)
    m._identifier(path,qualified=True)
    if not spec.public:raise m.ModuleError('nested re-export requires public modifier')
    members=m.select(app.resolved,spec)
    return PublicNestedView(app,path,spec,registry.fingerprint,members)


def check_public(view,registry):
    expected=public_nested(view.application,registry,view.path,view.spec)
    if view!=expected:raise m.ModuleError('forged or stale nested public view')
    return expected


def reindex_public(view,sub,registry):
    check_public(view,registry)
    moved=reindex_nested(view.application,sub,registry)
    result=public_nested(moved,registry,view.path,view.spec)
    if len(result.members)!=len(view.members):raise m.ModuleError('reindex changed selected members')
    for a,b in zip(view.members,result.members):
        if (a.visible,a.kind,a.identity)!=(b.visible,b.kind,b.identity):
            raise m.ModuleError('reindexed public view changed provenance')
        if a.kind!='name':raise m.ModuleError('nested public module needs recursive native elaboration')
        _eq(result.application.ambient,sub.apply(a.typ),b.typ,'public naturality')
    return result


def import_nested(graph,app,alias):
    check_nested(app,graph.registry)
    if graph.context()!=app.ambient:raise m.ModuleError('nested application escapes scope')
    return graph.import_resolved(app.resolved,alias)


def import_public(graph,view,alias):
    check_public(view,graph.registry)
    if graph.context()!=view.application.ambient:raise m.ModuleError('public nested view escapes scope')
    return graph.import_resolved(m.ResolvedModule(view.path,view.members,
                                                   view.application.inner.arguments),alias)

# --- A canonical, closed schema: a replay request, not an evidence object ---

def _parse_pairs(pairs):
    out={}
    for k0,v in pairs:
        if k0 in out:raise m.ModuleError('duplicate JSON key')
        out[k0]=v
    return out

def _expression_to_data(e):
    if type(e).__name__ not in EXPR:raise m.ModuleError('unknown AST node')
    from dataclasses import fields
    return [type(e).__name__,*[_expression_to_data(getattr(e,f.name)) if isinstance(getattr(e,f.name),tuple(EXPR.values())) else getattr(e,f.name) for f in fields(e)]]

def _expression_from_data(obj,depth=0):
    if depth>MAX_DEPTH:raise m.ModuleError('expression nesting limit')
    if not isinstance(obj,list) or not obj or type(obj[0]) is not str or obj[0] not in EXPR:
        raise m.ModuleError('invalid term encoding')
    from dataclasses import fields
    cls=EXPR[obj[0]]; fs=fields(cls)
    if len(obj)!=len(fs)+1:raise m.ModuleError('wrong term constructor arity')
    values=[]
    for f,v in zip(fs,obj[1:]):
        if cls in (k.Var,k.Sort):
            if type(v) is not int or v<0 or v>100000:raise m.ModuleError('bad AST integer')
            values.append(v)
        else:values.append(_expression_from_data(v,depth+1))
    return cls(*values)

def _canon_bytes(obj):
    return json.dumps(obj,ensure_ascii=False,sort_keys=True,separators=(',',':'),allow_nan=False).encode('utf-8')

def encode_nested(app,registry):
    check_nested(app,registry)
    body={'schema':SCHEMA,'version':VERSION,'registry':registry.fingerprint,
          'outer':app.family.outer.path,'inner':app.family.inner.path,
          'context':[_expression_to_data(x) for x in app.ambient],
          'outer_arguments':[_expression_to_data(x) for x in app.outer.arguments],
          'inner_arguments':[_expression_to_data(x) for x in app.extra]}
    payload={**body,'digest':sha256(_canon_bytes(body)).hexdigest()}
    raw=_canon_bytes(payload)
    if len(raw)>MAX_BYTES:raise m.ModuleError('application representation too large')
    return raw

def replay_nested(raw,registry,families):
    if type(raw) is not bytes or len(raw)>MAX_BYTES:raise m.ModuleError('oversized or nonbyte replay')
    try:
        payload=json.loads(raw.decode('utf-8'),object_pairs_hook=_parse_pairs,
                           parse_constant=lambda x: (_ for _ in ()).throw(m.ModuleError('nonfinite JSON')))
    except (ValueError,UnicodeError,RecursionError) as exc:
        raise m.ModuleError('invalid replay JSON') from exc
    if type(payload) is not dict or set(payload)!={'schema','version','registry','outer','inner',
            'context','outer_arguments','inner_arguments','digest'}:
        raise m.ModuleError('unsupported application envelope')
    if payload['schema']!=SCHEMA or type(payload['version']) is not int or payload['version']!=VERSION:
        raise m.ModuleError('unsupported schema or version')
    stamp=payload['digest']
    if type(stamp) is not str or re.fullmatch('[0-9a-f]{64}',stamp) is None:
        raise m.ModuleError('bad envelope hash')
    if payload['registry']!=registry.fingerprint:raise m.ModuleError('stale frozen signature')
    body={k:v for k,v in payload.items() if k!='digest'}
    if stamp!=sha256(_canon_bytes(body)).hexdigest() or raw!=_canon_bytes(payload):
        raise m.ModuleError('noncanonical or modified replay envelope')
    families=tuple(families)
    indexed={f.path:f for f in families}
    if len(indexed)!=len(families) or any(f!=d.family_from_registered(registry.fetch(f.path))
                for f in families):raise m.ModuleError('invalid frozen family table')
    o=payload['outer'];i=payload['inner']
    if type(o) is not str or type(i) is not str or o not in indexed or i not in indexed:
        raise m.ModuleError('unknown module in replay')
    def entries(name):
        x=payload[name]
        if type(x) is not list or len(x)>128:raise m.ModuleError('invalid context or argument count')
        return tuple(_expression_from_data(t) for t in x)
    family=NestedFamily(indexed[o],indexed[i])
    return apply_nested(family,registry,entries('context'),entries('outer_arguments'),entries('inner_arguments'))
