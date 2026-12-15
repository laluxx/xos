"""Independent executable model of session-local goal IDs and constraints.

This models observable transitions and failure cases rather than executing
Monad's dependent GADTs; native compiler acceptance remains a separate gate.
"""
from dataclasses import dataclass, replace
from itertools import product
from pathlib import Path
import re
import unittest

BASE = Path(__file__).resolve().parents[1]
SOURCE = (BASE/'Logic/Derivation/Session.mon').read_text()

@dataclass(frozen=True)
class Hole: pass

@dataclass(frozen=True)
class Exact:
    evidence: str

@dataclass(frozen=True)
class Plus:
    lhs: object
    rhs: object

@dataclass(frozen=True)
class Lam:
    body: object

@dataclass(frozen=True)
class App:
    fun: object
    arg: object


def paths(tree, p=()):
    if isinstance(tree, Hole):
        return [p]
    if isinstance(tree, Exact):
        return []
    if isinstance(tree, Plus):
        return paths(tree.lhs, p+('left',)) + paths(tree.rhs, p+('right',))
    if isinstance(tree, Lam):
        return paths(tree.body, p+('body',))
    if isinstance(tree, App):
        return paths(tree.fun, p+('function',)) + paths(tree.arg, p+('argument',))
    raise ValueError(tree)


def replace_at(tree, path, replacement):
    if not path:
        return replacement if isinstance(tree, Hole) else tree
    if isinstance(tree, Plus):
        if path[0]=='left':
            return Plus(replace_at(tree.lhs,path[1:],replacement), tree.rhs)
        if path[0]=='right':
            return Plus(tree.lhs,replace_at(tree.rhs,path[1:],replacement))
    if isinstance(tree, Lam) and path[0]=='body':
        return Lam(replace_at(tree.body,path[1:],replacement))
    if isinstance(tree, App):
        if path[0]=='function':
            return App(replace_at(tree.fun,path[1:],replacement),tree.arg)
        if path[0]=='argument':
            return App(tree.fun,replace_at(tree.arg,path[1:],replacement))
    return tree

@dataclass(frozen=True)
class Eq:
    id: int
    left: object
    right: object
    status: str='pending'

@dataclass(frozen=True)
class Session:
    revision: int
    next_goal: int
    next_constraint: int
    registry: tuple
    constraints: tuple
    tree: object


def start(tree):
    pp=paths(tree)
    return Session(0,len(pp),0,tuple(enumerate(pp)),(),tree)


def valid(s):
    ids=[i for i,_ in s.registry]
    pp=[p for _,p in s.registry]
    ci=[c.id for c in s.constraints]
    return s.revision>=0 and s.next_goal>=0 and s.next_constraint>=0 and \
        len(ids)==len(set(ids)) and len(pp)==len(set(pp)) and \
        all(0<=i<s.next_goal for i in ids) and \
        all(0<=i<s.next_constraint for i in ci) and len(ci)==len(set(ci)) and \
        sorted(pp)==sorted(paths(s.tree))


def step(s, key, replacement):
    if not valid(s):
        return ('invalid',s)
    current=dict(s.registry)
    if key not in current:
        return ('stale',s)
    if replacement is None:
        return ('no-progress',s)
    target=current[key]
    new_tree=replace_at(s.tree,target,replacement)
    kept=tuple((i,p) for i,p in s.registry if i != key)
    kept_paths={p for _,p in kept}
    fresh=[p for p in paths(new_tree) if p not in kept_paths]
    created=tuple((s.next_goal+j,p) for j,p in enumerate(fresh))
    after=Session(s.revision+1,s.next_goal+len(created),s.next_constraint,
                  kept+created,s.constraints,new_tree)
    return ('updated',after) if valid(after) else ('invalid',s)


def require(s,a,b):
    entry=Eq(s.next_constraint,a,b)
    return replace(s,revision=s.revision+1,next_constraint=s.next_constraint+1,
                   constraints=s.constraints+(entry,))


def discharge(s):
    return replace(s,revision=s.revision+1,constraints=tuple(
        replace(c,status='proved' if c.left==c.right else 'refuted')
        if c.status=='pending' else c for c in s.constraints))


