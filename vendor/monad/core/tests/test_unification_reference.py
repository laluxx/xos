"""Independent executable model of Monad's first-order scoped unification.

This runs in Python, NOT inside monadc. It checks observable semantics,
replays constraint trails, and checks the .mon source's trust/style contracts.
"""
from dataclasses import dataclass, replace
from pathlib import Path
import random
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
UNI = (ROOT / 'Logic/Derivation/Unification.mon').read_text()
ELA = (ROOT / 'Logic/Derivation/Elaboration.mon').read_text()

I = ('int',)
def P(level): return ('param', level)
def M(key): return ('meta', key)
def A(left, right): return ('arrow', left, right)


@dataclass(frozen=True)
class Solver:
    next_id: int = 0
    declared: tuple = ()  # (id, declaration_depth)
    assigned: tuple = ()  # (id, term)
    pending: tuple = ()   # (lhs, rhs)
    original: tuple = ()


def fresh(s, depth):
    key = s.next_id
    return key, replace(s, next_id=key+1, declared=s.declared+((key, depth),))


def constrain(s, left, right):
    return replace(s,pending=s.pending+((left,right),),original=s.original+((left,right),))


def free(term):
    tag=term[0]
    if tag=='arrow':
        yield from free(term[1]); yield from free(term[2])
    if tag=='meta': yield term[1]


def normalize(s, term, fuel=128, seen=frozenset()):
    if fuel<=0: raise RuntimeError('fuel')
    if term[0]=='arrow':
        return A(normalize(s,term[1],fuel-1,seen),normalize(s,term[2],fuel-1,seen))
    if term[0]=='meta':
        k=term[1]
        if k in seen: raise ValueError('cycle')
        assignments=dict(s.assigned)
        if k in assignments:
            return normalize(s,assignments[k],fuel-1,seen|{k})
    return term


def occurs(s, key, term, seen=frozenset()):
    if term[0]=='arrow':
        return occurs(s,key,term[1],seen) or occurs(s,key,term[2],seen)
    if term[0]!='meta': return False
    k=term[1]
    if k==key or k in seen: return True
    rhs=dict(s.assigned).get(k)
    return False if rhs is None else occurs(s,key,rhs,seen|{k})


def allowed(s, owner_depth, term, seen=frozenset()):
    if term[0]=='int': return True
    if term[0]=='param': return 0<=term[1]<owner_depth
    if term[0]=='arrow':
        return allowed(s,owner_depth,term[1],seen) and allowed(s,owner_depth,term[2],seen)
    k=term[1]
    depths=dict(s.declared)
    if k not in depths or k in seen or depths[k]>owner_depth: return False
    rhs=dict(s.assigned).get(k)
    return rhs is None or allowed(s,owner_depth,rhs,seen|{k})


def valid(s):
    ds=dict(s.declared); bs=dict(s.assigned)
    if len(ds)!=len(s.declared) or len(bs)!=len(s.assigned): return False
    if set(ds)!=set(range(s.next_id)) or any(d<0 for d in ds.values()): return False
    if not set(bs).issubset(ds): return False
    def known(t):
        if t[0]=='arrow': return known(t[1]) and known(t[2])
        if t[0]=='meta': return t[1] in ds
        return t==I or t[0]=='param' and t[1]>=0
    if not all(known(t) for pair in s.pending+s.original for t in pair): return False
    if not all(known(t) and not occurs(s,k,t) and allowed(s,ds[k],t)
               for k,t in s.assigned): return False
    return True


def bind(s,key,term):
    ds=dict(s.declared)
    if key not in ds: return 'unknown',s
    if occurs(s,key,term): return 'occurs',s
    if not allowed(s,ds[key],term): return 'escape',s
    updated=replace(s,assigned=s.assigned+((key,term),))
    return ('updated',updated) if valid(updated) else ('invalid',s)


def step(s,left,right):
    if left==right:return 'updated',s
    if left[0]=='meta' and right[0]=='meta':
        a,b=left[1],right[1]; depths=dict(s.declared)
        if a not in depths or b not in depths:return 'unknown',s
        return bind(s,b,M(a)) if depths[a]<depths[b] else bind(s,a,M(b))
    if left[0]=='meta':return bind(s,left[1],right)
    if right[0]=='meta':return bind(s,right[1],left)
    if left[0]=='arrow' and right[0]=='arrow':
        return 'updated',replace(s,pending=((left[1],right[1]),(left[2],right[2]))+s.pending)
    return 'clash',s


