"""Cycle 22 differential and adversarial executable specifications."""
from __future__ import annotations
import ast
import json
import random
import unittest
from pathlib import Path
from unittest.mock import patch

import scoped_kernel_reference as sc
import kernel_artifact_reference as ka
import independent_kernel_reference as independent
import dual_kernel_reference as dual


def artifact(term, goal):
    return ka.canonical_bytes(term, goal)


def altered(blob, **values):
    decoded = json.loads(blob)
    decoded.update(values)
    return json.dumps(decoded,sort_keys=True,separators=(',',':'),ensure_ascii=True).encode('utf-8')


def both(t, ty, outcome='REFERENCE_CHECKED'):
    wire = artifact(t, ty)
    a = ka.review(wire)
    b = independent.review(wire)
    if a.status != outcome or b.status != outcome:
        raise AssertionError((t, ty, a, b))
    return dual.compare(wire)


class PositiveJudgments(unittest.TestCase):
    def test_unit(self):
        self.assertEqual(both(sc.Star(),sc.Unit()).status,'AGREED_REFERENCE_CHECKED')
    def test_universe_level(self):
        both(sc.Unit(),sc.Sort(0))
    def test_universe_successor(self):
        both(sc.Sort(0),sc.Sort(1))
    def test_universe_two(self):
        both(sc.Sort(1),sc.Sort(2))
    def test_pi_type(self):
        both(sc.Pi(sc.Unit(),sc.Unit()),sc.Sort(0))
    def test_sigma_type(self):
        both(sc.Sigma(sc.Unit(),sc.Unit()),sc.Sort(0))
    def test_simple_identity(self):
        both(sc.Lam(sc.Unit(),sc.Var(0)),sc.Pi(sc.Unit(),sc.Unit()))
    def test_polymorphic_dependent_identity(self):
        both(sc.Lam(sc.Sort(0),sc.Lam(sc.Var(0),sc.Var(0))),
             sc.Pi(sc.Sort(0),sc.Pi(sc.Var(0),sc.Var(1))))
    def test_beta(self):
        both(sc.App(sc.Lam(sc.Unit(),sc.Var(0)),sc.Star()),sc.Unit())
    def test_zeta(self):
        both(sc.Let(sc.Unit(),sc.Star(),sc.Var(0)),sc.Unit())
    def test_nested_beta(self):
        both(sc.App(sc.App(sc.Lam(sc.Unit(),sc.Lam(sc.Unit(),sc.Var(1))),
                           sc.Star()),sc.Star()),sc.Unit())
    def test_annotation(self):
        both(sc.Ann(sc.Star(),sc.Unit()),sc.Unit())
    def test_sigma_pair(self):
        both(sc.Pair(sc.Star(),sc.Star(),sc.Sigma(sc.Unit(),sc.Unit())),
             sc.Sigma(sc.Unit(),sc.Unit()))
    def test_sigma_fst(self):
        both(sc.Fst(sc.Pair(sc.Star(),sc.Star(),sc.Sigma(sc.Unit(),sc.Unit()))),sc.Unit())
    def test_sigma_snd(self):
        both(sc.Snd(sc.Pair(sc.Unit(),sc.Star(),sc.Sigma(sc.Sort(0),sc.Var(0)))),sc.Unit())
    def test_identity_type(self):
        both(sc.Id(sc.Unit(),sc.Star(),sc.Star()),sc.Sort(0))
    def test_reflexivity(self):
        both(sc.Refl(sc.Unit(),sc.Star()),sc.Id(sc.Unit(),sc.Star(),sc.Star()))
    def test_j_on_refl(self):
        both(sc.J(sc.Unit(),sc.Star(),sc.Unit(),sc.Star(),sc.Star(),sc.Refl(sc.Unit(),sc.Star())),sc.Unit())
    def test_j_proof_relevant_motive(self):
        p_ty=sc.Id(sc.Unit(),sc.Star(),sc.Var(1))
        motive=sc.Id(p_ty,sc.Var(0),sc.Var(0))
        base=sc.Refl(sc.Id(sc.Unit(),sc.Star(),sc.Star()),sc.Refl(sc.Unit(),sc.Star()))
        both(sc.J(sc.Unit(),sc.Star(),motive,base,sc.Star(),sc.Refl(sc.Unit(),sc.Star())),
             sc.Id(sc.Id(sc.Unit(),sc.Star(),sc.Star()),sc.Refl(sc.Unit(),sc.Star()),
                   sc.Refl(sc.Unit(),sc.Star())))
    def test_let_annotated_universe(self):
        both(sc.Let(sc.Sort(0),sc.Unit(),sc.Var(0)),sc.Sort(0))


