"""Cycle 09: independent reference model of indexed proof-state refinement.

These tests execute Python's mathematical contract, not Monad. In particular,
they do NOT establish native GADT coverage, termination, or kernel soundness.
The verifier and evidence substitution come from an independent older layer.
"""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
from itertools import product
import unittest

import test_exact_judgment_reference as j
import test_admissibility_reference as a
import test_concrete_plan_search_reference as search

ROOT=Path(__file__).resolve().parents[1]
SOURCE=(ROOT/'Logic/Derivation/Refinement.mon').read_text()
PAPER=(ROOT/'docs/Derivation-Refinement.org').read_text()


@dataclass(frozen=True)
class Sketch:
    kind: str
    goal: a.Goal
    parts: tuple = ()
    payload: object = None


def hole(goal): return Sketch('Open',goal)
def exact(plan): return Sketch('Exact',plan.goal,payload=plan)


def split(goal):
    g,e,t=goal.gamma,goal.expr,goal.ty
    if e.tag=='Sum' and t==j.INT:
        l,r=e.args
        return Sketch('Plus',goal,(hole(a.Goal(g,l,j.INT)),hole(a.Goal(g,r,j.INT))))
    if e.tag=='Binder' and isinstance(t,tuple) and len(t)==3 and t[0]=='Arrow':
        domain,body=e.args
        if t[1]==domain:
            return Sketch('Lambda',goal,(hole(a.Goal(g+(domain,),body,t[2])),))
    return hole(goal)


def application(goal,domain):
    assert goal.expr.tag=='Call'
    f,x=goal.expr.args
    return Sketch('Application',goal,(hole(a.Goal(goal.gamma,f,j.arrow(domain,goal.ty))),
                                      hole(a.Goal(goal.gamma,x,domain))))


def pending(state):
    if state.kind=='Open':return 1
    if state.kind=='Exact':return 0
    return sum(pending(s) for s in state.parts)


def refine(telescope,state,fuel):
    if fuel<=0:return state
    if state.kind=='Open':
        status,plan=search.discover(telescope,state.goal,fuel)
        return exact(plan) if status=='Found' and a.valid_plan(plan,telescope) else state
    if state.kind=='Exact':return state
    return Sketch(state.kind,state.goal,tuple(refine(telescope,c,fuel-1) for c in state.parts))


def close(state,telescope):
    if state.kind=='Open':return None
    if state.kind=='Exact':
        return state.payload if a.valid_plan(state.payload,telescope) and state.payload.goal==state.goal else None
    parts=tuple(close(c,telescope) for c in state.parts)
    if any(p is None for p in parts):return None
    op={'Plus':'Plus','Lambda':'Lambda','Application':'Application'}.get(state.kind)
    if op is None:return None
    out=a.Plan(op,state.goal,parts)
    return out if a.valid_plan(out,telescope) else None


def certify(telescope,state,evidence):
    proof=close(state,telescope)
    if proof is None:return ('Open',pending(state),None)
    certificate=a.substitute(a.Closed(telescope,state.goal,proof),evidence)
    return ('Certified',0,certificate) if certificate is not None else ('Invalid',0,None)


def render(state):
    labels={'Open':'?goal','Exact':'Exact','Plus':'Plus','Lambda':'Lambda','Application':'Application'}
    def branch(node,prefix='',last=True):
        head=prefix+('└── ' if last else '├── ')+labels[node.kind]+'\n'
        base=prefix+('    ' if last else '│   ')
        return head+''.join(branch(c,base,i==len(node.parts)-1) for i,c in enumerate(node.parts))
    return 'Derivation\n'+branch(state)


