"""Independent arithmetic/transaction specification, not execution of Monad definitions."""
from dataclasses import dataclass, replace
import random
import unittest
from universe_levels_reference import Zero, Parameter, Successor, Maximum, evaluate
from universe_constraints_reference import Meta, Constraint, Status, Fuel, close, judge

Z=Zero()

@dataclass(frozen=True)
class Stated:
    origin: int
    formula: Constraint

@dataclass(frozen=True)
class Snapshot:
    revision: int
    default: bool
    constraints: tuple
    # A small source fixture: source ID, role, universe annotation.
    sources: tuple

@dataclass(frozen=True)
class Proposal:
    revision: int
    constraints: tuple
    assignments: tuple
    closed: tuple


def metas(level):
    if isinstance(level,Meta): return {level.identifier}
    if isinstance(level,Successor): return metas(level.inner)
    if isinstance(level,Maximum): return metas(level.left)|metas(level.right)
    return set()


def prepared(snapshot):
    constrained=set()
    for item in snapshot.constraints:
        constrained |= metas(item.formula.left)|metas(item.formula.right)
    used=set().union(*(metas(level) for _,_,level in snapshot.sources))
    missing=used-constrained
    if missing and not snapshot.default:
        raise ValueError('strict source meta')
    return snapshot.constraints+tuple(Stated(-i-1,Constraint('<=',Z,Meta(i)))
                                      for i in sorted(missing))


def reconstruct(sources,env):
    return tuple((identity,role,close(level,env,Fuel(100))) for identity,role,level in sources)


def independent_replay(snapshot,proposal, *, bind_input):
    if snapshot.revision!=proposal.revision: return False
    try:
        if bind_input and prepared(snapshot)!=proposal.constraints: return False
        env=dict(proposal.assignments)
        if len(env)!=len(proposal.assignments): return False
        required=set()
        for item in proposal.constraints:
            required |= metas(item.formula.left)|metas(item.formula.right)
        if set(env)!=required: return False
        if any(metas(value) for value in env.values()): return False
        if not all(judge(item.formula,env).status is Status.SOLVED
                   for item in proposal.constraints): return False
        return reconstruct(snapshot.sources,env)==proposal.closed
    except (ValueError,TypeError):
        return False


class LedgerReplayModel(unittest.TestCase):
    def setUp(self):
        self.alpha=Meta(0)
        self.source=((140,'InferredType',self.alpha),)
        self.constraint=Stated(140,Constraint('<=',Z,self.alpha))
        self.current=Snapshot(1,False,(self.constraint,),self.source)
        self.proposal=Proposal(1,(self.constraint,),((0,Z),),((140,'InferredType',Z),))

    def accept(self,snapshot,proposal):
        return independent_replay(snapshot,proposal,bind_input=True)

    def test_unchanged_current_proposal_passes(self):
        self.assertTrue(self.accept(self.current,self.proposal))

    def test_same_revision_foreign_constraints_reproduce_original_gap(self):
        strengthened=replace(self.current,constraints=(self.constraint,
            Stated(141,Constraint('<=',Successor(Z),self.alpha))))
        self.assertTrue(independent_replay(strengthened,self.proposal,bind_input=False))
        self.assertFalse(self.accept(strengthened,self.proposal))

    def test_strict_policy_cannot_inherit_defaulting(self):
        strict=Snapshot(1,False,(),self.source)
        defaulted=replace(strict,default=True)
        proposal=replace(self.proposal,constraints=prepared(defaulted))
        self.assertTrue(independent_replay(strict,proposal,bind_input=False))
        self.assertFalse(self.accept(strict,proposal))
        self.assertTrue(self.accept(defaulted,proposal))

    def test_forged_empty_ledger_cannot_hide_contradiction(self):
        current=Snapshot(1,False,(Stated(1,Constraint('<=',Successor(Z),Z)),),())
        empty=Proposal(1,(),(),())
        self.assertTrue(independent_replay(current,empty,bind_input=False))
        self.assertFalse(self.accept(current,empty))

    def test_origin_is_part_of_the_exact_request(self):
        other=replace(self.current,constraints=(replace(self.constraint,origin=999),))
        self.assertFalse(self.accept(other,self.proposal))

    def test_closed_body_and_role_and_source_id_are_rebuilt(self):
        for closed in (((140,'InferredType',Successor(Z)),),
                       ((140,'ExpectedType',Z),),((999,'InferredType',Z),),()):
            self.assertFalse(self.accept(self.current,replace(self.proposal,closed=closed)))

    def test_revision_mismatch_remains_rejected(self):
        self.assertFalse(self.accept(replace(self.current,revision=2),self.proposal))

    def test_equality_reverse_cannot_be_dropped(self):
        equality=Stated(2,Constraint('==',self.alpha,Successor(Z)))
        current=replace(self.current,constraints=(equality,))
        bad=replace(self.proposal,constraints=(equality,))
        self.assertFalse(self.accept(current,bad))

    def test_duplicate_missing_and_extra_assignments_are_rejected(self):
        for bindings in (((0,Z),(0,Z)),(),((0,Z),(1,Z))):
            self.assertFalse(self.accept(self.current,replace(self.proposal,assignments=bindings)))

    def test_constraint_permutation_is_not_the_exact_ledger(self):
        extra=Stated(2,Constraint('<=',Z,Z))
        current=replace(self.current,constraints=(self.constraint,extra))
        proposal=replace(self.proposal,constraints=(self.constraint,extra))
        self.assertTrue(self.accept(current,proposal))
        self.assertFalse(self.accept(current,replace(proposal,constraints=(extra,self.constraint))))

    def test_rejected_candidate_leaves_original_snapshot_unchanged(self):
        before=self.current
        altered=replace(before,constraints=(Stated(3,Constraint('<=',Successor(Z),Z)),))
        result=altered if self.accept(altered,self.proposal) else before
        self.assertIs(result,before)
        self.assertEqual(before,self.current)

    def test_one_thousand_acyclic_horn_candidates_against_numeric_valuations(self):
        rng=random.Random(115)
        rigid=Parameter('ℓ')
        for _ in range(1000):
            a=rng.randrange(5); b=rng.randrange(5)
            lhs=rigid
            for _ in range(a): lhs=Successor(lhs)
            step=self.alpha
            for _ in range(b): step=Successor(step)
            env={0:lhs,1:close(step,{0:lhs},Fuel(100))}
            constraints=(Constraint('<=',lhs,self.alpha),Constraint('<=',step,Meta(1)))
            self.assertTrue(all(judge(c,env).status is Status.SOLVED for c in constraints))
            for value in (0,1,20,10000):
                self.assertEqual(evaluate(env[1],{'ℓ':value}),value+a+b)
            # A smaller second candidate violates the original source inequality.
            if a+b:
                smaller=rigid
                for _ in range(a+b-1): smaller=Successor(smaller)
                bad={0:lhs,1:smaller}
                self.assertIs(judge(constraints[1],bad).status,Status.REJECTED)

if __name__=='__main__':unittest.main()
