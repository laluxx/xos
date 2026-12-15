"""Cycle 53: pure, fail-closed reference for Agda-style resolved module scopes.

This is NOT a parser for all of Agda and it does NOT issue kernel authority.
External loading and parsing are not delegated to the module algebra. Export
bodies and module parameters are checked against the existing Cycle 20
λΠΣ𝒰Id reference calculus; its decisions are *observations*, not certificates.

Type contexts use oldest-first telescopes and newest-first de Bruijn indices.
The exported object's nominal origin plus its checked instantiation is never
changed by opening, hiding or renaming. Only visible names are changed.
"""
from __future__ import annotations

from dataclasses import dataclass, replace
import re
from typing import Literal
import unicodedata

import scoped_kernel_reference as kernel

Kind = Literal['name', 'module']
SelectorKind = Literal['name', 'module', 'both']


class ModuleError(ValueError):
    """A deterministic scope/elaboration rejection; never a typing proof."""


@dataclass(frozen=True)
class Selector:
    name: str
    kind: SelectorKind = 'both'

    def __post_init__(self):
        _identifier(self.name)
        if self.kind not in ('name', 'module', 'both'):
            raise ModuleError('unknown declaration namespace')


@dataclass(frozen=True)
class Modifiers:
    using: tuple[Selector, ...] | None = None
    hiding: tuple[Selector, ...] | None = None
    renaming: tuple[tuple[Selector, Selector], ...] = ()
    public: bool = False

    def __post_init__(self):
        if len(set(self.renaming)) != len(self.renaming):
            raise ModuleError('duplicate renaming')
        src = [s for s, _ in self.renaming]
        if len(set(src)) != len(src):
            raise ModuleError('a name cannot have multiple renaming targets')
        for old, new in self.renaming:
            if old.kind != new.kind:
                raise ModuleError('renaming cannot change namespace')
        def overlaps(a: Selector, b: Selector) -> bool:
            return a.name == b.name and (a.kind == b.kind or 'both' in (a.kind, b.kind))
        for group in (self.using or (), self.hiding or ()):
            for selected in group:
                for source, destination in self.renaming:
                    if overlaps(selected, source):
                        raise ModuleError('renaming source overlaps using or hiding')
        for left in self.using or ():
            for right in self.hiding or ():
                if overlaps(left, right):
                    raise ModuleError('using and hiding overlap')
        for _, destination in self.renaming:
            if any(overlaps(destination, x) for x in self.using or ()):
                raise ModuleError('renaming target overlaps using')
        for k, (_, destination) in enumerate(self.renaming):
            if any(overlaps(destination, other) for _, other in self.renaming[k + 1:]):
                raise ModuleError('overlapping renamed outputs')


@dataclass(frozen=True)
class Export:
    name: str
    kind: Kind
    identity: str  # global identity assigned by the caller's *resolved* signature
    typ: kernel.Expr | None = None
    body: kernel.Expr | None = None
    child: 'ModuleInterface | None' = None
    public: bool = True

    def __post_init__(self):
        _identifier(self.name)
        _identifier(self.identity, qualified=True)
        if self.kind not in ('name', 'module'):
            raise ModuleError('unknown export kind')
        if self.kind == 'name' and (self.typ is None or self.child is not None):
            raise ModuleError('a name needs a type and cannot contain a module')
        if self.kind == 'module' and (self.typ is not None or self.body is not None or self.child is None):
            raise ModuleError('a module must contain a module interface')


@dataclass(frozen=True)
class ModuleInterface:
    path: str
    parameters: tuple[tuple[str, kernel.Expr], ...]
    exports: tuple[Export, ...]

    def __post_init__(self):
        _identifier(self.path, qualified=True)
        seen: set[tuple[str, str]] = set()
        context: kernel.Context = ()
        for name, typ in self.parameters:
            _identifier(name)
            if name in {x for x, _ in self.parameters[:len(context)]}:
                raise ModuleError('duplicate module parameter')
            try:
                context = kernel.extend(context, typ)
            except (kernel.KernelError, RecursionError) as exc:
                raise ModuleError('ill-formed dependent module telescope') from exc
        for entry in self.exports:
            key = (entry.name, entry.kind)
            if key in seen:
                raise ModuleError('duplicate export in one module namespace')
            seen.add(key)
            if entry.kind == 'name':
                try:
                    kernel.level_of(context, entry.typ)
                    if entry.body is not None:
                        kernel.check(context, entry.body, entry.typ)
                except (kernel.KernelError, RecursionError) as exc:
                    raise ModuleError(f'ill-typed export: {entry.name}') from exc
            elif entry.child.parameters:
                # This first slice handles nested *resolved* non-parametric modules.
                # Capturing outer parameter telescopes needs genuine native elaboration.
                raise ModuleError('nested parameterized modules require telescope elaboration')