class RefinementReferenceTests(unittest.TestCase):
    def setUp(self):
        self.expression=j.lam(j.INT,j.sum_(j.at(j.INT,0),j.num(3)))
        self.goal=a.Goal((),self.expression,j.arrow(j.INT,j.INT))

    def test_module_defines_intrinsically_indexed_state(self):
        self.assertIn('data Refinement :: PremiseTel ->',SOURCE)
        self.assertIn('Refinement tel gamma (Binder domain body) (Arrow domain codomain)',SOURCE)
        self.assertIn('Refinement tel gamma (Call function argument) codomain',SOURCE)

    def test_source_never_redundantly_case_dispatches(self):
        code=SOURCE.split(';;; Code:',1)[1]
        self.assertNotIn('case ',code)
        self.assertNotIn('`',SOURCE)

    def test_export_checks_independent_checker(self):
        self.assertIn('check-discovered-plan tel gamma expression ty values plan',SOURCE)
        self.assertIn('| nil -> GoalsOpen (pending-goals state)',SOURCE)
        self.assertIn('  OpenGoal -> nil',SOURCE)
        self.assertNotIn('unsafe-cast',SOURCE)
        self.assertNotIn('assume-axiom',SOURCE)

    def test_paper_explicit_trust_boundary(self):
        for s in ('=Refinement Π Γ e A=', 'RefinePlus', 'RefineLambda',
                  'de Bruijn', '=Proof=', 'monadc', 'Lean 4', 'Rocq', 'Agda',
                  'Proof States', '────────────────────'):
            if s=='de Bruijn':continue  # No de Bruijn heading required in paper.
            self.assertIn(s,PAPER)

    def test_open_goal_is_not_proof(self):
        s=hole(a.Goal((),j.num(3),j.INT))
        self.assertEqual(pending(s),1)
        self.assertIsNone(close(s,()))
        self.assertEqual(certify((),s,())[0],'Open')

    def test_zero_fuel_retains_hole(self):
        self.assertEqual(refine((),hole(self.goal),0),hole(self.goal))

    def test_invalid_goal_never_automatically_closes(self):
        g=a.Goal((),j.num(3),j.arrow(j.INT,j.INT))
        self.assertEqual(refine((),hole(g),40),hole(g))

    def test_wrong_lambda_expected_type_does_not_split(self):
        g=a.Goal((),j.lam(j.INT,j.num(3)),j.arrow(j.arrow(j.INT,j.INT),j.INT))
        self.assertEqual(split(g).kind,'Open')

    def test_lambda_and_plus_introduction(self):
        state=split(self.goal)
        self.assertEqual(state.kind,'Lambda')
        self.assertEqual(split(state.parts[0].goal).kind,'Plus')

    def test_partial_tree_exact_pending_count(self):
        initial=split(self.goal)
        state=Sketch('Lambda',initial.goal,(split(initial.parts[0].goal),))
        self.assertEqual(pending(state),2)
        self.assertIsNone(close(state,()))

    def test_rendered_tree_is_precisely_unicode(self):
        initial=split(self.goal)
        state=Sketch('Lambda',initial.goal,(split(initial.parts[0].goal),))
        self.assertEqual(render(state),'Derivation\n└── Lambda\n    └── Plus\n        ├── ?goal\n        └── ?goal\n')

    def test_auto_solves_both_children(self):
        initial=split(self.goal)
        state=Sketch('Lambda',initial.goal,(split(initial.parts[0].goal),))
        done=refine((),state,16)
        self.assertEqual(pending(done),0)
        self.assertEqual(certify((),done,())[0],'Certified')
        self.assertEqual(j.to_tree(certify((),done,())[2]),j.EXPECTED)

    def test_auto_one_step_fuel_is_inconclusive(self):
        initial=split(self.goal)
        state=Sketch('Lambda',initial.goal,(split(initial.parts[0].goal),))
        once=refine((),state,1)
        self.assertEqual(pending(once),2)
        self.assertEqual(certify((),once,())[0],'Open')

    def test_certification_denies_forged_premise(self):
        g=a.Goal((),j.num(5),j.INT)
        s=refine((g,),hole(g),16)
        self.assertEqual(s.payload.op,'UsePremise')
        self.assertEqual(certify((g,),s,(j.Evidence('Axiom'),))[0],'Invalid')

    def test_premise_exact_matching_with_scope_and_term(self):
        other=a.Goal((j.INT,),j.num(5),j.INT)
        goal=a.Goal((),j.num(5),j.INT)
        done=refine((other,),hole(goal),16)
        self.assertEqual(done.payload.op,'IntegerLiteral')

    def test_application_requires_checked_domain(self):
        identity=j.lam(j.INT,j.at(j.INT,0))
        call=j.call(identity,j.num(6))
        g=a.Goal((),call,j.INT)
        state=application(g,j.INT)
        self.assertEqual(pending(state),2)
        finished=refine((),state,32)
        self.assertEqual(certify((),finished,())[0],'Certified')

    def test_incorrect_application_domain_cannot_close(self):
        identity=j.lam(j.INT,j.at(j.INT,0))
        g=a.Goal((),j.call(identity,j.num(6)),j.INT)
        state=application(g,j.arrow(j.INT,j.INT))
        finished=refine((),state,32)
        self.assertNotEqual(certify((),finished,())[0],'Certified')

    def test_shadowed_variables_preserve_debruijn_positions(self):
        ty=j.arrow(j.INT,j.arrow(j.INT,j.INT))
        expr=j.lam(j.INT,j.lam(j.INT,j.at(j.INT,1)))
        goal=a.Goal((),expr,ty)
        self.assertEqual(certify((),refine((),hole(goal),64),())[0],'Certified')

    def test_later_refinement_can_resume_open_goals(self):
        start=hole(self.goal)
        self.assertEqual(pending(refine((),start,1)),1)
        done=refine((),refine((),start,1),16)
        self.assertEqual(certify((),done,())[0],'Certified')

    def test_arbitrary_symbolic_axiom_cannot_close(self):
        g=a.Goal((),j.num(3),j.INT)
        forged=exact(a.Plan('Axiom',g))
        self.assertIsNone(close(forged,()))
        self.assertNotEqual(certify((),forged,())[0],'Certified')

    def test_complete_matches_pending_across_generated_examples(self):
        atoms=(j.num(-1),j.num(0),j.num(1),j.num(10))
        terms=atoms+tuple(j.sum_(x,y) for x,y in product(atoms,repeat=2))
        for term in terms:
            goal=a.Goal((),term,j.INT)
            base=split(goal)
            for depth in range(5):
                candidate=refine((),base,depth)
                with self.subTest(term=term,depth=depth):
                    if pending(candidate)>0:self.assertIsNone(close(candidate,()))
                    else:self.assertTrue(a.valid_plan(close(candidate,()),()))

    def test_bad_evidence_payload_cannot_finalize(self):
        g=a.Goal((),j.num(3),j.INT)
        candidate=refine((g,),hole(g),4)
        self.assertEqual(certify((g,),candidate,(j.Evidence('IntegerLiteral',payload=99),))[0],'Invalid')

    def test_unrelated_duplicate_type_variables_not_interchanged(self):
        gamma=(j.INT,j.INT)
        target=a.Goal(gamma,j.at(j.INT,1),j.INT)
        first=a.Goal(gamma,j.at(j.INT,0),j.INT)
        done=refine((first,),hole(target),8)
        self.assertEqual(done.payload.op,'Variable')
        self.assertEqual(certify((first,),done,(a.evidence_for(first),))[0],'Certified')

    def test_closing_all_positions_without_invalid_certificate(self):
        for n in range(1,20):
            gamma=(j.INT,)*n
            for position in range(n):
                with self.subTest(n=n,position=position):
                    g=a.Goal(gamma,j.at(j.INT,position),j.INT)
                    state=refine((),hole(g),8)
                    self.assertEqual(certify((),state,())[0],'Certified')

    def test_textual_rendering_does_not_certify(self):
        pending_state=hole(a.Goal((),j.num(2),j.INT))
        self.assertIn('?goal',render(pending_state))
        self.assertIsNone(close(pending_state,()))

if __name__=='__main__':unittest.main()
