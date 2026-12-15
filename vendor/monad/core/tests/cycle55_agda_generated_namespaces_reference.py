"""Cycle 55 executable scope reference: generated Agda namespaces.

References *already checked* ModuleInterface declarations; does not synthesize
record eliminators, positivity certificates or trusted kernel evidence.
Agda data/record declarations create a same-named object + module.
An anonymous record constructor is a qualified pseudo-name, NEVER an ordinary
module member (Agda 2.10 Record Types). Surface/module application cannot copy it.
"""
from __future__ import annotations
from dataclasses import dataclass, replace
from typing import Literal
import cycle53_agda_modules_reference as m
import cycle54_agda_scope_graph_reference as g
import scoped_kernel_reference as k

@dataclass(frozen=True)
class Generated:
    owner: str
    label: str
    category: Literal['data', 'record']
    object_identity: str
    module_identity: str
    anonymous_constructor: str | None = None
    abstract: bool = False

    def __post_init__(self):
        for x in (self.owner, self.object_identity, self.module_identity):
            m._identifier(x, qualified=True)
        m._identifier(self.label)
        if self.category not in ('data','record'):
            raise m.ModuleError('generated kind must be data or record')
        if self.anonymous_constructor is not None:
            m._identifier(self.anonymous_constructor, qualified=True)
        if self.category == 'data' and self.anonymous_constructor is not None:
            raise m.ModuleError('datatypes cannot have record pseudo-constructors')
        if self.object_identity == self.module_identity:
            raise m.ModuleError('object and module origins must be distinct')

@dataclass(frozen=True)
class GeneratedRegistry:
    signature: g.ModuleRegistry
    generated: tuple[Generated, ...] = ()

    def __post_init__(self):
        seen = set()
        for spec in self.generated:
            key = (spec.owner,spec.label)
            if key in seen:
                raise m.ModuleError('duplicate generated declaration')
            seen.add(key)
            owner = self.signature.fetch(spec.owner)
            if owner.parameters:
                raise m.ModuleError('parameterized generated namespaces need native telescope elaboration')
            paired = [e for e in owner.exports if e.name == spec.label]
            obj = [e for e in paired if e.kind == 'name']
            mod = [e for e in paired if e.kind == 'module']
            if len(obj) != 1 or len(mod) != 1 or not obj[0].public or not mod[0].public:
                raise m.ModuleError('missing public object/module pair')
            if (obj[0].identity,mod[0].identity) != (spec.object_identity,spec.module_identity):
                raise m.ModuleError('generated identity mismatch')
            if mod[0].child is None or mod[0].child.parameters:
                raise m.ModuleError('generated namespace requires resolved module interface')
            if spec.category == 'data':
                # Datatype constructors appear both unqualified at definition
                # site and qualified under generated datatype module.
                for ctor in mod[0].child.exports:
                    matches = [e for e in owner.exports if e.kind == 'name' and e.public
                               and (e.name,e.identity,e.typ) == (ctor.name,ctor.identity,ctor.typ)]
                    if ctor.kind != 'name' or len(matches) != 1:
                        raise m.ModuleError('data constructor presentation differs from declaration')
            if spec.anonymous_constructor is not None:
                entries = [e for e in owner.exports if e.identity == spec.anonymous_constructor]
                if len(entries)!=1 or entries[0].kind != 'name' or entries[0].public:
                    raise m.ModuleError('anonymous constructor must be private checked entry')
                if any(e.name == 'constructor' for e in mod[0].child.exports):
                    raise m.ModuleError('pseudo-constructor is not a normal module member')

    @property
    def fingerprint(self):
        return g.digest((self.signature.fingerprint,self.generated))

    def owner_specs(self, path):
        return tuple(s for s in self.generated if s.owner == path)

    def validate_view(self, view: 'PublishedView') -> None:
        """Reject unknown/altered declarations and forged pseudo-name metadata.

        A view is a source-scope observation, not a signed kernel artifact;
        the compiler must *still* establish its actual publication derivation.
        """
        known=[]
        def collect(module):
            for entry in module.members:
                known.append(entry)
                if entry.child is not None:
                    collect(entry.child)
        for interface in self.signature.modules:
            if interface.parameters:
                continue  # native checked instantiation required
            collect(m.instantiate(interface))
        def validate_entries(module):
            for entry in module.members:
                if not any(entry.same_object(candidate) for candidate in known):
                    raise m.ModuleError('published view contains unknown or altered declaration')
                if entry.child is not None:
                    validate_entries(entry.child)
        validate_entries(view.module)
        for suffix, spec in view.specials:
            if spec not in self.generated:
                raise m.ModuleError('foreign generated pseudo-constructor')
            if spec.abstract or spec.anonymous_constructor is None:
                raise m.ModuleError('inaccessible pseudo-constructor')
            if '.' in suffix or not any(e.kind=='module' and e.visible==suffix and
                    e.identity==spec.module_identity for e in view.module.members):
                raise m.ModuleError('pseudo-name lacks a public module presentation')

    def constructor(self, spec):
        entries = [e for e in self.signature.fetch(spec.owner).exports
                   if e.identity == spec.anonymous_constructor]
        if len(entries)!=1:
            raise m.ModuleError('invalid private constructor origin')
        return entries[0]

