"""Cycle 58: strict Unicode source -> scope transactions -> typed-HIR *requests*.

This is a bounded source fragment, not an Agda parser, elaboration oracle, or
trusted kernel. Registry declarations are authoritative; no source declaration
can mint a new proof origin. Nested applications use Cycles 56–57's checked
context morphisms. Fail closed on every unsupported construct.
"""
from __future__ import annotations
from dataclasses import dataclass, replace
from hashlib import sha256
import re

import scoped_kernel_reference as k
import cycle53_agda_modules_reference as m
import cycle54_agda_scope_graph_reference as g
import cycle56_agda_dependent_modules_reference as d
import cycle57_agda_module_fusion_reference as n

MAX_SOURCE_BYTES = 131072
MAX_LINES = 512
MAX_DEPTH = 48
MAX_TOKEN = 256
SCHEMA = 'monad.agda.source-scope.cycle58.v1'

class SourceError(m.ModuleError):
    pass

@dataclass(frozen=True)
class Span:
    line: int
    column: int
    end_column: int

@dataclass(frozen=True)
class Line:
    text: str
    indent: int
    span: Span

@dataclass(frozen=True)
class Request:
    tag: str
    span: Span
    owner: str
    origin: str | None
    source_type: object | None
    checked_type: object | None
    substitution: object | None
    signature: str
    scope_revision: str
    admission: str = 'independent-kernel-required'

@dataclass(frozen=True)
class Event:
    kind: str
    span: Span
    owner: str
    revision: str

@dataclass(frozen=True)
class Result:
    graph: g.ScopeGraph
    requests: tuple[Request, ...]
    events: tuple[Event, ...]
    original_revision: str
    source_digest: str
    registry_digest: str
    stage: str = 'reference-only'

@dataclass
class _Block:
    indent: int
    owner: str
    name: str
    interface: m.ModuleInterface | None
    parameters: tuple[tuple[str, k.Expr], ...]
    declared: dict[str, k.Expr]
    defined: set[str]
    role: str
    entry_revision: str


def _source_lines(source: str) -> tuple[Line, ...]:
    """Preserve Unicode scalar columns, reject layout ambiguities and comments.

    Nested {- -} comments, including multiline comments, are recognized; they
    replace text with spaces to maintain columns. Pragmas and strings are not
    silently recognized as source directives in this restricted frontend.
    """
    if not isinstance(source, str) or len(source.encode('utf-8')) > MAX_SOURCE_BYTES:
        raise SourceError('source must be a bounded UTF-8 string')
    if '\x00' in source or '\r' in source or '\t' in source:
        raise SourceError('NUL, CR and tab indentation are unsupported')
    raw = source.splitlines()
    if len(raw) > MAX_LINES:
        raise SourceError('source exceeds line budget')
    depth = 0
    output = []
    for number, row in enumerate(raw, 1):
        if len(row) > 4096:
            raise SourceError('source line exceeds size budget')
        chars = list(row)
        i = 0
        while i < len(chars):
            pair = row[i:i+2]
            if pair == '{-' and depth == 0 and row[i:i+3] == '{-#':
                raise SourceError('Agda pragmas require native pragma elaboration')
            if pair == '{-':
                depth += 1
                if depth > 16: raise SourceError('nested comment limit')
                chars[i:i+2] = [' ', ' ']; i += 2; continue
            if pair == '-}':
                if depth == 0: raise SourceError('unbalanced block comment')
                depth -= 1
                chars[i:i+2] = [' ', ' ']; i += 2; continue
            if depth:
                chars[i] = ' '; i += 1; continue
            if pair == '--':
                chars[i:] = [' '] * (len(chars)-i)
                break
            i += 1
        stripped = ''.join(chars)
        if not stripped.strip(): continue
        indent = len(stripped) - len(stripped.lstrip(' '))
        text = stripped[indent:].rstrip()
        if any(ord(ch) < 32 for ch in text): raise SourceError('invalid control character')
        output.append(Line(text, indent, Span(number, indent + 1, indent + len(text) + 1)))
    if depth: raise SourceError('unclosed block comment')
    return tuple(output)


