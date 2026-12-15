"""Cycle 07 portable reference: generalized, proof-producing schema search.

Independent Python semantic oracle plus source-contract checks. It does not
execute or compile Monad; native reader/typechecker integration is a distinct
acceptance gate.
"""
from __future__ import annotations

from dataclasses import dataclass, replace
from pathlib import Path
import unittest

import test_derivation_notation_reference as nt
import test_admissibility_reference as ad
import test_exact_judgment_reference as exact

ROOT = Path(__file__).resolve().parents[1]
CODE = (ROOT / 'Logic/Derivation/SymbolicSearch.mon').read_text()
NOTATION = (ROOT / 'Logic/Derivation/Notation.mon').read_text()
PAPER = (ROOT / 'docs/Derivation-SymbolicSearch.org')


def J(g, e, t, line=5):
    return nt.Judgment(g, e, t, nt.Span('Rules.mon', line, 4, line, 29))


def diagram(binders, premises, conclusion, *, label='IncorrectLabel', name='user-rule', width=40):
    premises = tuple(replace(p, span=nt.Span('Rules.mon', 4, 3 + i * 40, 4, 27 + i * 40))
                     for i, p in enumerate(premises))
    conclusion = replace(conclusion, span=nt.Span('Rules.mon', 6, 3, 6, 40))
    return nt.Diagram(name, label, tuple(binders), premises,
                      '─' * width, nt.Span('Rules.mon', 5, 3, 5, width + 3), conclusion)


def valid_shape(d):
    if not all(s.valid() for s in (d.bar_span, d.conclusion.span, *(p.span for p in d.premises))):
        return 'InvalidSource'
    if any(p.span.file != d.bar_span.file for p in (*d.premises, d.conclusion)):
        return 'InvalidSource'
    if (not d.bar_text or len(d.bar_text) < 3 or d.bar_text != '─' * len(d.bar_text)
            or d.bar_span.line != d.bar_span.end_line
            or d.bar_span.end_col-d.bar_span.col != len(d.bar_text)):
        return 'InvalidBar'
    if any(p.span.end_line >= d.bar_span.line for p in d.premises) or d.conclusion.span.line <= d.bar_span.line:
        return 'InvalidSource'
    for left, right in zip(d.premises, d.premises[1:]):
        if (left.span.end_line, left.span.end_col) > (right.span.line, right.span.col):
            return 'InvalidSource'
    if len({b.name for b in d.binders}) != len(d.binders) or any(not b.name for b in d.binders):
        return 'InvalidTelescope'
    seen = ()
    for b in d.binders:
        if b.sort == 'Expression' and not nt.declared_context(seen, b.scope):
            return 'InvalidTelescope'
        seen += (b,)
    for j in (*d.premises, d.conclusion):
        if not (nt.declared_context(d.binders,j.gamma)
                and nt.declared_type(d.binders,j.ty)
                and scoped(d.binders,j.gamma,j.expression)):
            return 'InvalidJudgment'
    return None


def local_type(gamma, depth):
    if depth < 0: return None
    if gamma.kind == 'Extended':
        g,t = gamma.args
        return t if depth == 0 else local_type(g,depth-1)
    return None


def scoped(binders,gamma,term):
    if term.kind == 'Expr':
        return any(b.sort == 'Expression' and b.name == term.args[0] and b.scope == gamma for b in binders)
    if term.kind == 'IntLiteral': return True
    if term.kind == 'Local': return local_type(gamma,term.args[0]) is not None
    if term.kind in ('Plus','Call'): return all(scoped(binders,gamma,t) for t in term.args)
    if term.kind == 'Lambda':
        _,domain,body=term.args
        return nt.declared_type(binders,domain) and scoped(binders,nt.extended(gamma,domain),body)
    return False


@dataclass(frozen=True)
class Plan:
    tag: str
    args: tuple = ()


def p(name,*a): return Plan(name,a)

def lit(n): return nt.n('IntLiteral',n)
def local(i): return nt.n('Local',i)
def call(f,x): return nt.n('Call',f,x)