@dataclass(frozen=True)
class SpecialPath:
    path: str
    spec: Generated
    frame_id: int

    def __post_init__(self):
        m._identifier(self.path,qualified=True)

@dataclass(frozen=True)
class SpecialRef:
    spelling: str
    identity: str
    typ: k.Expr
    signature: str
    revision: str
    scope_frame: int
    route: tuple[str, ...]

@dataclass(frozen=True)
class PublishedView:
    module: m.ResolvedModule
    signature: str
    specials: tuple[tuple[str,Generated], ...] = ()

@dataclass(frozen=True)
class Surface:
    """Immutable, scope-indexed presentation with qualified pseudo-name origins.

    The only authority is the validated signature, not a client-supplied name.
    An ordinary module alias intentionally does NOT replicate pseudo-names.
    """
    generated: GeneratedRegistry
    graph: g.ScopeGraph
    specials: tuple[SpecialPath, ...] = ()
    public_specials: tuple[SpecialPath, ...] = ()

    @staticmethod
    def empty(registry):
        return Surface(registry,g.ScopeGraph(registry.signature))

    def _add(self, new, public=False):
        dedup = lambda items: tuple(dict.fromkeys(items))
        return replace(self, specials=dedup(self.specials+new),
                       public_specials=dedup(self.public_specials+new) if public else self.public_specials)

    def import_checked(self,path,alias=None):
        graph = self.graph.import_checked(path,alias=alias)
        prefix = alias or path
        aliases = tuple(SpecialPath(prefix+'.'+s.label,s,self.graph.current)
                        for s in self.generated.owner_specs(path)
                        if s.anonymous_constructor is not None)
        return replace(self,graph=graph)._add(aliases)

    def import_view(self,view:PublishedView,alias:str):
        if view.signature != self.generated.fingerprint:
            raise m.ModuleError('published interface signature mismatch')
        m._identifier(alias)
        self.generated.validate_view(view)
        graph = self.graph.import_resolved(view.module,alias)
        aliases = tuple(SpecialPath(alias+'.'+name,s,self.graph.current)
                        for name,s in view.specials)
        return replace(self,graph=graph)._add(aliases)

    def open(self,path,spec=m.Modifiers()):
        graph = self.graph.open(path,spec)
        selected = m.select(self.graph._module(path),spec)
        # A generated R entered as an unchanged module R can retain its special
        # R.constructor route. Renamed/copied modules cannot invent new ones.
        aliases=[]
        lineage = {x.frame_id for x in self.graph.lineage()}
        for p in self.specials:
            if p.frame_id not in lineage or not p.path.startswith(path+'.'):
                continue
            relative = p.path[len(path)+1:]
            if '.' in relative:
                continue  # recurse in Cycle 56 with telescope-aware paths
            if any(e.kind=='module' and e.visible==relative and
                   e.identity==p.spec.module_identity for e in selected):
                aliases.append(SpecialPath(relative,p.spec,self.graph.current))
        return replace(self,graph=graph)._add(tuple(aliases),public=spec.public)

    def alias(self,source,name):
        return replace(self,graph=self.graph.alias(source,name))

    def enter(self,role,name):
        return replace(self,graph=self.graph.enter(role,name))

    def leave(self):
        return replace(self,graph=self.graph.leave())

    def ordinary(self,name,kind='name'):
        return self.graph.resolve(name,kind)

    def resolve(self,name,kind='name'):
        m._identifier(name,qualified=True)
        if kind != 'name' or not name.endswith('.constructor'):
            return self.ordinary(name,kind)
        prefix=name[:-len('.constructor')]
        active={f.frame_id for f in self.graph.lineage()}
        candidates=[p for p in self.specials if p.path==prefix and p.frame_id in active]
        if not candidates:
            return g.Missing(name,kind)
        resolved=self.graph.resolve(prefix,'module')
        if isinstance(resolved,g.Ambiguous):
            return g.Ambiguous(name,kind,resolved.identities,self.graph.current)
        if not isinstance(resolved,g.GlobalRef):
            return g.Missing(name,kind)
        matched=[p for p in candidates if p.spec.module_identity==resolved.identity]
        origins={p.spec.anonymous_constructor for p in matched}
        if len(origins)>1:
            return g.Ambiguous(name,kind,tuple(sorted(origins)),self.graph.current)
        if not matched or matched[-1].spec.abstract:
            return g.Missing(name,kind)
        chosen=matched[-1].spec
        entry=self.generated.constructor(chosen)
        return SpecialRef(name,entry.identity,entry.typ,self.generated.fingerprint,
                          self.graph.revision,self.graph.current,
                          ('generated-record-constructor',chosen.owner,chosen.label))

    def require(self,name,kind='name'):
        ref=self.resolve(name,kind)
        if isinstance(ref,(g.Missing,g.Ambiguous)):
            raise m.ModuleError(f'{type(ref).__name__.lower()} name: {name}')
        return ref

    def published(self,path):
        view=self.graph.publish(path)
        live={f.frame_id for f in self.graph.lineage()}
        # A public pseudo-name is exportable only along a public module name.
        specials=tuple((p.path,p.spec) for p in self.public_specials
                       if p.frame_id in live and not p.spec.abstract and '.' not in p.path and
                       any(e.kind=='module' and e.visible==p.path and
                           e.identity==p.spec.module_identity for e in view.members))
        return PublishedView(view,self.generated.fingerprint,specials)

    def replay(self,ref):
        if isinstance(ref,SpecialRef):
            if (ref.revision!=self.graph.revision or
                ref.scope_frame!=self.graph.current or
                ref.signature!=self.generated.fingerprint or
                self.require(ref.spelling)!=ref):
                raise m.ModuleError('stale pseudo-constructor observation')
            return True
        return self.graph.revalidate(ref)


