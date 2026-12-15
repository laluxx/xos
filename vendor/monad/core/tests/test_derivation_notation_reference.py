"""Independent reference for the Cycle 06 Monad inference-bar frontend.

This is NOT a parser for the production Monad runtime. Tests model the
source-located symbolic AST and its conservative Plus/Lambda elaboration,
then independently use Cycle 05's admissibility oracle to check certificates.
"""
from __future__ import annotations

from dataclasses import dataclass, replace
from pathlib import Path
import itertools
import unittest

import test_admissibility_reference as a
import test_exact_judgment_reference as j

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / 'Logic/Derivation/Notation.mon').read_text()
PAPER = (ROOT / 'docs/Derivation-Notation.org').read_text()


@dataclass(frozen=True)
class Span:
    file: str
    line: int
    col: int
    end_line: int
    end_col: int

    def valid(self):
        return bool(self.file) and self.line > 0 and self.col > 0 and (self.line, self.col) <= (self.end_line, self.end_col)


@dataclass(frozen=True)
class Node:
    kind: str
    args: tuple = ()


def n(kind, *args): return Node(kind, args)
def ctx(s): return n('Context', s)
def extended(g, a): return n('Extended', g, a)
def integer(): return n('Int')
def typ(s): return n('Type', s)
def arrow(a,b): return n('Arrow', a,b)
def expr(s): return n('Expr', s)
def plus(a,b): return n('Plus', a,b)
def lam(s,a,b): return n('Lambda', s,a,b)


@dataclass(frozen=True)
class Binder:
    sort: str
    name: str
    scope: Node | None = None


@dataclass(frozen=True)
class Judgment:
    gamma: Node
    expression: Node
    ty: Node
    span: Span


@dataclass(frozen=True)
class Diagram:
    name: str
    rule: str
    binders: tuple[Binder, ...]
    premises: tuple[Judgment, ...]
    bar_text: str
    bar_span: Span
    conclusion: Judgment


def plus_fixture(*, rename=('Γ','e₁','e₂'), file='Rules.mon', line=4, bar_length=38):
    gamma,left,right=rename
    return Diagram('plus','Plus',
                   (Binder('Context',gamma),Binder('Expression',left,ctx(gamma)),Binder('Expression',right,ctx(gamma))),
                   (Judgment(ctx(gamma),expr(left),integer(),Span(file,line,6,line,20)),
                    Judgment(ctx(gamma),expr(right),integer(),Span(file,line,25,line,39))),
                   '─'*bar_length,Span(file,line+1,3,line+1,3+bar_length),
                   Judgment(ctx(gamma),plus(expr(left),expr(right)),integer(),Span(file,line+2,11,line+2,34)))


def lambda_fixture(*, rename=('Γ','A','body'), file='Rules.mon'):
    gamma,domain,body=rename
    e=extended(ctx(gamma),typ(domain))
    return Diagram('lambda','Lambda',
                   (Binder('Context',gamma),Binder('Type',domain),Binder('Expression',body,e)),
                   (Judgment(e,expr(body),integer(),Span(file,12,8,12,32)),),
                   '─'*38,Span(file,13,3,13,41),
                   Judgment(ctx(gamma),lam('x',typ(domain),expr(body)),arrow(typ(domain),integer()),Span(file,14,10,14,47)))


def declared_context(binders, node):
    if node.kind == 'Context': return any(b.sort=='Context' and b.name==node.args[0] for b in binders)
    if node.kind == 'Extended': return declared_context(binders,node.args[0]) and declared_type(binders,node.args[1])
    return False


def declared_type(binders, node):
    if node.kind == 'Int': return True
    if node.kind == 'Type': return any(b.sort=='Type' and b.name==node.args[0] for b in binders)
    if node.kind == 'Arrow': return all(declared_type(binders,t) for t in node.args)
    return False


def valid_expression(binders,gamma,node):
    if node.kind == 'Expr':
        return any(b.sort=='Expression' and b.name==node.args[0] and b.scope == gamma for b in binders)
    if node.kind == 'Plus': return all(valid_expression(binders,gamma,t) for t in node.args)
    if node.kind == 'Lambda':
        _,domain,body=node.args
        return declared_type(binders,domain) and valid_expression(binders,extended(gamma,domain),body)
    return False


