"""Cycle 56 — dependent module/reindexing REFERENCE, never kernel authority.

Contexts are oldest first; de Bruijn indices are newest first.  A checked
context morphism σ : Δ → Γ represents, in Γ, an expression for EVERY binding
of Δ, typechecked in sequence.  It induces a capture-avoiding action t[σ].

The existing scoped_kernel_reference supplies the small λΠΣ𝒰Id calculus.
Its decisions and the ScopeGraph's global origins are observations, not proof
certificates.  No native record elimination, typeclass search or IO here.
"""
from __future__ import annotations
from dataclasses import dataclass, replace
import re
from typing import Literal

import scoped_kernel_reference as k
import cycle53_agda_modules_reference as m
import cycle54_agda_scope_graph_reference as g


class DependentError(m.ModuleError):
    """A rejected dependent construction; never evidence of its negation."""


def _guard(action, reason):
    try:
        return action()
    except (k.KernelError, RecursionError, ValueError) as exc:
        raise DependentError(reason) from exc


@dataclass(frozen=True)
class Parameter:
    name: str
    typ: k.Expr                # Γ, earlier parameters ⊢ typ : 𝒰ᵢ
    hiding: Literal['explicit', 'implicit', 'instance'] = 'explicit'

    def __post_init__(self):
        m._identifier(self.name)
        if self.hiding not in ('explicit', 'implicit', 'instance'):
            raise DependentError('unknown parameter visibility')


@dataclass(frozen=True)
class Telescope:
    base: k.Context
    parameters: tuple[Parameter, ...]

    def __post_init__(self):
        _guard(lambda: k.validate_context(self.base), 'malformed ambient context')
        context = self.base
        seen = set()
        for param in self.parameters:
            if param.name in seen:
                raise DependentError('duplicate telescope binder')
            seen.add(param.name)
            context = _guard(lambda: k.extend(context, param.typ),
                             'ill-formed dependent parameter telescope')

    @property
    def context(self) -> k.Context:
        ctx = self.base
        for p in self.parameters:
            ctx += (p.typ,)
        return ctx


@dataclass(frozen=True)
class ContextMorphism:
    """A full context substitution σ: source → target, oldest-first terms.

    This is a *checked reference object*; no public boolean/certificate
    constructor can grant production kernel authority.
    """
    source: k.Context
    target: k.Context
    terms: tuple[k.Expr, ...]

    def __post_init__(self):
        if len(self.terms) != len(self.source):
            raise DependentError('substitution arity mismatch')
        _guard(lambda: k.validate_context(self.source), 'invalid source context')
        _guard(lambda: k.validate_context(self.target), 'invalid target context')
        for index, (typ, arg) in enumerate(zip(self.source, self.terms)):
            expected = k.instantiate(typ, tuple(reversed(self.terms[:index])))
            _guard(lambda arg=arg, expected=expected: k.check(self.target, arg, expected),
                   f'context substitution fibre {index} rejected')

    @staticmethod
    def identity(ctx: k.Context) -> 'ContextMorphism':
        n = len(ctx)
        return ContextMorphism(ctx, ctx, tuple(k.Var(n - i - 1) for i in range(n)))

    def apply(self, expr: k.Expr) -> k.Expr:
        _guard(lambda: k.require_scoped(expr, len(self.source)),
               'reindexing ill-scoped term')
        result = _guard(lambda: k.instantiate(expr, tuple(reversed(self.terms))),
                        'dependent substitution failed')
        _guard(lambda: k.require_scoped(result, len(self.target)),
               'reindexing changed bound scope')
        return result

    def compose(self, after: 'ContextMorphism') -> 'ContextMorphism':
        """σ: Δ→Γ, τ: Γ→Θ  |  σ.compose(τ): Δ→Θ."""
        if self.target != after.source:
            raise DependentError('context-morphism boundary mismatch')
        return ContextMorphism(self.source, after.target,
                               tuple(after.apply(t) for t in self.terms))

    def transport(self, term: k.Expr, typ: k.Expr) -> tuple[k.Expr, k.Expr]:
        _guard(lambda: k.check(self.source, term, typ), 'source typing rejected')
        moved = self.apply(term)
        moved_type = self.apply(typ)
        _guard(lambda: k.check(self.target, moved, moved_type),
               'type not preserved by substitution')
        return moved, moved_type


@dataclass(frozen=True)
class TypedEntry:
    name: str
    origin: str
    typ: k.Expr
    body: k.Expr | None = None

    def __post_init__(self):
        m._identifier(self.name)
        m._identifier(self.origin, qualified=True)