def _words(text: str) -> tuple[str, ...]:
    if any(ch in text for ch in ('"', "'", '[', ']', '{', '}')):
        raise SourceError('unsupported source term or modifier syntax')
    words = tuple(re.findall(r'\(|\)|:|=|→|[^\s():=→]+', text))
    if any(token in ('λ', '∀') for token in words):
        raise SourceError('unsupported lambda/forall expression')
    if len(words) > MAX_TOKEN or ''.join(words) != re.sub(r'\s+', '', text):
        raise SourceError('invalid or oversized source tokens')
    return words


def _term(tokens: tuple[str, ...], names: tuple[str, ...]) -> k.Expr:
    """Restricted de Bruijn expression reader; no implicit inference.

    Grammar: variables, Setᵢ, ⊤, tt, parenthesized types, right arrows,
    and explicit Id A x y, refl A x; no invented metavariables.
    """
    pos = 0
    def atom():
        nonlocal pos
        if pos >= len(tokens): raise SourceError('expected source expression')
        x=tokens[pos];pos+=1
        if x == '(':
            a=expr()
            if pos >= len(tokens) or tokens[pos] != ')': raise SourceError('unbalanced term parentheses')
            pos+=1;return a
        if x in ('Set', 'Set₀'): return k.Sort(0)
        if x in ('Set₁', 'Set1'): return k.Sort(1)
        if x == '⊤': return k.Unit()
        if x == 'tt': return k.Star()
        if x in ('Id', 'refl'):
            count=3 if x=='Id' else 2
            args=[atom() for _ in range(count)]
            return k.Id(*args) if x=='Id' else k.Refl(*args)
        if x in names: return k.Var(len(names)-1-names.index(x))
        raise SourceError('unresolved expression or unsupported syntax: '+x)
    def expr():
        nonlocal pos
        left=atom()
        if pos<len(tokens) and tokens[pos]=='→':
            pos+=1
            right=expr()
            return k.Pi(left,k.shift(right,1))
        return left
    result=expr()
    if pos != len(tokens): raise SourceError('unsupported application or trailing expression')
    return result


def _parameters(tokens: tuple[str, ...], names: tuple[str, ...]):
    """Sequential explicit telescopes only; inferred and instance forms fail closed."""
    i=0;out=[]
    while i<len(tokens):
        if tokens[i]!='(' or i+4>=len(tokens) or tokens[i+2]!=':':
            raise SourceError('expected explicit (x : Type) telescope')
        name=tokens[i+1];m._identifier(name)
        j=i+3;level=1
        while j<len(tokens) and level:
            if tokens[j]=='(':level+=1
            if tokens[j]==')':level-=1
            j+=1
        if level:raise SourceError('unterminated telescope binder')
        if name in names or any(x==name for x,_ in out):raise SourceError('duplicate telescope parameter')
        typ=_term(tokens[i+3:j-1],names+tuple(x for x,_ in out))
        out.append((name,typ));i=j
    return tuple(out)


def _module_header(text: str, parent: str, context_names: tuple[str,...]):
    words=_words(text)
    if len(words)<3 or words[0]!='module' or words[-1]!='where' or '=' in words:
        raise SourceError('module header expected')
    name=words[1]
    m._identifier(name,qualified=True)
    path=name if not parent else parent+'.'+name
    # A top-level qualified name is already fully qualified. Nested module
    # headers must be single names to forbid fabricated ownership paths.
    if parent and '.' in name:raise SourceError('nested module ownership must be lexical')
    params=_parameters(words[2:-1],context_names)
    return name,path,params


def _parse_app(text: str):
    """Qualified target, optional explicit local arguments, optional modifiers."""
    words=_words(text)
    opened=words[:2]==('open','module')
    z=1 if opened else 0
    if words[z:z+1]!=('module',) or len(words)<z+4 or words[z+2]!='=':
        raise SourceError('module alias/application expected')
    alias=words[z+1];m._identifier(alias)
    path=words[z+3];m._identifier(path,qualified=True)
    i=z+4;args=[]
    while i<len(words) and words[i] not in ('public','using','hiding','renaming'):
        if words[i] in ('(',')',':','='):raise SourceError('complex arguments not yet supported')
        m._identifier(words[i]);args.append(words[i]);i+=1
    tail=' '.join(words[i:])
    if not opened and tail:raise SourceError('modifiers on module aliases require open module')
    mods=m.parse_directive('open '+alias+' '+tail).modifiers if tail else m.Modifiers()
    return alias,path,tuple(args),opened,mods