def check(d):
    """Fail closed: geometry, binders, judgments, then exact rule matching."""
    bar=d.bar_span
    if not all(s.valid() for s in (bar,d.conclusion.span,*[p.span for p in d.premises])):
        return 'InvalidSource'
    if any(p.span.file != bar.file for p in (*d.premises,d.conclusion)):
        return 'InvalidSource'
    if (len(d.bar_text)<3 or d.bar_text != '─'*len(d.bar_text)
            or bar.line != bar.end_line or bar.end_col-bar.col != len(d.bar_text)):
        return 'InvalidBar'
    if any(p.span.end_line>=bar.line for p in d.premises) or d.conclusion.span.line<=bar.line:
        return 'InvalidSource'
    if any((x.end_line,x.end_col)>(y.line,y.col)
           for x,y in zip([p.span for p in d.premises],[p.span for p in d.premises][1:])):
        return 'InvalidSource'
    if len({b.name for b in d.binders}) != len(d.binders) or any(not b.name for b in d.binders):
        return 'InvalidTelescope'
    seen=()
    for binder in d.binders:
        if binder.sort not in {'Context','Type','Expression'}: return 'InvalidTelescope'
        if binder.sort=='Expression' and not declared_context(seen,binder.scope):
            return 'InvalidTelescope'
        seen+=(binder,)
    for goal in (*d.premises,d.conclusion):
        if not (declared_context(d.binders,goal.gamma) and declared_type(d.binders,goal.ty)
                and valid_expression(d.binders,goal.gamma,goal.expression)):
            return 'InvalidJudgment'
    b=d.binders; ps=d.premises; c=d.conclusion
    if d.rule=='Plus' and len(b)==3 and len(ps)==2:
        g,x,y=b
        if (g.sort=='Context' and x.sort==y.sort=='Expression'
                and x.scope==y.scope==ctx(g.name)
                and ps[0].gamma==ps[1].gamma==c.gamma==ctx(g.name)
                and ps[0].ty==ps[1].ty==c.ty==integer()
                and ps[0].expression==expr(x.name) and ps[1].expression==expr(y.name)
                and c.expression==plus(expr(x.name),expr(y.name))):
            return None
    if d.rule=='Lambda' and len(b)==3 and len(ps)==1:
        g,a0,body=b
        if (g.sort=='Context' and a0.sort=='Type' and body.sort=='Expression'
                and body.scope==extended(ctx(g.name),typ(a0.name))
                and ps[0].gamma==body.scope and ps[0].expression==expr(body.name)
                and ps[0].ty==integer() and c.gamma==ctx(g.name)
                and c.ty==arrow(typ(a0.name),integer())
                and c.expression.kind=='Lambda'
                and c.expression.args[1:]==(typ(a0.name),expr(body.name))):
            return None
    return 'UnadmittedRule'


def canonical(d):
    """Normalized Unicode presentation; preservation of source is separate."""
    if check(d) is not None: return None
    f=a.j  # avoid trusting diagram labels as evidence
    if d.rule=='Plus':
        p1,p2='Γ ⊢ e₁ : Int','Γ ⊢ e₂ : Int'
        conclusion='Γ ⊢ e₁ + e₂ : Int'
        pre=p1+'     '+p2
        rule='Plus'
    else:
        pre='Γ ▷ A ⊢ body : Int'; conclusion='Γ ⊢ λx : A. body : A → Int'; rule='Lambda'
    width=max(40,len(pre),len(conclusion))
    return (f'schema {d.name} where\n'+pre.center(width).rstrip()+'\n'
            +'─'*width+'  '+rule+'\n'+conclusion.center(width).rstrip())


