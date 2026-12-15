"""Untrusted, executable model for Agda-like reflected syntax and de Bruijn scope.

NOT an elaborator, TC implementation, theorem checker or proof certificate.
Input JSON never carries authority over the Monad compiler symbol table.
"""
from __future__ import annotations

import json
from dataclasses import dataclass
from typing import Any

ALLOWED_VISIBILITY = {'visible', 'hidden', 'instance′'}
ALLOWED_RELEVANCE = {'relevant', 'irrelevant'}
ALLOWED_QUANTITY = {'quantity-0', 'quantity-ω'}
KNOWN_TERM = {'var', 'con', 'def', 'lam', 'pat-lam', 'pi', 'sort', 'lit', 'meta', 'unknown'}
KNOWN_SORT = {'set', 'lit', 'prop', 'propLit', 'inf', 'unknown'}
KNOWN_PATTERN = {'con', 'dot', 'var', 'lit', 'proj', 'absurd'}
KNOWN_CLAUSE = {'clause', 'absurd-clause'}

class InvalidReflectedSyntax(ValueError):
    pass

class WorkBudgetExhausted(RuntimeError):
    pass

@dataclass(frozen=True)
class Result:
    status: str  # OBSERVED_SCOPED / REJECTED / UNKNOWN (never VERIFIED)
    issue: str = ''