def _instantiate(graph: g.ScopeGraph, registry: g.ModuleRegistry, alias: str,
                 path: str, args: tuple[str,...], opened:bool, spec:m.Modifiers):
    """Applications reconstruct checked Cycle 56/57 fibres from frozen registry."""
    interface=registry.fetch(path)
    names=[]
    for name in args:
        x=graph.require(name)
        if not isinstance(x,g.BoundRef):raise SourceError('module argument must be a local binder')
        names.append(k.Var(x.debruijn_index))
    target=tuple(names)
    family=d.family_from_registered(interface)
    # For qualified nested families, the registered ancestor's telescope is
    # checked as a prefix. This is NOT inferred from syntactic path alone.
    if '.' in path:
        outer_path=path.rsplit('.',1)[0]
        try: outer=d.family_from_registered(registry.fetch(outer_path))
        except m.ModuleError:outer=None
        if outer is not None and len(outer.telescope.parameters):
            nf=n.NestedFamily(outer,family).confirm(registry)
            cut=len(outer.telescope.parameters)
            app=n.apply_nested(nf,registry,graph.context(),target[:cut],target[cut:])
            entries=app.inner.members
        else:
            app=d.apply_module(family,graph.context(),target)
            entries=app.members
    else:
        app=d.apply_module(family,graph.context(),target)
        entries=app.members
    resolved=m.ResolvedModule(path,tuple(m.Binding(x.name,'name',x.origin,target,x.typ)
                                      for x in entries),target)
    result=graph.import_resolved(resolved,alias)
    if opened:result=result.open(alias,spec)
    return result,app


def _module_names(graph:g.ScopeGraph) -> tuple[str,...]:
    result=[]
    for f in reversed(graph.lineage()):
        result.extend(x.name for x in f.binders)
    return tuple(result)