class NegativeJudgments(unittest.TestCase):
    def test_type_in_type(self): both(sc.Sort(0),sc.Sort(0),'REJECTED')
    def test_non_cumulative_sort(self): both(sc.Sort(0),sc.Sort(2),'REJECTED')
    def test_star_is_not_sort(self): both(sc.Star(),sc.Sort(0),'REJECTED')
    def test_wrong_refl_annotation(self): both(sc.Refl(sc.Unit(),sc.Star()),sc.Unit(),'REJECTED')
    def test_application_not_function(self): both(sc.App(sc.Star(),sc.Star()),sc.Unit(),'REJECTED')
    def test_pair_wrong_fibre(self):
        both(sc.Pair(sc.Unit(),sc.Unit(),sc.Sigma(sc.Sort(0),sc.Var(0))),
             sc.Sigma(sc.Sort(0),sc.Var(0)),'REJECTED')
    def test_j_wrong_base(self):
        bad=sc.J(sc.Unit(),sc.Star(),sc.Id(sc.Unit(),sc.Var(1),sc.Var(1)),
                 sc.Star(),sc.Star(),sc.Refl(sc.Unit(),sc.Star()))
        both(bad,sc.Unit(),'REJECTED')
    def test_foreign_closed_variable(self):
        self.assertEqual(independent.review(altered(artifact(sc.Star(),sc.Unit()),term=['var',0])).status,'REJECTED')
    def test_j_motive_escapes_two_binders(self):
        bad=['j',['unit'],['star'],['var',2],['star'],['star'],['refl',['unit'],['star']]]
        self.assertEqual(independent.review(altered(artifact(sc.Star(),sc.Unit()),term=bad)).status,'REJECTED')
    def test_json_duplicate_members(self):
        b=b'{"context":[],"format":"monad.closed-judgment/1","term":["star"],"type":["unit"],"type":["unit"]}'
        self.assertEqual(independent.review(b).status,'REJECTED')
    def test_noncanonical_whitespace(self):
        self.assertEqual(independent.review(artifact(sc.Star(),sc.Unit())+b'\n').status,'REJECTED')
    def test_forged_authority_bits(self):
        for key in ('trusted','admit','certified','axiom','proof','kernel'):
            with self.subTest(key=key):
                b=altered(artifact(sc.Star(),sc.Unit()),**{key:True})
                self.assertEqual(dual.compare(b).status,'AGREED_REJECTED')
    def test_forbidden_constructors(self):
        for tag in ('sorry','fix','axiom','cast','oracle','theorem'):
            with self.subTest(tag=tag):
                b=altered(artifact(sc.Star(),sc.Unit()),term=[tag])
                self.assertEqual(dual.compare(b).status,'AGREED_REJECTED')
    def test_bad_numeric_fields(self):
        for value in (True,-1,1.0,None,'1',33):
            with self.subTest(value=value):
                b=altered(artifact(sc.Star(),sc.Unit()),type=['sort',value])
                self.assertEqual(independent.review(b).status,'REJECTED')
    def test_bad_total_depth(self):
        node=['star']
        for _ in range(50):node=['fst',node]
        self.assertEqual(independent.review(altered(artifact(sc.Star(),sc.Unit()),term=node)).status,'REJECTED')
    def test_no_remote_context(self):
        b=altered(artifact(sc.Star(),sc.Unit()),context=[['unit']])
        self.assertEqual(dual.compare(b).status,'AGREED_REJECTED')