@dataclass(frozen=True)
class Binding:
    visible: str
    kind: Kind
    identity: str
    instantiation: tuple[kernel.Expr, ...] = ()
    typ: kernel.Expr | None = None
    child: 'ResolvedModule | None' = None

    def __post_init__(self):
        _identifier(self.visible)
        if self.kind == 'name' and (self.typ is None or self.child is not None):
            raise ModuleError('ill-formed name binding')
        if self.kind == 'module' and self.child is None:
            raise ModuleError('ill-formed module binding')

    def same_object(self, other: 'Binding') -> bool:
        return (self.kind, self.identity, self.instantiation, self.typ, self.child) == (
            other.kind, other.identity, other.instantiation, other.typ, other.child)


@dataclass(frozen=True)
class ResolvedModule:
    path: str
    members: tuple[Binding, ...]
    instantiation: tuple[kernel.Expr, ...] = ()


def _identifier(text: str, *, qualified: bool = False) -> None:
    if not isinstance(text, str) or not text or unicodedata.normalize('NFC', text) != text:
        raise ModuleError('names must be nonempty NFC strings')
    if any(ch.isspace() or ch in '();=' for ch in text):
        raise ModuleError('invalid name or separator')
    if not qualified and '.' in text:
        raise ModuleError('unqualified binding name expected')
    if qualified and any(not seg for seg in text.split('.')):
        raise ModuleError('empty qualified-name component')


def instantiate(interface: ModuleInterface, args: tuple[kernel.Expr, ...] = ()) -> ResolvedModule:
    """Sequential dependent telescope checking; rejects rather than guessing types."""
    if len(args) != len(interface.parameters):
        raise ModuleError('module argument arity mismatch')
    checked: tuple[kernel.Expr, ...] = ()
    for (name, typ), arg in zip(interface.parameters, args):
        expected = kernel.instantiate(typ, tuple(reversed(checked)))
        try:
            kernel.check((), arg, expected)
        except (kernel.KernelError, RecursionError) as exc:
            raise ModuleError(f'dependent module argument rejected: {name}') from exc
        checked += (arg,)
    substitution = tuple(reversed(checked))
    members = []
    for e in interface.exports:
        if not e.public:
            continue
        if e.kind == 'name':
            ty = kernel.instantiate(e.typ, substitution)
            members.append(Binding(e.name, 'name', e.identity, checked, ty))
        else:
            child = instantiate(e.child)
            members.append(Binding(e.name, 'module', e.identity, checked, child=child))
    return ResolvedModule(interface.path, tuple(members), checked)


def _unique(candidates: tuple[Binding, ...]) -> tuple[Binding, ...]:
    result: list[Binding] = []
    for item in candidates:
        if not any(item.visible == prior.visible and item.same_object(prior) for prior in result):
            result.append(item)
    return tuple(result)


def select(module: ResolvedModule, spec: Modifiers = Modifiers()) -> tuple[Binding, ...]:
    """Resolve Agda-style `using`, `hiding`, `renaming` by namespace.

    `using` and `hiding` coexist (Agda 2.10); their overlapping selectors
    are rejected, and `using` has precedence. Renaming sources are removed
    before their new names enter scope. All operations preserve provenance.
    """
    members = module.members

    def selects(selector: Selector, member: Binding) -> bool:
        return (selector.name == member.visible and
                (selector.kind == 'both' or selector.kind == member.kind))

    def find(selector: Selector) -> list[Binding]:
        found = [m for m in members if selects(selector, m)]
        if not found:
            raise ModuleError(f'unknown export in modifier: {selector.name}')
        return found

    for item in (*tuple(spec.using or ()), *tuple(spec.hiding or ())):
        find(item)
    for old, _ in spec.renaming:
        find(old)
    if spec.using is not None:
        retained = [m for m in members if any(selects(s, m) for s in spec.using)]
    else:
        retained = [m for m in members
                    if not any(selects(s, m) for s in spec.hiding or ())
                    and not any(selects(old, m) for old, _ in spec.renaming)]
    result = list(retained)
    for old, new in spec.renaming:
        result.extend(replace(m, visible=new.name) for m in find(old))
    result = list(_unique(tuple(result)))
    for index, left in enumerate(result):
        for right in result[index + 1:]:
            if left.kind == right.kind and left.visible == right.visible and not left.same_object(right):
                raise ModuleError('modifier introduces a colliding exported name')
    return tuple(result)