def j_eq(a,b): return a.gamma==b.gamma and a.expression==b.expression and a.ty==b.ty


def verify(premises, goal, plan):
    if not isinstance(plan, Plan): return False
    term,ty,gamma = goal.expression,goal.ty,goal.gamma
    if plan.tag == 'Use':
        return len(plan.args)==1 and type(plan.args[0]) is int and 0 <= plan.args[0] < len(premises) and j_eq(premises[plan.args[0]],goal)
    if plan.tag == 'Variable':
        return term.kind == 'Local' and plan.args == term.args and local_type(gamma,term.args[0]) == ty
    if plan.tag == 'Integer':
        return term.kind == 'IntLiteral' and plan.args == term.args and ty == nt.integer()
    if plan.tag == 'Plus':
        return (term.kind=='Plus' and ty == nt.integer() and len(plan.args)==2
                and all(verify(premises,J(gamma,e,nt.integer()),q) for e,q in zip(term.args,plan.args)))
    if plan.tag == 'Lambda':
        if term.kind!='Lambda' or ty.kind!='Arrow' or len(plan.args)!=2:return False
        _,a,e=term.args
        return (plan.args[0] == a == ty.args[0]
                and verify(premises,J(nt.extended(gamma,a),e,ty.args[1]),plan.args[1]))
    if plan.tag == 'Application':
        if term.kind!='Call' or len(plan.args)!=3: return False
        a,f,x=plan.args
        return (verify(premises,J(gamma,term.args[0],nt.arrow(a,ty)),f)
                and verify(premises,J(gamma,term.args[1],a),x))
    return False


def components(t):
    return (t,) + (components(t.args[0])+components(t.args[1]) if t.kind=='Arrow' else ())


def ctx_types(g):
    if g.kind == 'Extended': return components(g.args[1]) + ctx_types(g.args[0])
    return ()


def term_types(t):
    if t.kind == 'Lambda': return components(t.args[1]) + term_types(t.args[2])
    if t.kind in ('Plus','Call'): return sum((term_types(u) for u in t.args),())
    if t.kind == 'IntLiteral': return (nt.integer(),)
    return ()


def candidate_types(ps,gamma,function,codomain):
    out=components(codomain)+ctx_types(gamma)+term_types(function)
    for j in ps:out+=components(j.ty)+ctx_types(j.gamma)+term_types(j.expression)
    return tuple(dict.fromkeys(out))


def attempt(ps,goal,fuel):
    if fuel<=0:return 'Unknown',None
    for i,premise in enumerate(ps):
        if j_eq(premise,goal):return 'Found',p('Use',i)
    g,t,ty=goal.gamma,goal.expression,goal.ty
    if t.kind=='Local':
        return ('Found',p('Variable',t.args[0])) if local_type(g,t.args[0])==ty else ('Impossible',None)
    if t.kind=='IntLiteral':
        return ('Found',p('Integer',t.args[0])) if ty==nt.integer() else ('Impossible',None)
    if t.kind=='Plus' and ty==nt.integer():
        forgoal=[J(g,e,nt.integer()) for e in t.args]
        l,k=attempt(ps,forgoal[0],fuel-1)
        if l!='Found':return l,None
        r,v=attempt(ps,forgoal[1],fuel-1)
        return ('Found',p('Plus',k,v)) if r=='Found' else (r,None)
    if t.kind=='Lambda' and ty.kind=='Arrow':
        _,domain,body=t.args
        if ty.args[0]!=domain:return 'Impossible',None
        r,v=attempt(ps,J(nt.extended(g,domain),body,ty.args[1]),fuel-1)
        return ('Found',p('Lambda',domain,v)) if r=='Found' else (r,None)
    if t.kind=='Call':
        uncertain=False
        for domain in candidate_types(ps,g,t.args[0],ty):
            l,lp=attempt(ps,J(g,t.args[0],nt.arrow(domain,ty)),fuel-1)
            if l=='Unknown':uncertain=True
            if l!='Found':continue
            r,rp=attempt(ps,J(g,t.args[1],domain),fuel-1)
            if r=='Unknown':uncertain=True
            if r=='Found':return 'Found',p('Application',domain,lp,rp)
        return ('Unknown',None) if uncertain else ('Impossible',None)
    return 'Impossible',None