@dataclass(frozen=True)
class ModuleFamily:
    path: str
    telescope: Telescope
    exports: tuple[TypedEntry, ...]

    def __post_init__(self):
        m._identifier(self.path, qualified=True)
        names = set()
        origins = set()
        for entry in self.exports:
            if entry.name in names or entry.origin in origins:
                raise DependentError('duplicate module export or origin')
            names.add(entry.name)
            origins.add(entry.origin)
            _guard(lambda: k.level_of(self.telescope.context, entry.typ),
                   f'ill-formed exported type: {entry.name}')
            if entry.body is not None:
                _guard(lambda: k.check(self.telescope.context, entry.body, entry.typ),
                       f'ill-typed exported body: {entry.name}')


@dataclass(frozen=True)
class AppliedEntry:
    name: str
    origin: str
    typ: k.Expr
    # This is a typechecked *observation*, not a theorem/certificate.
    body: k.Expr | None


@dataclass(frozen=True)
class ModuleApplication:
    family: ModuleFamily
    substitution: ContextMorphism
    members: tuple[AppliedEntry, ...]
    fingerprint: str  # source/type/substitution digest, reference integrity only

    @property
    def arguments(self) -> tuple[k.Expr, ...]:
        count = len(self.family.telescope.parameters)
        return self.substitution.terms[-count:] if count else ()

    def lookup(self, name: str) -> AppliedEntry:
        for entry in self.members:
            if entry.name == name:
                return entry
        raise DependentError('unknown instantiated member')

    def reindex(self, further: ContextMorphism) -> 'ModuleApplication':
        """Functorial pullback of all fibres along a checked morphism."""
        sigma = self.substitution.compose(further)
        return _application(self.family, sigma)


def _application(family: ModuleFamily, sigma: ContextMorphism) -> ModuleApplication:
    if family.telescope.context != sigma.source:
        raise DependentError('module source telescope mismatch')
    result = []
    for member in family.exports:
        typ = sigma.apply(member.typ)
        body = None
        if member.body is not None:
            body, transported = sigma.transport(member.body, member.typ)
            if typ != transported:
                raise DependentError('transported type drift')
        _guard(lambda typ=typ: k.level_of(sigma.target, typ), 'invalid instantiated type')
        result.append(AppliedEntry(member.name, member.origin, typ, body))
    members = tuple(result)
    return ModuleApplication(family, sigma, members,
                             g.digest(('cycle56-application', family, sigma, members)))


def apply_module(family: ModuleFamily, target: k.Context,
                 args: tuple[k.Expr, ...],
                 base_map: ContextMorphism | None = None) -> ModuleApplication:
    """Module arguments and optional ambient Γ→Δ map are checked atomically.

    The source binder visibility is carried but implicit/instance arguments
    MUST be explicitly resolved by the caller: no unimplemented inference.
    """
    base = family.telescope.base
    if base_map is None:
        if base:
            raise DependentError('nonempty outer context requires checked reindexing')
        base_terms: tuple[k.Expr, ...] = ()
    else:
        if base_map.source != base or base_map.target != target:
            raise DependentError('invalid outer context morphism')
        base_terms = base_map.terms
    if len(args) != len(family.telescope.parameters):
        raise DependentError('module telescope arity mismatch')
    sigma = ContextMorphism(family.telescope.context, target, base_terms + args)
    return _application(family, sigma)


def family_from_registered(interface: m.ModuleInterface) -> ModuleFamily:
    """Project object exports from existing checked Cycle 53 interface.

    Qualified nested modules remain Cycle 53 objects; this is not a second
    registry or a new way to invent global origin IDs.
    """
    telescope = Telescope((), tuple(Parameter(n, ty) for n, ty in interface.parameters))
    return ModuleFamily(interface.path, telescope, tuple(
        TypedEntry(e.name, e.identity, e.typ, e.body)
        for e in interface.exports if e.kind == 'name' and e.public))


def instantiate_registered(graph: g.ScopeGraph, path: str,
                           args: tuple[k.Expr, ...], *, alias: str | None = None
                           ) -> tuple[g.ScopeGraph, ModuleApplication]:
    """Actual Cycle 54 registry/ScopeGraph integration, including open contexts.

    Source interface is fetched from the registry, never accepted as a
    client-supplied origin. This emits a *scope view* only; checked kernel
    signatures and trusted typed HIR still require native implementation.
    """
    interface = graph.registry.fetch(path)
    family = family_from_registered(interface)
    application = apply_module(family, graph.context(), args)
    bindings = [m.Binding(e.name, 'name', e.origin, args, e.typ)
                for e in application.members]
    # Existing non-parametric nested modules have already been checked by
    # Cycle 53; they do not capture the telescope in that restricted model.
    for entry in interface.exports:
        if entry.public and entry.kind == 'module':
            child = m.instantiate(entry.child)
            bindings.append(m.Binding(entry.name, 'module', entry.identity, args, child=child))
    resolved = m.ResolvedModule(path, tuple(bindings), args)
    return graph.import_resolved(resolved, alias=alias), application