def certify(s):
    if not valid(s): return 'invalid'
    if any(c.status=='refuted' for c in s.constraints): return 'invalid'
    if any(c.status=='pending' for c in s.constraints): return 'constraints-open'
    if s.registry: return 'goals-open'
    return 'checker-required'


class SessionModel(unittest.TestCase):
    def setUp(self):
        self.base=start(Lam(Plus(Hole(),Hole())))

    def test_initial_ids(self):
        self.assertEqual(self.base.registry,((0,('body','left')),(1,('body','right'))))

    def test_initial_registry_valid(self):
        self.assertTrue(valid(self.base))

    def test_key_is_stable_across_sibling_edit(self):
        result,after=step(self.base,0,Exact('certificate-0'))
        self.assertEqual(result,'updated')
        self.assertEqual(dict(after.registry)[1],('body','right'))

    def test_solved_key_cannot_be_reused(self):
        _,after=step(self.base,0,Exact('certificate'))
        self.assertEqual(step(after,0,Exact('forgery'))[0],'stale')

    def test_split_generates_fresh_keys(self):
        _,after=step(self.base,0,Plus(Hole(),Hole()))
        self.assertEqual([i for i,_ in after.registry],[1,2,3])
        self.assertEqual(after.next_goal,4)

    def test_split_preserves_sibling_path(self):
        _,after=step(self.base,0,Lam(Hole()))
        self.assertEqual(dict(after.registry)[1],('body','right'))
        self.assertEqual(dict(after.registry)[2],('body','left','body'))

    def test_no_id_reuse_after_all_closed(self):
        _,first=step(self.base,0,Exact('first'))
        _,finished=step(first,1,Exact('second'))
        self.assertEqual(finished.next_goal,2)
        self.assertEqual(finished.registry,())

    def test_multiple_splits_monotonic(self):
        _,s=step(self.base,0,Plus(Hole(),Hole()))
        _,s=step(s,2,Plus(Hole(),Hole()))
        self.assertEqual(s.next_goal,6)
        self.assertEqual(set(dict(s.registry)),{1,3,4,5})

    def test_order_independent_old_key_identity(self):
        _,a=step(self.base,0,Exact('l'))
        _,a=step(a,1,Exact('r'))
        _,b=step(self.base,1,Exact('r'))
        _,b=step(b,0,Exact('l'))
        self.assertEqual(a.tree,b.tree)
        self.assertEqual(a.registry,b.registry)

    def test_unknown_key_is_inert(self):
        self.assertEqual(step(self.base,99,Exact('x')),('stale',self.base))

    def test_unsuccessful_search_is_inert(self):
        self.assertEqual(step(self.base,0,None),('no-progress',self.base))

    def test_corrupt_duplicate_identity_rejected(self):
        invalid=replace(self.base,registry=((0,('body','left')),(0,('body','right'))))
        self.assertFalse(valid(invalid))
        self.assertEqual(step(invalid,0,Exact('bad'))[0],'invalid')

    def test_corrupt_duplicate_path_rejected(self):
        invalid=replace(self.base,registry=((0,('body','left')),(1,('body','left'))))
        self.assertFalse(valid(invalid))

    def test_corrupt_missing_hole_rejected(self):
        self.assertFalse(valid(replace(self.base,registry=self.base.registry[:1])))

    def test_corrupt_fabricated_path_rejected(self):
        invalid=replace(self.base,registry=((0,('body','left')),(1,('body','not-a-child'))))
        self.assertFalse(valid(invalid))

    def test_corrupt_counter_rejected(self):
        self.assertFalse(valid(replace(self.base,next_goal=1)))

    def test_stale_path_does_not_alias_fresh_goal(self):
        _,s=step(self.base,0,Plus(Hole(),Hole()))
        self.assertNotIn(0,dict(s.registry))
        self.assertIn(2,dict(s.registry))

    def test_pending_constraint_blocks_closed_state(self):
        s=start(Exact('proof'))
        self.assertEqual(certify(require(s,'Int','Int')),'constraints-open')

    def test_discharge_equal_types(self):
        s=discharge(require(start(Exact('proof')),'Int','Int'))
        self.assertEqual([c.status for c in s.constraints],['proved'])
        self.assertEqual(certify(s),'checker-required')

    def test_reject_unequal_types(self):
        s=discharge(require(start(Exact('proof')),'Int',('Arrow','Int','Int')))
        self.assertEqual(certify(s),'invalid')

    def test_constraint_ids_distinct(self):
        s=require(require(self.base,'Int','Int'),'Int','Bool')
        self.assertEqual([c.id for c in s.constraints],[0,1])
        self.assertTrue(valid(s))

    def test_duplicate_constraint_id_detected(self):
        s=require(require(self.base,'Int','Int'),'Int','Int')
        self.assertFalse(valid(replace(s,constraints=(s.constraints[0],s.constraints[0]))))

    def test_constraints_survive_local_edit(self):
        s=require(self.base,'Int','Int')
        _,s=step(s,0,Exact('left'))
        self.assertEqual([c.status for c in s.constraints],['pending'])
        self.assertEqual(s.next_constraint,1)

    def test_open_goals_block_closed_constraints(self):
        self.assertEqual(certify(discharge(require(self.base,'Int','Int'))),'goals-open')

    def test_empty_refinement_still_needs_checker(self):
        self.assertEqual(certify(start(Exact('existing-plan'))),'checker-required')

    def test_exhaustive_balanced_tree_all_goals_distinct(self):
        for n in range(1,8):
            tree=Hole()
            for _ in range(n):tree=Plus(tree,Hole())
            s=start(tree)
            self.assertTrue(valid(s))
            for k in tuple(dict(s.registry)):
                status,s=step(s,k,Exact('witness'))
                self.assertEqual(status,'updated')
                self.assertTrue(valid(s))
            self.assertEqual(s.registry,())

    def test_small_edit_sequences_stay_valid(self):
        actions=('close','split','skip')
        for choices in product(actions,repeat=4):
            s=self.base
            for action in choices:
                if not s.registry:break
                k=s.registry[0][0]
                candidate={'close': Exact('checked'), 'split': Plus(Hole(),Hole()),
                           'skip': None}[action]
                result,s=step(s,k,candidate)
                self.assertIn(result,('updated','no-progress'))
                self.assertTrue(valid(s))