class NotationTests(unittest.TestCase):
    def test_plus(self): self.assertIsNone(check(plus_fixture()))
    def test_lambda(self): self.assertIsNone(check(lambda_fixture()))

    def test_alpha_renaming(self):
        for names in [('Δ','p','q'),('Σ','a','b'),('Ω','lhs','rhs')]:
            self.assertIsNone(check(plus_fixture(rename=names)))
        self.assertIsNone(check(lambda_fixture(rename=('Δ','τ','expr'))))

    def test_source_file_and_line_offset(self):
        for filename in ['A.mon','Ω/Rules.mon','A/a.org']:
            self.assertIsNone(check(plus_fixture(file=filename,line=17)))

    def test_rule_widths(self):
        for width in [3,4,16,38,40,128]:
            self.assertIsNone(check(plus_fixture(bar_length=width)))

    def test_reject_ascii_bar(self): self.assertEqual(check(replace(plus_fixture(),bar_text='-'*38)),'InvalidBar')
    def test_reject_mixed_bar(self): self.assertEqual(check(replace(plus_fixture(),bar_text='─'*19+'-'+'─'*18)),'InvalidBar')
    def test_reject_empty_bar(self): self.assertEqual(check(replace(plus_fixture(),bar_text='')),'InvalidBar')
    def test_reject_short_bar(self): self.assertEqual(check(replace(plus_fixture(),bar_text='──')),'InvalidBar')
    def test_reject_bar_width_span_mismatch(self):
        d=plus_fixture(); self.assertEqual(check(replace(d,bar_span=replace(d.bar_span,end_col=40))),'InvalidBar')
    def test_reject_multiline_bar(self):
        d=plus_fixture(); self.assertEqual(check(replace(d,bar_span=replace(d.bar_span,end_line=6))),'InvalidBar')
    def test_reject_cross_file(self):
        d=plus_fixture(); self.assertEqual(check(replace(d,conclusion=replace(d.conclusion,span=replace(d.conclusion.span,file='other.mon')))),'InvalidSource')
    def test_reject_premise_after_bar(self):
        d=plus_fixture(); p=replace(d.premises[0],span=replace(d.premises[0].span,line=9,end_line=9));
        self.assertEqual(check(replace(d,premises=(p,d.premises[1]))),'InvalidSource')
    def test_reject_conclusion_before_bar(self):
        d=plus_fixture(); c=replace(d.conclusion,span=replace(d.conclusion.span,line=3,end_line=3));
        self.assertEqual(check(replace(d,conclusion=c)),'InvalidSource')
    def test_reject_overlapping_premises(self):
        d=plus_fixture(); p=replace(d.premises[0],span=replace(d.premises[0].span,end_col=32));
        self.assertEqual(check(replace(d,premises=(p,d.premises[1]))),'InvalidSource')
    def test_reject_duplicate_binder(self):
        d=plus_fixture(); b=(d.binders[0],d.binders[1],replace(d.binders[2],name='e₁'))
        self.assertEqual(check(replace(d,binders=b)),'InvalidTelescope')
    def test_reject_missing_context_binder(self):
        d=plus_fixture(); self.assertEqual(check(replace(d,binders=d.binders[1:])),'InvalidTelescope')
    def test_reject_forward_context_reference(self):
        d=plus_fixture(); self.assertEqual(check(replace(d,binders=(d.binders[1],d.binders[0],d.binders[2]))),'InvalidTelescope')
    def test_reject_wrong_expression_sort(self):
        d=plus_fixture(); b=d.binders[:1]+(Binder('Type','e₁'),)+d.binders[2:]
        self.assertEqual(check(replace(d,binders=b)),'InvalidJudgment')
    def test_reject_unbound_expression(self):
        d=plus_fixture(); c=replace(d.conclusion,expression=plus(expr('e₁'),expr('free')))
        self.assertEqual(check(replace(d,conclusion=c)),'InvalidJudgment')
    def test_reject_unsupported_rule(self):
        d=plus_fixture(); self.assertEqual(check(replace(d,rule='UnsafeAxiom')),'UnadmittedRule')
    def test_reject_swapped_premises(self):
        d=plus_fixture(); p,q=d.premises
        # Source order kept; semantic values swapped without changing spans.
        sw=(replace(q,span=p.span),replace(p,span=q.span))
        self.assertEqual(check(replace(d,premises=sw)),'UnadmittedRule')
    def test_reject_missing_premise(self):
        d=plus_fixture(); self.assertEqual(check(replace(d,premises=d.premises[:1])),'UnadmittedRule')
    def test_reject_wrong_plus_conclusion(self):
        d=plus_fixture(); c=replace(d.conclusion,expression=plus(expr('e₂'),expr('e₁')))
        self.assertEqual(check(replace(d,conclusion=c)),'UnadmittedRule')
    def test_reject_wrong_plus_conclusion_type(self):
        d=plus_fixture(); c=replace(d.conclusion,ty=arrow(integer(),integer()))
        self.assertEqual(check(replace(d,conclusion=c)),'UnadmittedRule')
    def test_reject_wrong_lambda_context(self):
        d=lambda_fixture(); p=d.premises[0]; ps=(replace(p,gamma=ctx('Γ')),)
        self.assertEqual(check(replace(d,premises=ps)),'InvalidJudgment')
    def test_reject_wrong_lambda_type(self):
        d=lambda_fixture(); c=replace(d.conclusion,ty=arrow(integer(),integer()))
        self.assertEqual(check(replace(d,conclusion=c)),'UnadmittedRule')
    def test_reject_wrong_lambda_body(self):
        d=lambda_fixture(); c=replace(d.conclusion,expression=lam('x',typ('A'),expr('unknown')))
        self.assertEqual(check(replace(d,conclusion=c)),'InvalidJudgment')
    def test_accept_lambda_alpha_bound_name(self):
        d=lambda_fixture(); c=replace(d.conclusion,expression=lam('t',typ('A'),expr('body')))
        self.assertIsNone(check(replace(d,conclusion=c)))
    def test_centered_unicode_presentation(self):
        diagram=canonical(plus_fixture()); self.assertIsNotNone(diagram)
        a0,b,c=diagram.splitlines()[1:]
        self.assertTrue(b.startswith('─'*40)); self.assertIn('Γ ⊢ e₁',a0); self.assertIn('Γ ⊢ e₁ + e₂',c)
        self.assertEqual(len(b.split('  Plus')[0]),max(40,len(a0),len(c)))
    def test_untrusted_name_does_not_change_rule(self):
        d=replace(plus_fixture(),name='I swear this is true')
        self.assertIsNone(check(d))
        self.assertIn('Plus',canonical(d))

    def test_accepted_plus_instantiation_independently_checked(self):
        self.assertIsNone(check(plus_fixture()))
        x,y=j.num(1),j.num(3)
        lhs=a.Goal((),x,j.INT);rhs=a.Goal((),y,j.INT)
        ev=a.instantiate_family(a.plus_family(), [('Context',()),('Expression',x),('Expression',y)],
                 (a.evidence_for(lhs),a.evidence_for(rhs)))
        self.assertIsNotNone(ev)
        self.assertTrue(j.verify((),j.sum_(x,y),j.INT,ev))

    def test_accepted_lambda_instantiation_independently_checked(self):
        self.assertIsNone(check(lambda_fixture()))
        term=j.sum_(j.at(j.INT,0),j.num(3)); premise=a.Goal((j.INT,),term,j.INT)
        ev=a.instantiate_family(a.lambda_family(), [('Context',()),('Type',j.INT),('Expression',term)],
                 (a.evidence_for(premise),))
        self.assertIsNotNone(ev)
        self.assertTrue(j.verify((),j.lam(j.INT,term),j.arrow(j.INT,j.INT),ev))
        self.assertEqual(j.to_tree(ev),j.EXPECTED)

    def test_source_owns_semantics(self):
        for text in ['data RuleDiagram','data NotationResult','method valid-diagram-geometry?',
                     'method well-scoped-term?', 'method elaborate-diagram',
                     'method known-plus?', 'method known-lambda?',
                     'plus-family','lambda-family', 'source-span', 'canonical-diagram']:
            self.assertIn(text,SOURCE)
        self.assertNotIn('unsafeCoerce',SOURCE)
        self.assertNotIn('AssumeProof',SOURCE)

    def test_source_contract_marks_native_limit(self):
        for phrase in ['not a new kernel rule','does NOT cause the production reader',
                       'No promotion into ambient sealed =Proof=',
                       'constructive', 'source spans']:
            self.assertIn(phrase,SOURCE)

    def test_org_paper_documents_scope_and_diagnostics(self):
        for phrase in ['InvalidBar','InvalidTelescope','InvalidJudgment','UnadmittedRule',
                       'Syntax.Reader','SchemaFamily','Γ ▷ A','reader-block','production']:
            self.assertIn(phrase,PAPER)


if __name__=='__main__': unittest.main()