@dataclass(frozen=True)
class RecordField:
    name: str
    origin: str
    typ: k.Expr         # Γ, module params, all earlier fields ⊢ type

    def __post_init__(self):
        m._identifier(self.name)
        m._identifier(self.origin, qualified=True)


@dataclass(frozen=True)
class RecordFamily:
    """Dependent field telescope; does NOT create Agda record inductives."""
    path: str
    parameters: Telescope
    fields: tuple[RecordField, ...]

    def __post_init__(self):
        m._identifier(self.path, qualified=True)
        seen = set()
        ctx = self.parameters.context
        for fld in self.fields:
            if fld.name in seen:
                raise DependentError('duplicate record field')
            seen.add(fld.name)
            ctx = _guard(lambda: k.extend(ctx, fld.typ),
                         'ill-formed dependent field telescope')

    @property
    def context(self) -> k.Context:
        return self.parameters.context + tuple(f.typ for f in self.fields)


@dataclass(frozen=True)
class ProjectedField:
    name: str
    origin: str
    term: k.Expr
    typ: k.Expr


@dataclass(frozen=True)
class CheckedReceiver:
    family: RecordFamily
    application: ModuleApplication
    fields_map: ContextMorphism

    def project(self, name: str) -> ProjectedField:
        for index, fld in enumerate(self.family.fields):
            if fld.name == name:
                term = self.fields_map.terms[len(self.application.substitution.terms) + index]
                prefix = self.family.parameters.context + tuple(
                    f.typ for f in self.family.fields[:index])
                prefix_terms = self.fields_map.terms[:len(prefix)]
                typ = ContextMorphism(prefix, self.fields_map.target, prefix_terms).apply(fld.typ)
                _guard(lambda: k.check(self.fields_map.target, term, typ),
                       'dependent record projection not preserved')
                return ProjectedField(fld.name, fld.origin, term, typ)
        raise DependentError('unknown field projection')

    def reindex(self, further: ContextMorphism) -> 'CheckedReceiver':
        if further.source != self.fields_map.target:
            raise DependentError('receiver reindexing boundary mismatch')
        new_app = self.application.reindex(further)
        return CheckedReceiver(self.family, new_app, self.fields_map.compose(further))


def check_receiver(family: RecordFamily, module_app: ModuleApplication,
                   values: tuple[k.Expr, ...]) -> CheckedReceiver:
    if (family.path != module_app.family.path or
            family.parameters != module_app.family.telescope):
        raise DependentError('receiver module telescope mismatch')
    if len(values) != len(family.fields):
        raise DependentError('record field arity mismatch')
    field_map = ContextMorphism(family.context, module_app.substitution.target,
                               module_app.substitution.terms + values)
    return CheckedReceiver(family, module_app, field_map)


@dataclass(frozen=True)
class SigmaReceiver:
    """Two dependent fields using genuine λΠΣ reference eliminators.

    This *is* a Σ calculus derivation: second projection's type contains
    Fst(receiver). It is NOT a native Agda nominal record eliminator.
    """
    context: k.Context
    sigma: k.Sigma
    receiver: k.Expr

    def __post_init__(self):
        _guard(lambda: k.check(self.context, self.receiver, self.sigma),
               'Σ receiver does not inhabit its dependent record type')

    def first(self) -> ProjectedField:
        term = k.Fst(self.receiver)
        _guard(lambda: k.check(self.context, term, self.sigma.domain),
               'first Σ projection typing failed')
        return ProjectedField('first', 'Σ.first', term, self.sigma.domain)

    def second(self) -> ProjectedField:
        term = k.Snd(self.receiver)
        typ = k.instantiate(self.sigma.codomain, (k.Fst(self.receiver),))
        _guard(lambda: k.check(self.context, term, typ),
               'dependent second Σ projection typing failed')
        return ProjectedField('second', 'Σ.second', term, typ)

    def reindex(self, morphism: ContextMorphism) -> 'SigmaReceiver':
        if morphism.source != self.context:
            raise DependentError('Σ receiver reindexing boundary mismatch')
        return SigmaReceiver(morphism.target, morphism.apply(self.sigma),
                             morphism.apply(self.receiver))