@dataclass(frozen=True)
class Scope:
    """Persistent immutable scope. Own declarations shadow opened candidates."""
    locals: tuple[Binding, ...] = ()
    opened: tuple[Binding, ...] = ()
    public: tuple[Binding, ...] = ()
    qualified: tuple[tuple[str, ResolvedModule], ...] = ()

    def define(self, item: Binding, *, public: bool = True) -> 'Scope':
        if any(x.visible == item.visible and x.kind == item.kind for x in self.locals):
            raise ModuleError('duplicate local definition')
        return Scope(self.locals + (item,), self.opened,
                     self.public + (item,) if public else self.public, self.qualified)

    def import_module(self, module: ResolvedModule, alias: str | None = None,
                      *, public: bool = False) -> 'Scope':
        if alias is None and '.' in module.path:
            if any(path == module.path for path, _ in self.qualified):
                raise ModuleError('duplicate qualified import')
            return replace(self, qualified=self.qualified + ((module.path, module),))
        name = alias if alias is not None else module.path
        ref = Binding(name, 'module', module.path, module.instantiation, child=module)
        return self.define(ref, public=public)

    def lookup(self, path: str, kind: Kind = 'name') -> Binding:
        _identifier(path, qualified=True)
        parts = path.split('.')
        # Qualified imports preserve their whole module path (Data.Nat),
        # rather than spuriously opening their final component (Nat).
        matches = [(q, module) for q, module in self.qualified
                   if path == q or path.startswith(q + '.')]
        if matches:
            prefix, module = max(matches, key=lambda entry: len(entry[0]))
            if path == prefix:
                if kind != 'module':
                    raise ModuleError('a module is not a term')
                return Binding(prefix.split('.')[-1], 'module', module.path,
                               module.instantiation, child=module)
            remaining = path[len(prefix) + 1:].split('.')
        else:
            initial = parts[0]
            local = [x for x in self.locals if (x.visible, x.kind) == (initial, 'module')]
            opened = [x for x in self.opened if (x.visible, x.kind) == (initial, 'module')]
            if len(parts) == 1:
                local = [x for x in self.locals if (x.visible, x.kind) == (path, kind)]
                opened = [x for x in self.opened if (x.visible, x.kind) == (path, kind)]
                candidates = _unique(tuple(local if local else opened))
                if len(candidates) != 1:
                    raise ModuleError(f'{"ambiguous" if candidates else "not in scope"}: {path}')
                return candidates[0]
            roots = _unique(tuple(local if local else opened))
            if len(roots) != 1:
                raise ModuleError(f'missing or ambiguous qualifier: {initial}')
            module = roots[0].child
            assert module is not None
            remaining = parts[1:]
        for component in remaining[:-1]:
            candidates = _unique(tuple(m for m in module.members
                                      if m.visible == component and m.kind == 'module'))
            if len(candidates) != 1:
                raise ModuleError(f'missing or ambiguous nested module: {component}')
            module = candidates[0].child
            assert module is not None
        candidates = _unique(tuple(m for m in module.members
                                   if (m.visible, m.kind) == (remaining[-1], kind)))
        if len(candidates) != 1:
            raise ModuleError(f'{"ambiguous" if candidates else "not in scope"}: {path}')
        return candidates[0]

    def open_module(self, path: str, spec: Modifiers = Modifiers()) -> 'Scope':
        module = self.lookup(path, 'module').child
        assert module is not None
        added = select(module, spec)
        return Scope(self.locals, _unique(self.opened + added),
                     _unique(self.public + added) if spec.public else self.public, self.qualified)

    def exported_interface(self, path: str) -> ResolvedModule:
        _identifier(path, qualified=True)
        return ResolvedModule(path, _unique(self.public))


@dataclass(frozen=True)
class ScopeView:
    """A finite *identity-preserving* map of name presentations.

    No claim that this is the full category of dependent module contexts.
    This is the simple category of validated presentations and total maps
    that preserve their underlying resolved declarations.
    """
    source: tuple[Binding, ...]
    target: tuple[Binding, ...]
    mapping: tuple[int, ...]

    def __post_init__(self):
        if len(self.mapping) != len(self.source):
            raise ModuleError('scope view is not total')
        for i, j in enumerate(self.mapping):
            if type(j) is not int or j < 0 or j >= len(self.target):
                raise ModuleError('scope view has out-of-bounds image')
            if not self.source[i].same_object(self.target[j]):
                raise ModuleError('scope map changed a resolved declaration or its dependent type')

    @staticmethod
    def identity(entries: tuple[Binding, ...]) -> 'ScopeView':
        return ScopeView(entries, entries, tuple(range(len(entries))))

    def then(self, other: 'ScopeView') -> 'ScopeView':
        if self.target != other.source:
            raise ModuleError('noncomposable scope views')
        return ScopeView(self.source, other.target,
                         tuple(other.mapping[j] for j in self.mapping))

    @staticmethod
    def to(source: tuple[Binding, ...], target: tuple[Binding, ...]) -> 'ScopeView':
        mapping = []
        for item in source:
            matches = [j for j, candidate in enumerate(target) if item.same_object(candidate)]
            if len(matches) != 1:
                raise ModuleError('missing or ambiguous presentation target')
            mapping.append(matches[0])
        return ScopeView(source, target, tuple(mapping))