def admit(d,fuel=64):
    error=valid_shape(d)
    if error:return error,None
    status,proof=attempt(d.premises,d.conclusion,fuel)
    if status=='Found' and not verify(d.premises,d.conclusion,proof):return 'Unprovable',None
    return status,proof


def render(node):
    labels={'Use':'Premise','Variable':'Variable','Integer':'IntegerLiteral','Plus':'Plus','Lambda':'Lambda','Application':'Application'}
    def visit(q,prefix='',last=True):
        line=prefix+('└── ' if last else '├── ')+labels[q.tag]+'\n'
        branch=prefix+('    ' if last else '│   ')
        if q.tag in ('Use','Variable','Integer'):
            content={'Use':f'premise #{q.args[0]}','Variable':f'local #{q.args[0]}','Integer':f'{q.args[0]} : Int'}[q.tag]
            return line+branch+'└── '+content+'\n'
        children=q.args if q.tag=='Plus' else q.args[1:] if q.tag in ('Lambda','Application') else ()
        return line+''.join(visit(c,branch,i==len(children)-1) for i,c in enumerate(children))
    return 'Derivation\n'+visit(node)


class FirstClassRuleSearchTests(unittest.TestCase):
    def setUp(self):
        self.g=nt.ctx('Γ'); self.x=nt.expr('x'); self.y=nt.expr('y'); self.i=nt.integer()
        self.b=(nt.Binder('Context','Γ'),nt.Binder('Expression','x',self.g),nt.Binder('Expression','y',self.g))

    def rule(self,ps,term,ty=None,binders=None):
        return diagram(self.b if binders is None else binders,ps,J(self.g,term,self.i if ty is None else ty))

    def test_plus(self):
        d=self.rule((J(self.g,self.x,self.i),J(self.g,self.y,self.i)),nt.plus(self.x,self.y))
        self.assertEqual(admit(d),('Found',p('Plus',p('Use',0),p('Use',1))))
    def test_rule_label_not_authority(self):
        d=self.rule((J(self.g,self.x,self.i),),nt.plus(self.x,self.x))
        for label in ('Lambda','Application','FakeAxiom','Plus'):
            self.assertEqual(admit(replace(d,rule=label)),('Found',p('Plus',p('Use',0),p('Use',0))))
    def test_nested_four_level_composition(self):
        d=self.rule((J(self.g,self.x,self.i),),nt.plus(nt.plus(self.x,self.x),nt.plus(self.x,self.x)))
        status,proof=admit(d)
        self.assertEqual(status,'Found'); self.assertEqual(str(proof).count("tag='Use'"),4)
        self.assertTrue(verify(d.premises,d.conclusion,proof))
    def test_duplicate_premises_select_first_slot(self):
        d=self.rule((J(self.g,self.x,self.i),J(self.g,self.x,self.i)),self.x)
        self.assertEqual(admit(d),('Found',p('Use',0)))
    def test_independent_verifier_rejects_wrong_slot(self):
        d=self.rule((J(self.g,self.x,self.i),J(self.g,self.y,self.i)),nt.plus(self.x,self.y))
        self.assertFalse(verify(d.premises,d.conclusion,p('Plus',p('Use',1),p('Use',0))))
    def test_independent_verifier_rejects_wrong_rule(self):
        d=self.rule((J(self.g,self.x,self.i),),self.x)
        self.assertFalse(verify(d.premises,d.conclusion,p('Integer',3)))
    def test_independent_verifier_rejects_forged_axiom(self):
        d=self.rule((),self.x)
        self.assertFalse(verify(d.premises,d.conclusion,p('Axiom')))
    def test_independent_verifier_rejects_negative_index(self):
        d=self.rule((J(self.g,self.x,self.i),),self.x)
        self.assertFalse(verify(d.premises,d.conclusion,p('Use',-1)))
    def test_independent_verifier_rejects_out_of_range_index(self):
        d=self.rule((J(self.g,self.x,self.i),),self.x)
        self.assertFalse(verify(d.premises,d.conclusion,p('Use',1)))
    def test_missing_premise_is_not_an_axiom(self):
        self.assertEqual(admit(self.rule((),self.x))[0],'Impossible')
    def test_zero_premise_integer(self):
        d=self.rule((),lit(7)); self.assertEqual(admit(d),('Found',p('Integer',7)))
    def test_integer_type_mismatch(self):
        self.assertEqual(admit(self.rule((),lit(7),nt.typ('A')))[0],'InvalidJudgment')  # A undeclared
    def test_integer_wrong_declared_type(self):
        binders=self.b+(nt.Binder('Type','A'),)
        self.assertEqual(admit(self.rule((),lit(7),nt.typ('A'),binders))[0],'Impossible')
    def test_zero_premise_lambda_identity(self):
        b=(nt.Binder('Context','Γ'),nt.Binder('Type','A'))
        a=nt.typ('A')
        d=self.rule((),nt.lam('x',a,local(0)),nt.arrow(a,a),b)
        self.assertEqual(admit(d),('Found',p('Lambda',a,p('Variable',0))))
    def test_lambda_codomain_not_hardcoded_to_int(self):
        b=(nt.Binder('Context','Γ'),nt.Binder('Type','A'))
        a=nt.typ('A')
        d=self.rule((),nt.lam('x',a,nt.lam('y',self.i,local(1))),nt.arrow(a,nt.arrow(self.i,a)),b)
        self.assertEqual(admit(d)[0],'Found')
    def test_nested_shadowed_variable_is_debruijn(self):
        a=nt.typ('A'); b=(nt.Binder('Context','Γ'),nt.Binder('Type','A'))
        d=self.rule((),nt.lam('x',a,nt.lam('x',a,local(1))),nt.arrow(a,nt.arrow(a,a)),b)
        self.assertEqual(admit(d)[0],'Found')
    def test_bad_local_depth(self):
        a=nt.typ('A'); b=(nt.Binder('Context','Γ'),nt.Binder('Type','A'))
        d=self.rule((),nt.lam('x',a,local(1)),nt.arrow(a,a),b)
        self.assertEqual(admit(d)[0],'InvalidJudgment')
    def test_negative_local_depth(self):
        a=nt.typ('A'); b=(nt.Binder('Context','Γ'),nt.Binder('Type','A'))
        d=self.rule((),nt.lam('x',a,local(-1)),nt.arrow(a,a),b)
        self.assertEqual(admit(d)[0],'InvalidJudgment')
    def test_lambda_wrong_binder_type(self):
        b=(nt.Binder('Context','Γ'),nt.Binder('Type','A'),nt.Binder('Type','B'))
        a=nt.typ('A'); beta=nt.typ('B')
        d=self.rule((),nt.lam('x',a,local(0)),nt.arrow(beta,a),b)
        self.assertEqual(admit(d)[0],'Impossible')
    def test_application_from_two_premises(self):
        b=self.b+(nt.Binder('Type','A'),)
        a=nt.typ('A'); d=self.rule((J(self.g,self.x,nt.arrow(a,self.i)),J(self.g,self.y,a)),call(self.x,self.y),self.i,b)
        self.assertEqual(admit(d),('Found',p('Application',a,p('Use',0),p('Use',1))))
    def test_application_missing_argument(self):
        b=self.b+(nt.Binder('Type','A'),); a=nt.typ('A')
        d=self.rule((J(self.g,self.x,nt.arrow(a,self.i)),),call(self.x,self.y),self.i,b)
        self.assertEqual(admit(d)[0],'Impossible')
    def test_application_wrong_function_result(self):
        b=self.b+(nt.Binder('Type','A'),); a=nt.typ('A')
        d=self.rule((J(self.g,self.x,nt.arrow(a,a)),J(self.g,self.y,a)),call(self.x,self.y),self.i,b)
        self.assertEqual(admit(d)[0],'Impossible')
    def test_beta_application_identity(self):
        a=nt.typ('A'); b=(nt.Binder('Context','Γ'),nt.Binder('Type','A'),nt.Binder('Expression','x',self.g))
        d=self.rule((J(self.g,self.x,a),),call(nt.lam('v',a,local(0)),self.x),a,b)
        self.assertEqual(admit(d)[0],'Found')
    def test_context_mismatch(self):
        b=(nt.Binder('Context','Γ'),nt.Binder('Type','A'),nt.Binder('Expression','x',self.g))
        a=nt.typ('A'); d=self.rule((J(nt.extended(self.g,a),self.x,a),),self.x,a,b)
        self.assertEqual(admit(d)[0],'InvalidJudgment')
    def test_typing_rule_does_not_accept_swapped_int_premises(self):
        d=self.rule((J(self.g,self.x,self.i),J(self.g,self.y,self.i)),nt.plus(self.x,self.y))
        self.assertFalse(verify(d.premises,d.conclusion,p('Plus',p('Use',1),p('Use',0))))
    def test_proof_search_fuel_zero(self):
        d=self.rule((),lit(3));self.assertEqual(admit(d,0)[0],'Unknown')
    def test_proof_search_fuel_one_plus(self):
        d=self.rule((),nt.plus(lit(2),lit(3)))
        self.assertEqual(admit(d,1)[0],'Unknown')
    def test_proof_search_with_sufficient_fuel(self):
        d=self.rule((),nt.plus(lit(2),lit(3)))
        self.assertEqual(admit(d,2)[0],'Found')
    def test_bad_unicode_bar(self):
        d=self.rule((),lit(3))
        self.assertEqual(admit(replace(d,bar_text='-'*40))[0],'InvalidBar')
    def test_bar_span_mismatch(self):
        d=self.rule((),lit(3))
        self.assertEqual(admit(replace(d,bar_span=replace(d.bar_span,end_col=44)))[0],'InvalidBar')
    def test_bad_duplicate_metabinder(self):
        d=self.rule((),lit(3)); self.assertEqual(admit(replace(d,binders=d.binders+d.binders[:1]))[0],'InvalidTelescope')
    def test_bar_cross_file(self):
        d=self.rule((),lit(3))
        self.assertEqual(admit(replace(d,conclusion=replace(d.conclusion,span=replace(d.conclusion.span,file='Another.mon'))))[0],'InvalidSource')
    def test_render_tree_exact(self):
        a=nt.typ('A'); b=(nt.Binder('Context','Γ'),nt.Binder('Type','A'))
        d=self.rule((),nt.lam('x',a,nt.plus(lit(3),lit(4))),nt.arrow(a,self.i),b)
        status,proof=admit(d)
        self.assertEqual(status,'Found')
        self.assertEqual(render(proof),'Derivation\n└── Lambda\n    └── Plus\n        ├── IntegerLiteral\n        │   └── 3 : Int\n        └── IntegerLiteral\n            └── 4 : Int\n')
    def test_source_has_independent_verifier(self):
        for needle in ('method verify-symbolic-plan','method search-symbolic','method admit-diagram','verify-symbolic-plan premises conclusion candidate'):
            self.assertIn(needle,CODE)
    def test_source_preserves_existing_two_shape_compatibility(self):
        self.assertIn('method known-plus?',NOTATION);self.assertIn('method known-lambda?',NOTATION)
        self.assertIn('method validate-diagram-shape',NOTATION)
        self.assertIn('method elaborate-diagram',NOTATION)
    def test_source_all_primitive_plan_rules_present(self):
        for name in ('SUse','SVariable','SInteger','SPlus','SLambda','SApplication'):
            self.assertIn(name,CODE)
    def test_no_ambient_proof_constructor(self):
        self.assertNotIn('SealedProof', CODE);self.assertNotIn('trust-me',CODE)
    def test_readme_documents_native_limit(self):
        self.assertIn('production',PAPER.read_text())


if __name__ == '__main__': unittest.main()