# Compiler-source bridge: deliberately SMALL subset of Agda module application
# syntax. Unsupported modifiers, infix syntax, expressions and implicit
# inference must be rejected rather than accepted as unparsed strings.
@dataclass(frozen=True)
class AppliedDirective:
    name: str
    source: str
    arguments: tuple[str, ...]
    open_after: bool


def parse_applied_directive(line: str) -> AppliedDirective:
    if not isinstance(line, str):
        raise DependentError('expected a source statement')
    words = line.strip().split()
    opened = len(words) > 1 and words[:2] == ['open', 'module']
    start = 1 if opened else 0
    if len(words) < start + 4 or words[start] != 'module' or words[start+2] != '=':
        raise DependentError('restricted module application syntax expected')
    if not re.fullmatch(r'[^\s;()={}]+', words[start+1]):
        raise DependentError('invalid module alias')
    name, path = words[start+1], words[start+3]
    m._identifier(name)
    m._identifier(path, qualified=True)
    args = tuple(words[start+4:])
    for a in args:
        m._identifier(a)
        if a in ('public','using','hiding','renaming','open','module','where','let'):
            raise DependentError('unsupported source argument or modifier')
    return AppliedDirective(name, path, args, opened)


def elaborate_applied_directive(graph: g.ScopeGraph,
                                families: tuple[ModuleFamily, ...],
                                line: str) -> g.ScopeGraph:
    """Atomic elaboration of bare-name applications to checked local binders.

    Does not implement the complete Agda parser: syntax unsupported here
    must be handled by native parsing in later cycles, not silently dropped.
    """
    directive = parse_applied_directive(line)
    matches = [family for family in families if family.path == directive.source]
    if len(matches) != 1:
        raise DependentError('unknown or ambiguous module family')
    family = matches[0]
    # A caller-supplied family cannot inject identities into the registry.
    if family != family_from_registered(graph.registry.fetch(family.path)):
        raise DependentError('module family differs from registered interface')
    args = []
    for name in directive.arguments:
        resolved = graph.resolve(name)
        if not isinstance(resolved, g.BoundRef):
            raise DependentError('application argument must resolve to a local binder')
        args.append(k.Var(resolved.debruijn_index))
    app = apply_module(family, graph.context(), tuple(args))
    bindings = tuple(m.Binding(e.name, 'name', e.origin, app.arguments, e.typ)
                     for e in app.members)
    fresh = graph.import_resolved(m.ResolvedModule(family.path, bindings, app.arguments),
                                  alias=directive.name)
    return fresh.open(directive.name) if directive.open_after else fresh


@dataclass(frozen=True)
class ContextualPublication:
    """Replay-checked public source view; NEVER a signed kernel proof."""
    path: str
    source_alias: str
    scope: k.Context
    signature: str
    revision: str
    modifiers: m.Modifiers
    origin_application: ModuleApplication
    members: tuple[m.Binding, ...]


def publish_application(graph: g.ScopeGraph, application: ModuleApplication,
                        source_alias: str, path: str,
                        spec: m.Modifiers = m.Modifiers()) -> ContextualPublication:
    m._identifier(source_alias)
    m._identifier(path, qualified=True)
    if application.substitution.target != graph.context():
        raise DependentError('cannot publish an open application in different context')
    expected_family = family_from_registered(graph.registry.fetch(application.family.path))
    if application.family != expected_family:
        raise DependentError('cannot publish unregistered or altered module family')
    expected = _application(application.family, application.substitution)
    if application != expected:
        raise DependentError('source application altered after checking')
    canonical = m.ResolvedModule(application.family.path, tuple(
        m.Binding(e.name, 'name', e.origin, application.arguments, e.typ)
        for e in application.members), application.arguments)
    public_spec = replace(spec, public=True)
    selected = m.select(canonical, public_spec)
    return ContextualPublication(path, source_alias, graph.context(),
                                 graph.registry.fingerprint, graph.revision,
                                 public_spec, application, selected)


def import_published(graph: g.ScopeGraph, publication: ContextualPublication,
                     alias: str) -> g.ScopeGraph:
    m._identifier(alias)
    if publication.scope != graph.context() or publication.signature != graph.registry.fingerprint:
        raise DependentError('contextual public view escaped original scope or signature')
    if publication.revision != graph.revision:
        raise DependentError('contextual public view has stale lexical revision')
    expected = publish_application(graph, publication.origin_application,
                                   publication.source_alias, publication.path,
                                   publication.modifiers)
    if publication != expected:
        raise DependentError('publication tampering or re-export mismatch')
    return graph.import_resolved(
        m.ResolvedModule(publication.path, publication.members,
                         publication.origin_application.arguments), alias=alias)