class SessionSourceContracts(unittest.TestCase):
    def test_all_main_types_are_native_monad(self):
        for name in ('GoalKey','GoalEntry','EqualityObligation','Session',
                     'Command','Edit','SessionUpdate','SessionCertificate'):
            self.assertRegex(SOURCE,rf'(?m)^data {name}\\b'.replace('\\\\b','\\b'))

    def test_direct_constructor_style(self):
        code=SOURCE.split(';;; Code:',1)[1]
        self.assertNotRegex(code,r'\bcase\s+[^\n]*\s+of\b')
        self.assertNotRegex(code,r'(?m)^\s*law\s+[^\n]+:: Bool\s*\n\s*->')

    def test_inequality_cannot_construct_witness(self):
        self.assertIn('decide-type left right\n      | ReflTy -> ProvedEquality',SOURCE)
        self.assertNotIn('unsafe-cast',SOURCE)

    def test_certificate_uses_independent_checker(self):
        self.assertIn('certify-refinement values state',SOURCE)
        self.assertIn('SessionCertified plan evidence certificate',SOURCE)

    def test_new_goal_keys_are_monotone(self):
        self.assertIn('register-fresh (next + 1) rest survivors',SOURCE)
        self.assertIn('remaining-entries key entries',SOURCE)

    def test_pending_constraints_not_discarded_during_certification(self):
        code=SOURCE.split('method certify-session ::',1)[1].split(';;; A readable agenda',1)[0]
        self.assertIn('pending-equalities obligations',code)
        self.assertNotIn('resolve-equalities',code)

    def test_statuses_are_not_equated_with_false(self):
        for name in ('StaleGoal','InvalidSession','NoProgress','SessionOpen',
                     'SessionConstraintsOpen','SessionInvalid'):
            self.assertIn(name,SOURCE)

    def test_shows_stable_meta_identifiers(self):
        self.assertIn('"  ?m" ++ show id',SOURCE)


if __name__=='__main__':
    unittest.main()