class Inspector:
    def __init__(self, fuel: int = 10000):
        if type(fuel) is not int or fuel < 1:
            raise ValueError('fuel must be a positive integer')
        self.fuel = fuel
        self.uncertain = False

    def tick(self):
        self.fuel -= 1
        if self.fuel < 0:
            raise WorkBudgetExhausted('inspection work limit exceeded')

    def record(self, obj: Any, expected: set[str], required: set[str], path: str):
        self.tick()
        if type(obj) is not dict:
            raise InvalidReflectedSyntax(f'{path}: expected object')
        if set(obj) - expected or not required <= set(obj):
            raise InvalidReflectedSyntax(f'{path}: missing or unexpected fields')
        return obj

    def natural(self, obj, path, upper=None):
        if type(obj) is not int or obj < 0 or (upper is not None and obj > upper):
            raise InvalidReflectedSyntax(f'{path}: expected bounded natural')

    def string(self, obj, path):
        if type(obj) is not str:
            raise InvalidReflectedSyntax(f'{path}: expected string')
        if len(obj) > 4096:
            raise InvalidReflectedSyntax(f'{path}: overlong string')

    def sequence(self, obj, path):
        if type(obj) is not list:
            raise InvalidReflectedSyntax(f'{path}: expected list')
        if len(obj) > 4096:
            raise InvalidReflectedSyntax(f'{path}: oversized list')
        return obj

    def argument(self, a, depth, path, value_checker):
        self.record(a, {'visibility','relevance','quantity','value'},
                    {'visibility','relevance','quantity','value'}, path)
        for field, accepted in (('visibility',ALLOWED_VISIBILITY),
                                ('relevance',ALLOWED_RELEVANCE),
                                ('quantity',ALLOWED_QUANTITY)):
            if type(a[field]) is not str or a[field] not in accepted:
                raise InvalidReflectedSyntax(f'{path}: invalid {field}')
        value_checker(a['value'], depth, path + '.value')

    def arguments(self, args, depth, path, value_checker):
        for i, a in enumerate(self.sequence(args,path)):
            self.argument(a, depth, f'{path}[{i}]', value_checker)

    def name(self, name, path):
        # A string here describes a source name but is NOT an opaque compiler Name.
        self.string(name,path)
        if not name or name.startswith('$trusted'):
            raise InvalidReflectedSyntax(f'{path}: unsupported name representation')

    def literal(self, v, path):
        self.record(v, {'kind','value'}, {'kind','value'}, path)
        k = v['kind']
        if type(k) is not str:
            raise InvalidReflectedSyntax(f'{path}: literal kind must be text')
        if k in ('nat','word64'):
            self.natural(v['value'],path)
            if k == 'word64' and v['value'] >= 2**64:
                raise InvalidReflectedSyntax(f'{path}: Word64 outside range')
        elif k in ('string','name','meta'):
            self.string(v['value'],path)
        elif k == 'char':
            self.string(v['value'],path)
            if len(v['value']) != 1 or 0xd800 <= ord(v['value']) <= 0xdfff:
                raise InvalidReflectedSyntax(f'{path}: invalid Unicode scalar')
        elif k == 'float':
            # Exact IEEE-754 bit payload, not JSON NaN, which is non-canonical.
            if not isinstance(v['value'],str) or len(v['value']) != 16 or any(c not in '0123456789abcdef' for c in v['value']):
                raise InvalidReflectedSyntax(f'{path}: expected 16-digit IEEE bits')
        else:
            raise InvalidReflectedSyntax(f'{path}: unknown literal kind')

    def sort(self, sort, depth, path):
        self.record(sort, {'kind','level'}, {'kind'}, path)
        k=sort['kind']
        if type(k) is not str or k not in KNOWN_SORT:
            raise InvalidReflectedSyntax(f'{path}: unknown sort')
        if k in ('set','prop'):
            if 'level' not in sort: raise InvalidReflectedSyntax(f'{path}: missing level')
            self.term(sort['level'],depth,path+'.level')
            if k == 'prop': self.uncertain = True   # target kernel lacks Prop for now
        elif k in ('lit','propLit','inf'):
            if 'level' not in sort: raise InvalidReflectedSyntax(f'{path}: missing level')
            self.natural(sort['level'],path+'.level')
            if k in ('propLit','inf'): self.uncertain = True
        elif k == 'unknown':
            self.uncertain = True
        if k == 'unknown' and 'level' in sort:
            raise InvalidReflectedSyntax(f'{path}: unexpected level')

    def term(self, t, depth: int, path='term'):
        self.record(t, {'kind','index','name','args','body','visibility','domain',
                        'sort','value','meta','clauses'}, {'kind'}, path)
        k=t['kind']
        if type(k) is not str or k not in KNOWN_TERM:
            raise InvalidReflectedSyntax(f'{path}: unrecognized term')
        if k in ('var','con','def','meta'):
            needed=({'index','args'} if k == 'var' else
                    {'meta','args'} if k == 'meta' else {'name','args'})
            if set(t) != needed | {'kind'}:
                raise InvalidReflectedSyntax(f'{path}: malformed {k}')
            if k == 'var':
                self.natural(t['index'],path+'.index',2**31-1)
                if t['index'] >= depth:
                    raise InvalidReflectedSyntax(f'{path}: escaped #{t["index"]} at depth {depth}')
            elif k == 'meta':
                self.string(t['meta'],path+'.meta')
                self.uncertain = True
            else: self.name(t['name'],path+'.name')
            self.arguments(t['args'],depth,path+'.args',self.term)
        elif k == 'lam':
            if set(t) != {'kind','visibility','name','body'}:
                raise InvalidReflectedSyntax(f'{path}: malformed lambda')
            if t['visibility'] not in ALLOWED_VISIBILITY:
                raise InvalidReflectedSyntax(f'{path}: visibility')
            self.string(t['name'],path+'.name')
            self.term(t['body'],depth+1,path+'.body')
        elif k == 'pi':
            if set(t) != {'kind','name','domain','body'}:
                raise InvalidReflectedSyntax(f'{path}: malformed pi')
            self.string(t['name'],path+'.name')
            self.argument(t['domain'],depth,path+'.domain',self.term)
            self.term(t['body'],depth+1,path+'.body')
        elif k == 'pat-lam':
            if set(t) != {'kind','clauses','args'}:
                raise InvalidReflectedSyntax(f'{path}: malformed pattern lambda')
            for j,c in enumerate(self.sequence(t['clauses'],path+'.clauses')):
                self.clause(c,depth,f'{path}.clauses[{j}]')
            self.arguments(t['args'],depth,path+'.args',self.term)
        elif k == 'sort':
            if set(t) != {'kind','sort'}: raise InvalidReflectedSyntax(f'{path}: malformed sort')
            self.sort(t['sort'],depth,path+'.sort')
        elif k == 'lit':
            if set(t) != {'kind','value'}: raise InvalidReflectedSyntax(f'{path}: malformed literal')
            self.literal(t['value'],path+'.value')
        else:
            if set(t) != {'kind'}: raise InvalidReflectedSyntax(f'{path}: malformed unknown')
            self.uncertain=True

    def pattern(self, p, depth, binders, path):
        self.record(p, {'kind','name','args','index','term','value'}, {'kind'},path)
        k=p['kind']
        if type(k) is not str or k not in KNOWN_PATTERN: raise InvalidReflectedSyntax(f'{path}: unknown pattern')
        if k == 'con':
            if set(p) != {'kind','name','args'}: raise InvalidReflectedSyntax(f'{path}: malformed con pattern')
            self.name(p['name'],path+'.name')
            self.arguments(p['args'],depth,path+'.args',lambda x,d,q:self.pattern(x,d,binders,q))
        elif k == 'dot':
            if set(p) != {'kind','term'}: raise InvalidReflectedSyntax(f'{path}: malformed dot')
            self.term(p['term'],depth,path+'.term')
        elif k in ('var','absurd'):
            if set(p) != {'kind','index'}: raise InvalidReflectedSyntax(f'{path}: malformed {k}')
            self.natural(p['index'],path+'.index',2**31-1)
            if p['index'] >= binders: raise InvalidReflectedSyntax(f'{path}: invalid binder index')
        elif k == 'lit':
            if set(p) != {'kind','value'}: raise InvalidReflectedSyntax(f'{path}: malformed lit pattern')
            self.literal(p['value'],path+'.value')
        elif k == 'proj':
            if set(p) != {'kind','name'}: raise InvalidReflectedSyntax(f'{path}: malformed proj')
            self.name(p['name'],path+'.name')

    def clause(self, c, depth, path):
        self.record(c,{'kind','telescope','patterns','body'},
                    {'kind','telescope','patterns'},path)
        k=c['kind']
        if type(k) is not str or k not in KNOWN_CLAUSE: raise InvalidReflectedSyntax(f'{path}: unknown clause')
        if ('body' in c) != (k == 'clause'):
            raise InvalidReflectedSyntax(f'{path}: absurd clauses must not have bodies')
        tel=self.sequence(c['telescope'],path+'.telescope')
        for i,b in enumerate(tel):
            self.record(b, {'name','type'},{'name','type'}, f'{path}.telescope[{i}]')
            self.string(b['name'],f'{path}.telescope[{i}].name')
            self.argument(b['type'],depth+i,f'{path}.telescope[{i}].type',self.term)
        for i,p in enumerate(self.sequence(c['patterns'],path+'.patterns')):
            self.argument(p,depth+len(tel),f'{path}.patterns[{i}]',
                          lambda x,d,q:self.pattern(x,d,len(tel),q))
        if k == 'clause': self.term(c['body'],depth+len(tel),path+'.body')