class IndependenceAndBudget(unittest.TestCase):
    def test_independent_module_imports_no_previous_checker(self):
        path=Path(independent.__file__)
        tree=ast.parse(path.read_text())
        imported=[]
        for node in ast.walk(tree):
            if isinstance(node,ast.Import): imported.extend(alias.name for alias in node.names)
            if isinstance(node,ast.ImportFrom): imported.append(node.module)
        forbidden=('scoped_kernel_reference','kernel_artifact_reference',
                   'dependent_core_reference','scoped_lowering_reference','dual_kernel_reference')
        self.assertFalse(any(any(x and x.startswith(item) for item in forbidden) for x in imported))
    def test_no_dynamic_code_execution(self):
        src=Path(independent.__file__).read_text()
        tree=ast.parse(src)
        self.assertFalse(any(isinstance(n,ast.Call) and isinstance(n.func,ast.Name)
                             and n.func.id in ('eval','exec','compile') for n in ast.walk(tree)))
    def test_independence_from_primary_typechecker(self):
        b=artifact(sc.Star(),sc.Unit())
        with patch.object(sc,'check_closed',side_effect=AssertionError('primary sabotaged')):
            self.assertEqual(independent.review(b).status,'REFERENCE_CHECKED')
    def test_independence_from_primary_parser(self):
        b=artifact(sc.Star(),sc.Unit())
        with patch.object(ka,'decode',side_effect=AssertionError('primary parser sabotaged')):
            self.assertEqual(independent.review(b).status,'REFERENCE_CHECKED')
    def test_work_exhaustion_is_unknown(self):
        self.assertEqual(independent.review(artifact(sc.Star(),sc.Unit()),budget=1).status,'UNKNOWN')
    def test_invalid_budget_configuration(self):
        with self.assertRaises(ValueError): independent.review(artifact(sc.Star(),sc.Unit()),budget=0)
    def test_unknown_dominates_agreement(self):
        self.assertEqual(dual.compare(artifact(sc.Star(),sc.Unit()),second_budget=1).status,'UNKNOWN')
    def test_forged_reference_success_is_disagreement(self):
        b=artifact(sc.Star(),sc.Sort(0))
        with patch.object(ka,'review',return_value=ka.Review('REFERENCE_CHECKED','forged','0'*64)):
            self.assertEqual(dual.compare(b).status,'DISAGREEMENT')
    def test_forged_reference_rejection_is_disagreement(self):
        b=artifact(sc.Star(),sc.Unit())
        with patch.object(ka,'review',return_value=ka.Review('REJECTED','forged')):
            self.assertEqual(dual.compare(b).status,'DISAGREEMENT')
    def test_same_digest_no_certificate(self):
        r=dual.compare(artifact(sc.Star(),sc.Unit()))
        self.assertEqual(len(r.digest),64)
        self.assertNotIn('CERTIFIED',r.status)
    def test_open_context_lookup_weakening(self):
        first=(('sort',0),)
        ctx=first+(('var',0),)
        f=independent.Work(10000)
        independent.verify_context(ctx,f)
        self.assertEqual(independent.infer(ctx,('var',0),f),('var',1))
    def test_beta_and_zeta_normal_form(self):
        f=independent.Work(10000)
        t=('app',('lam',('unit',),('var',0)),('let',('unit',),('star',),('var',0)))
        self.assertEqual(independent.normal(t,f),('star',))
    def test_simultaneous_two_binder_substitution(self):
        f=independent.Work(10000)
        t=('id',('unit',),('var',1),('var',0))
        self.assertEqual(independent.plug(t,(('star',),('var',0)),f),
                         ('id',('unit',),('var',0),('star',)))
    def test_randomized_legal_wrappers(self):
        rng=random.Random(20261031)
        base=sc.Star()
        for _ in range(35):
            expr=base
            for _ in range(rng.randrange(0,5)):
                kind=rng.choice(('app','let','ann'))
                if kind=='app': expr=sc.App(sc.Lam(sc.Unit(),sc.Var(0)),expr)
                if kind=='let': expr=sc.Let(sc.Unit(),expr,sc.Var(0))
                if kind=='ann': expr=sc.Ann(expr,sc.Unit())
            self.assertEqual(both(expr,sc.Unit()).status,'AGREED_REFERENCE_CHECKED')
    def test_randomized_illegal_mutations(self):
        rng=random.Random(22022)
        b=artifact(sc.Star(),sc.Unit())
        for _ in range(60):
            bad=rng.choice(('var','sorry','sort','fix','axiom'))
            index=rng.randrange(-9,100)
            outcome=dual.compare(altered(b,term=[bad,index]))
            self.assertEqual(outcome.status,'AGREED_REJECTED',outcome)

if __name__ == '__main__':unittest.main()