def run(s,fuel=128):
    original=s
    if not valid(s):return 'invalid',s
    while s.pending:
        if fuel<=0:return 'suspended',s
        left,right=s.pending[0]
        try:
            lhs=normalize(s,left,fuel);rhs=normalize(s,right,fuel)
        except RuntimeError:
            return 'suspended',s
        except ValueError:
            return 'invalid',s
        candidate=replace(s,pending=s.pending[1:])
        status,after=step(candidate,lhs,rhs)
        if status!='updated':return status,original  # atomic failure (no partial commit)
        s=after
        fuel-=1
    return 'solved',s


def replay(s,fuel=128):
    if not valid(s) or s.pending:return False
    try:
        return all(normalize(s,l,fuel)==normalize(s,r,fuel) for l,r in s.original)
    except (RuntimeError,ValueError):return False


def close(s,term):
    if not replay(s):return None
    t=normalize(s,term)
    if t[0]=='int':return ('TInt',)
    if t[0]=='arrow':
        l=close(s,t[1]);r=close(s,t[2])
        return ('Arrow',l,r) if l is not None and r is not None else None
    return None


class UnificationSemantics(unittest.TestCase):
    def test_empty_is_a_valid_solution(self):
        self.assertTrue(replay(Solver()))

    def test_arrow_decomposition(self):
        m,s=fresh(Solver(),0)
        status,s=run(constrain(s,A(M(m),I),A(I,I)))
        self.assertEqual(status,'solved')
        self.assertTrue(replay(s))
        self.assertEqual(close(s,M(m)),('TInt',))

    def test_direct_occurs_check(self):
        m,s=fresh(Solver(),0)
        self.assertEqual(run(constrain(s,M(m),A(I,M(m))))[0],'occurs')

    def test_indirect_occurs_check(self):
        a,s=fresh(Solver(),0);b,s=fresh(s,0)
        s=run(constrain(s,M(a),M(b)))[1]
        self.assertEqual(run(constrain(s,M(b),A(I,M(a))))[0],'occurs')

    def test_transitive_occurs_through_three_metavariables(self):
        a,s=fresh(Solver(),0);b,s=fresh(s,0);c,s=fresh(s,0)
        s=run(constrain(s,M(a),M(b)))[1]
        s=run(constrain(s,M(b),M(c)))[1]
        self.assertEqual(run(constrain(s,M(c),A(I,M(a))))[0],'occurs')

    def test_same_variable_is_reflexive_not_occurs_failure(self):
        a,s=fresh(Solver(),0)
        status,s=run(constrain(s,M(a),M(a)))
        self.assertEqual(status,'solved')
        self.assertTrue(replay(s))
        self.assertFalse(s.assigned)

    def test_scope_escape_of_rigid_parameter(self):
        a,s=fresh(Solver(),0)
        self.assertEqual(run(constrain(s,M(a),P(0)))[0],'escape')

    def test_scoped_parameter_is_allowed_at_its_declaration(self):
        a,s=fresh(Solver(),1)
        status,s=run(constrain(s,M(a),P(0)))
        self.assertEqual(status,'solved')
        self.assertTrue(replay(s))

    def test_scope_depth_boundary_is_exclusive(self):
        a,s=fresh(Solver(),2)
        self.assertEqual(run(constrain(s,M(a),P(2)))[0],'escape')

    def test_unification_orients_deeper_meta_to_shallower(self):
        shallow,s=fresh(Solver(),0); deep,s=fresh(s,1)
        status,s=run(constrain(s,M(shallow),M(deep)))
        self.assertEqual(status,'solved')
        self.assertEqual(dict(s.assigned)[deep],M(shallow))
        self.assertTrue(replay(s))

    def test_scope_escape_via_assigned_alias(self):
        shallow,s=fresh(Solver(),0);deep,s=fresh(s,1)
        status,s=run(constrain(s,M(deep),P(0)))
        self.assertEqual(status,'solved')
        self.assertEqual(run(constrain(s,M(shallow),A(M(deep),I)))[0],'escape')

    def test_rigid_head_clash(self):
        self.assertEqual(run(constrain(Solver(),I,A(I,I)))[0],'clash')

    def test_rigid_parameter_clash(self):
        self.assertEqual(run(constrain(Solver(),P(0),P(1)))[0],'clash')

    def test_unknown_meta_rejected_before_search(self):
        self.assertEqual(run(constrain(Solver(),M(81),I))[0],'invalid')

    def test_negative_declaration_depth_invalid(self):
        _,s=fresh(Solver(),-1)
        self.assertFalse(valid(s))

    def test_forged_missing_declaration_invalid(self):
        self.assertFalse(valid(Solver(next_id=2,declared=((0,0),))))

    def test_forged_duplicate_assignment_invalid(self):
        _,s=fresh(Solver(),0)
        self.assertFalse(valid(replace(s,assigned=((0,I),(0,I)))))

    def test_forged_cycle_invalid_even_with_no_constraints(self):
        a,s=fresh(Solver(),0);b,s=fresh(s,0)
        self.assertFalse(valid(replace(s,assigned=((a,M(b)),(b,M(a))))))

    def test_forged_escape_invalid_even_with_no_constraints(self):
        a,s=fresh(Solver(),0)
        self.assertFalse(valid(replace(s,assigned=((a,P(0)),))))

    def test_pending_constraints_block_certificate(self):
        s=constrain(Solver(),I,I)
        self.assertFalse(replay(s))
        self.assertIsNone(close(s,I))

    def test_manually_dropped_constraint_fails_replay(self):
        s=constrain(Solver(),I,A(I,I))
        self.assertFalse(replay(replace(s,pending=())))

    def test_budget_zero_is_unknown_not_refutation(self):
        s=constrain(Solver(),I,I)
        self.assertEqual(run(s,0),('suspended',s))

    def test_reentry_resumes_exact_snapshot(self):
        a,s=fresh(Solver(),0)
        s=constrain(s,A(M(a),I),A(I,I))
        status,paused=run(s,1)
        self.assertEqual(status,'suspended')
        self.assertEqual(run(paused,32)[0],'solved')

    def test_failed_step_rolls_back_assignments(self):
        a,s=fresh(Solver(),0)
        s=constrain(s,A(M(a),I),A(I,A(I,I)))
        status,old=run(s,32)
        self.assertEqual(status,'clash')
        self.assertEqual(old,s)

    def test_unresolved_meta_is_not_closed_type(self):
        a,s=fresh(Solver(),0)
        self.assertIsNone(close(s,M(a)))

    def test_closed_projection_after_solving(self):
        a,s=fresh(Solver(),0)
        status,s=run(constrain(s,M(a),A(I,I)))
        self.assertEqual(status,'solved')
        self.assertEqual(close(s,M(a)),('Arrow',('TInt',),('TInt',)))

    def test_satisfiable_permutations_replay(self):
        for seed in range(30):
            rng=random.Random(seed)
            n=1+rng.randrange(6)
            s=Solver()
            holes=[]
            for _ in range(n):
                k,s=fresh(s,0);holes.append(k)
            for k in rng.sample(holes,len(holes)):
                rhs=I if rng.randrange(3) else A(I,I)
                s=constrain(s,M(k),rhs)
            result,solved=run(s,128)
            self.assertEqual(result,'solved',seed)
            self.assertTrue(replay(solved),seed)

    def test_all_small_arrow_structures(self):
        types=[I,A(I,I),A(A(I,I),I),A(I,A(I,I))]
        for left in types:
            for right in types:
                result,solved=run(constrain(Solver(),left,right),128)
                self.assertEqual(result=='solved',left==right,(left,right))
                if result=='solved':self.assertTrue(replay(solved))