def inspect(term: Any, *, fuel=10000) -> Result:
    checker=Inspector(fuel)
    try:
        checker.term(term,0)
    except InvalidReflectedSyntax as exc:
        return Result('REJECTED',str(exc))
    except (WorkBudgetExhausted,RecursionError) as exc:
        return Result('UNKNOWN',str(exc))
    return Result('UNKNOWN' if checker.uncertain else 'OBSERVED_SCOPED',
                  'unresolved reflection construct' if checker.uncertain else '')

def load_canonical(raw: bytes, *, byte_limit=1000000) -> Any:
    if len(raw)>byte_limit: raise InvalidReflectedSyntax('artifact too large')
    try: text=raw.decode('utf-8',errors='strict')
    except UnicodeError as exc: raise InvalidReflectedSyntax('invalid UTF-8') from exc
    def unique(pairs):
        out={}
        for k,v in pairs:
            if k in out: raise InvalidReflectedSyntax(f'duplicate field {k}')
            out[k]=v
        return out
    def bad_const(s): raise InvalidReflectedSyntax(f'nonfinite JSON literal {s}')
    try: obj=json.loads(text,object_pairs_hook=unique,parse_constant=bad_const)
    except (ValueError, RecursionError) as exc:
        raise InvalidReflectedSyntax('invalid JSON syntax') from exc
    canonical=json.dumps(obj,ensure_ascii=False,sort_keys=True,separators=(',',':')).encode('utf-8')
    if raw!=canonical: raise InvalidReflectedSyntax('noncanonical JSON artifact')
    return obj