def elaborate(source:str, graph:g.ScopeGraph) -> Result:
    """Atomic: returns a *new* graph or raises, never mutates the old one."""
    lines=_source_lines(source)
    if not lines:raise SourceError('empty compilation unit')
    original=graph.revision
    start_indent=lines[0].indent
    if start_indent:raise SourceError('top-level source must start in column one')
    blocks:list[_Block]=[];current=graph;events=[];requests=[]
    registry=graph.registry
    def event(kind,span,owner):
        events.append(Event(kind,span,owner,current.revision))
    def request(tag,span,owner,origin,source_type,checked_type,sub=None):
        requests.append(Request(tag,span,owner,origin,g._canon(source_type),
                                g._canon(checked_type),g._canon(sub),
                                registry.fingerprint,current.revision))
    def close():
        nonlocal current
        block=blocks.pop()
        if block.role=='module':
            # Source spelling is only a view of existing frozen declarations.
            # An open telescope must not escape as an uninstantiated module.
            if block.parameters:
                current=current.leave()
            else:
                module=current.publish(block.owner)
                current=current.leave()
                if blocks and blocks[-1].role=='module':
                    current=current.define(m.Binding(block.name.rsplit('.',1)[-1],'module',
                        block.owner,child=module),public=True)
                elif not blocks:
                    current=current.define(m.Binding(block.name.rsplit('.',1)[-1],'module',
                        block.owner,child=module),public=True)
        else:current=current.leave()
    last_indent=-1
    for line in lines:
        if line.indent>last_indent and last_indent>=0:
            if not blocks or blocks[-1].indent!=last_indent:
                raise SourceError('unexpected indentation without opening a block')
        if line.indent <= last_indent:
            while blocks and line.indent <= blocks[-1].indent:
                close()
            if line.indent and not blocks:
                raise SourceError('dedent without enclosing scope')
            if blocks and line.indent <= blocks[-1].indent:
                raise SourceError('inconsistent lexical indentation')
        elif last_indent>=0 and (not blocks or last_indent!=blocks[-1].indent):
            raise SourceError('indentation without preceding block header')
        owner=next((b.owner for b in reversed(blocks) if b.role=='module'), '')
        text=line.text
        if text.startswith('module ') and text.endswith(' where'):
            name,path,params=_module_header(text,owner,_module_names(current))
            try: interface=registry.fetch(path)
            except m.ModuleError as exc: raise SourceError('module header has no registered signature: '+path) from exc
            outer_parameters = next((b.interface.parameters for b in reversed(blocks)
                                     if b.role=='module'), ())
            if interface.parameters != outer_parameters + params:
                raise SourceError('source telescope differs from registered dependent telescope')
            current=current.enter('module',name.rsplit('.',1)[-1])
            for namep,typ in params:current=current.bind(namep,typ)
            blocks.append(_Block(line.indent,path,name,interface,params,{},set(),'module',current.revision))
            if len(blocks)>MAX_DEPTH:raise SourceError('scope nesting budget')
            event('enter-module',line.span,path)
        elif text in ('where','let'):
            current=current.enter(text,text)
            blocks.append(_Block(line.indent,owner,text,None,(),{},set(),text,current.revision))
            if len(blocks)>MAX_DEPTH:raise SourceError('scope nesting budget')
            event('enter-'+text,line.span,owner)
        elif text.startswith(('open module ','module ')) and '=' in _words(text):
            alias,path,args,opened,spec=_parse_app(text)
            current,app=_instantiate(current,registry,alias,path,args,opened,spec)
            event('open-application' if opened else 'module-application',line.span,owner)
            # Carry the actual checked substitution, never a free-standing proof.
            sigma=app.inner.substitution if isinstance(app,n.NestedApplication) else app.substitution
            request('ModuleApplication',line.span,owner,path,sigma.source,sigma.target,sigma)
        elif text.startswith(('import ','open import ','open ')):
            directive=m.parse_directive(text)
            current=current.execute(directive)
            event(directive.action,line.span,owner)
            request('ScopeTransformation',line.span,owner,directive.module,None,None)
        elif ':' in _words(text) and not text.startswith(('private ','abstract ','instance ')):
            # Source declarations are matched against frozen interfaces, never
            # admitted as newly proven global constants.
            if not blocks or blocks[-1].role!='module':
                raise SourceError('signatures require a module owner')
            block=blocks[-1]
            words=_words(text)
            if words.count(':')!=1:raise SourceError('invalid signature syntax')
            pos=words.index(':')
            if pos!=1:raise SourceError('one ordinary name per signature')
            name=words[0];m._identifier(name)
            if name in block.declared:raise SourceError('repeated source signature')
            entry=next((e for e in block.interface.exports if e.kind=='name' and e.name==name),None)
            if entry is None:raise SourceError('unknown or private signature origin')
            expr=_term(words[2:],_module_names(current))
            if not k.convertible(expr,entry.typ,len(current.context())):
                raise SourceError('source signature mismatches frozen interface')
            k.level_of(current.context(),expr)
            block.declared[name]=expr
            current=current.define(m.Binding(name,'name',entry.identity,typ=entry.typ),public=entry.public)
            event('checked-signature',line.span,owner)
            request('CheckedSignatureRequest',line.span,owner,entry.identity,expr,entry.typ)
        elif '=' in _words(text):
            if not blocks or blocks[-1].role!='module':
                raise SourceError('definitions require a module owner')
            block=blocks[-1]
            words=_words(text)
            if len(words)<3 or words[1]!='=' or words.count('=')!=1:
                raise SourceError('unsupported equation or pattern clauses')
            name=words[0]
            if name not in block.declared or name in block.defined:
                raise SourceError('definition must follow a unique checked signature')
            entry=next(e for e in block.interface.exports if e.kind=='name' and e.name==name)
            if entry.body is None:raise SourceError('source body has no frozen checked implementation')
            body=_term(words[2:],_module_names(current))
            k.check(current.context(),body,entry.typ)
            if not k.convertible(body,entry.body,len(current.context())):
                raise SourceError('source body differs from frozen checked declaration')
            block.defined.add(name)
            event('checked-body',line.span,owner)
            request('CheckedBodyRequest',line.span,owner,entry.identity,body,entry.body)
        else:
            raise SourceError('unsupported Agda declaration: '+text[:70])
        last_indent=line.indent
    while blocks:close()
    source_digest=sha256(source.encode('utf-8')).hexdigest()
    return Result(current,tuple(requests),tuple(events),original,source_digest,
                  registry.fingerprint)


def recheck(result:Result, source:str, graph:g.ScopeGraph) -> Result:
    """Replay by re-elaboration, NEVER by trusting a stored scope result."""
    if not isinstance(result,Result) or graph.revision!=result.original_revision or \
       graph.registry.fingerprint!=result.registry_digest:
        raise SourceError('stale or forged elaboration context')
    expected=elaborate(source,graph)
    if result!=expected:raise SourceError('forged or stale source elaboration observation')
    return expected