@dataclass(frozen=True)
class Directive:
    action: Literal['import', 'open', 'open-import', 'alias']
    module: str
    alias: str | None = None
    modifiers: Modifiers = Modifiers()


def parse_directive(line: str) -> Directive:
    """A deliberately bounded *directive* parser; not the full Agda grammar.

    Does not interpret module application arguments, telescope binders,
    nested `where` blocks, mixfix fixities, or syntax quotations. Rejects
    unsupported source rather than pretending it is elaborated.
    """
    tokens = re.findall(r'[^\s();=]+|[();=]', line)
    if not tokens:
        raise ModuleError('empty directive')
    i = 0
    def pop(expected: str | None = None) -> str:
        nonlocal i
        if i == len(tokens):
            raise ModuleError('incomplete module directive')
        tok = tokens[i]
        i += 1
        if expected is not None and tok != expected:
            raise ModuleError(f'expected {expected}, received {tok}')
        return tok
    def selectors() -> tuple[Selector, ...]:
        pop('(')
        result = []
        while True:
            if i >= len(tokens):
                raise ModuleError('unclosed name modifier')
            if tokens[i] == ')':
                pop(')')
                return tuple(result)
            kind = 'module' if tokens[i] == 'module' else 'both'
            if kind == 'module':
                pop('module')
            result.append(Selector(pop(), kind))
            if i < len(tokens) and tokens[i] == ';':
                pop(';')
            elif i < len(tokens) and tokens[i] != ')':
                raise ModuleError('expected semicolon in modifier')
    def renamings() -> tuple[tuple[Selector, Selector], ...]:
        pop('(')
        result = []
        while True:
            if i >= len(tokens):
                raise ModuleError('unclosed renaming')
            if tokens[i] == ')':
                pop(')')
                return tuple(result)
            kind = 'module' if tokens[i] == 'module' else 'both'
            if kind == 'module':
                pop('module')
            old = Selector(pop(), kind)
            pop('to')
            newkind = 'module' if tokens[i] == 'module' else kind
            if tokens[i] == 'module':
                pop('module')
            new = Selector(pop(), newkind)
            result.append((old, new))
            if i < len(tokens) and tokens[i] == ';':
                pop(';')
            elif i < len(tokens) and tokens[i] != ')':
                raise ModuleError('expected semicolon in renaming')
    first = pop()
    if first == 'module':
        alias = pop()
        pop('=')
        target = pop()
        if i != len(tokens):
            raise ModuleError('module applications require typed elaboration; alias only here')
        _identifier(alias)
        _identifier(target, qualified=True)
        return Directive('alias', target, alias)
    if first == 'open':
        action = 'open-import' if i < len(tokens) and tokens[i] == 'import' else 'open'
        if action == 'open-import':
            pop('import')
    elif first == 'import':
        action = 'import'
    else:
        raise ModuleError('not an import/open/module alias directive')
    name = pop()
    _identifier(name, qualified=True)
    alias = None
    if i < len(tokens) and tokens[i] == 'as':
        pop('as')
        alias = pop()
        _identifier(alias)
    using = hiding = None
    renaming = ()
    public = False
    seen = set()
    while i < len(tokens):
        keyword = pop()
        if keyword in seen:
            raise ModuleError('repeated modifier')
        seen.add(keyword)
        if keyword == 'using':
            using = selectors()
        elif keyword == 'hiding':
            hiding = selectors()
        elif keyword == 'renaming':
            renaming = renamings()
        elif keyword == 'public':
            public = True
        else:
            raise ModuleError('unknown directive modifier')
    if action == 'import' and (using is not None or hiding is not None or renaming or public):
        raise ModuleError('bare import modifiers require opening')
    return Directive(action, name, alias, Modifiers(using, hiding, renaming, public))


def execute(scope: Scope, directive: Directive, registry: dict[str, ModuleInterface]) -> Scope:
    """Pure transactional step: a failing directive leaves the input scope intact."""
    if directive.action in ('import', 'open-import'):
        if directive.module not in registry:
            raise ModuleError('module not loaded: effectful loader belongs outside pure scope algebra')
        module = instantiate(registry[directive.module])
        fresh = scope.import_module(module, directive.alias)
        if directive.action == 'import':
            return fresh
        return fresh.open_module(directive.alias or directive.module, directive.modifiers)
    if directive.action == 'alias':
        module = scope.lookup(directive.module, 'module').child
        assert module is not None
        return scope.import_module(module, directive.alias)
    if directive.action == 'open':
        return scope.open_module(directive.module, directive.modifiers)
    raise ModuleError('unknown directive action')