class SourceContract(unittest.TestCase):
    def test_new_modules_export_no_trusted_axiom(self):
        for source in [UNI,ELA]:
            self.assertNotIn('`',source)
            code=source.split(';;; Code:',1)[-1]
            self.assertNotRegex(code,r'\bcase\s+[^\n]*\s+of\b')
            for forbidden in ('unsafe-cast','assume-axiom','sorry','admit'):
                self.assertNotIn(forbidden,code)

    def test_nullary_laws_are_arrow_free(self):
        for body in re.findall(r'(?m)^\s*law\s+[\w-]+\s*::\s*Bool\s*\n([^\n]+)',UNI):
            self.assertFalse(body.lstrip().startswith('->'))

    def test_occurs_scope_and_history_are_separate_checks(self):
        for marker in ('method occurs-in? ::','method allowed-in? ::',
                       'method valid-unifier? ::','method solution-valid? ::',
                       'method valid-history? ::','method normalize-type ::'):
            self.assertIn(marker,UNI)

    def test_no_success_mints_kernel_evidence(self):
        self.assertNotRegex(UNI, r'\bSameTy\b.*\bReflTy\b')
        self.assertNotIn('SessionCertified :',ELA)
        self.assertIn('certify-session values session',ELA)
        self.assertIn('solution-valid? fuel unifier',ELA)

    def test_session_state_preserved_across_unification(self):
        self.assertIn('ConstraintsSolved (Elaborating session solved)',ELA)
        self.assertIn('ConstraintsSuspended (Elaborating session paused)',ELA)
        self.assertIn('ProofEdited (Elaborating updated unifier)',ELA)

    def test_annotated_scope_and_immutable_original_trail(self):
        self.assertIn('UParameter : Int -> UType',UNI)
        self.assertIn('Declared : MetaId -> Int -> MetaDeclaration',UNI)
        self.assertIn('pending original',UNI)
        self.assertIn('all-declared? next declarations',UNI)

if __name__=='__main__': unittest.main()