def describe_hir_input(ref):
    """An HIR input observation. No theorem/kernel authority is manufactured."""
    if not isinstance(ref,SpecialRef):
        return g.reference_hir(ref)
    return {'tag':'GeneratedConstructorObservation','origin':ref.identity,
            'type':g._canon(ref.typ),'route':list(ref.route),
            'signature':ref.signature,'revision':ref.revision,
            'scope_frame':ref.scope_frame,'admission':'independent-kernel-required'}

@dataclass(frozen=True)
class GeneratedHeader:
    """Source observation: never a declaration typing/evidence certificate."""
    kind: Literal['data', 'record']
    label: str
    line: int
    indentation: int


def read_closed_headers(source: str) -> tuple[GeneratedHeader, ...]:
    """Bounded source-header bridge for the existing Agda structural reader.

    Only non-parametric `data/record X : Set where` headers are accepted here.
    Dependent headers and full block interpretation require the production
    Agda parser and Cycle 56 telescope elaboration, not a regex pretending
    to be Agda. Unknown syntax fails closed instead of minting signature IDs.
    """
    result=[]
    for position,line in enumerate(source.splitlines(),1):
        body=line.strip()
        if not body or body.startswith('--'):
            continue
        tokens=body.split()
        if not tokens or tokens[0] not in ('data','record'):
            continue
        if len(tokens)!=5 or tokens[2:] != [':','Set','where']:
            raise m.ModuleError(f'unsupported generated declaration header at line {position}')
        name=tokens[1]
        m._identifier(name)
        result.append(GeneratedHeader(tokens[0],name,position,len(line)-len(line.lstrip())))
    if len({x.label for x in result})!=len(result):
        raise m.ModuleError('duplicate generated declaration headers')
    return tuple(result)


def check_source_headers(source:str, owner:str, registry:GeneratedRegistry) -> tuple[Generated, ...]:
    """Cross-check pre-resolved identities: never elaborate a type from text."""
    registry.signature.fetch(owner)
    known={(s.label,s.category):s for s in registry.owner_specs(owner)}
    result=[]
    for header in read_closed_headers(source):
        declaration=known.get((header.label,header.kind))
        if declaration is None:
            raise m.ModuleError(f'generated source not present in checked signature: {header.label}')
        result.append(declaration)
    return tuple(result)
