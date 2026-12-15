"""Fail-closed adversarial proof-artifact regression corpus (reference only)."""
import dataclasses
import json
import random
import unittest

from scoped_kernel_reference import (
    Var, Sort, Pi, Lam, App, Sigma, Pair, Fst, Snd,
    Unit, Star, Id, Refl, J, Let, Ann,
)
from kernel_artifact_reference import (
    FORMAT, MAX_DEPTH, MAX_NODES, InvalidArtifact, Review,
    canonical_bytes, decode, review,
)


def wire(t, goal):
    return canonical_bytes(t, goal)


def rewrite(blob, **parts):
    obj=json.loads(blob)
    obj.update(parts)
    return json.dumps(obj, sort_keys=True, separators=(',', ':'), ensure_ascii=True).encode()


class WellTypedArtifacts(unittest.TestCase):
    def test_closed_unit_witness(self):
        r=review(wire(Star(),Unit()))
        self.assertEqual(r.status,'REFERENCE_CHECKED')
        self.assertEqual(len(r.digest),64)
        self.assertIn('NOT a native certificate',r.reason)
    def test_dependent_polymorphic_identity(self):
        term=Lam(Sort(0),Lam(Var(0),Var(0)))
        ty=Pi(Sort(0),Pi(Var(0),Var(1)))
        self.assertEqual(review(wire(term,ty)).status,'REFERENCE_CHECKED')
    def test_dependent_sigma_projection(self):
        pair=Pair(Unit(),Star(),Sigma(Sort(0),Var(0)))
        self.assertEqual(review(wire(Snd(pair),Unit())).status,'REFERENCE_CHECKED')
    def test_typed_zeta_and_beta(self):
        terms=(App(Lam(Unit(),Var(0)),Star()),Let(Unit(),Star(),Var(0)),
               Ann(Star(),Unit()))
        for t in terms:
            with self.subTest(t=t):
                self.assertEqual(review(wire(t,Unit())).status,'REFERENCE_CHECKED')
    def test_j_two_binder_full_motive(self):
        A=Unit();a=Star()
        p_ty=Id(A,a,Var(1))
        motive=Id(p_ty,Var(0),Var(0))
        base=Refl(Id(A,a,a),Refl(A,a))
        term=J(A,a,motive,base,a,Refl(A,a))
        goal=Id(Id(A,a,a),Refl(A,a),Refl(A,a))
        self.assertEqual(review(wire(term,goal)).status,'REFERENCE_CHECKED')
    def test_transport_encoding_roundtrip_all_constructors(self):
        nodes=(Var(0),Sort(0),Pi(Unit(),Var(0)),Lam(Unit(),Var(0)),
               App(Star(),Star()),Sigma(Unit(),Var(0)),Pair(Star(),Star(),Sigma(Unit(),Unit())),
               Fst(Star()),Snd(Star()),Unit(),Star(),Id(Unit(),Star(),Star()),
               Refl(Unit(),Star()),J(Unit(),Star(),Unit(),Star(),Star(),Refl(Unit(),Star())),
               Let(Unit(),Star(),Var(0)),Ann(Star(),Unit()))
        for n in nodes:
            with self.subTest(node=n):
                blob=wire(n,Unit())
                if n==Var(0):
                    with self.assertRaises(InvalidArtifact):decode(blob)
                else:
                    self.assertEqual(decode(blob).term,n)
    def test_deterministic_artifact_identity(self):
        a=wire(Star(),Unit())
        self.assertEqual(a,wire(Star(),Unit()))
        self.assertEqual(review(a).digest,review(a).digest)
        self.assertNotEqual(review(wire(Unit(),Sort(0))).digest,review(a).digest)


class InvalidAndForgedArtifacts(unittest.TestCase):
    def setUp(self):
        self.base=wire(Star(),Unit())
    def reject(self, blob):
        r=review(blob)
        self.assertEqual(r.status,'REJECTED',r)
        return r
    def test_empty_and_oversized(self):
        self.reject(b'');self.reject(b' ' * 65537)
    def test_reject_noncanonical_whitespace(self):
        self.reject(self.base+b'\n')
        self.reject(json.dumps(json.loads(self.base),indent=2).encode())
    def test_reject_unsupported_version(self):
        self.reject(rewrite(self.base,format='monad.closed-judgment/2'))
    def test_reject_wrong_envelope_kind(self):
        self.reject(json.dumps(['unit']).encode())
    def test_reject_foreign_context_assumptions(self):
        self.reject(rewrite(self.base,context=[['unit']]))
    def test_reject_authority_status_fields(self):
        for key in ('certified','accepted','theorem','trustMe','axiom','unsafe'):
            with self.subTest(key=key):
                self.reject(rewrite(self.base,**{key:True}))
    def test_reject_missing_fields(self):
        obj=json.loads(self.base)
        for key in obj:
            x=obj.copy();del x[key]
            self.reject(json.dumps(x,sort_keys=True,separators=(',',':')).encode())
    def test_reject_duplicate_fields(self):
        self.reject(b'{"context":[],"format":"'+FORMAT.encode()+b'","term":["star"],"type":["unit"],"type":["unit"]}')
    def test_reject_nan_and_infinity(self):
        for bad in (b'NaN',b'Infinity',b'-Infinity'):
            self.reject(self.base.replace(b'["star"]',bad))
    def test_reject_invalid_utf8(self):
        self.reject(self.base+b'\xff')
    def test_reject_unknown_constructor(self):
        for tag in ('admit','axiom','sorry','fix','cast','proof','trust','rewrite','hole'):
            with self.subTest(tag=tag):
                self.reject(rewrite(self.base,term=[tag]))
    def test_reject_wrong_arity(self):
        for bad in (['star',0],['pi',['unit']],['j',['unit']],['id'],['var']):
            self.reject(rewrite(self.base,term=bad))
    def test_reject_negative_indices_and_bool(self):
        for bad in (['var',-1],['var',True],['sort',False],['sort',-1],['sort',33]):
            self.reject(rewrite(self.base,term=bad))
    def test_reject_escaping_binder(self):
        self.reject(rewrite(self.base,term=['var',0]))
        self.reject(rewrite(self.base,term=['lam',['unit'],['var',1]]))
        self.reject(rewrite(self.base,term=['j',['unit'],['star'],['var',2],['star'],['star'],['refl',['unit'],['star']]]))
    def test_reject_ill_typed_theorem_type(self):
        self.reject(rewrite(self.base,type=['star']))
    def test_reject_wrong_result_type(self):
        self.reject(wire(Star(),Sort(0)))
    def test_reject_type_in_type(self):
        self.reject(wire(Sort(0),Sort(0)))
    def test_reject_non_cumulative_universe(self):
        self.reject(wire(Sort(0),Sort(2)))
    def test_reject_bad_j_elimination(self):
        bad=J(Unit(),Star(),Id(Unit(),Var(1),Var(1)),Star(),Star(),Refl(Unit(),Star()))
        self.reject(wire(bad,Unit()))
    def test_reject_bad_pair_fibre(self):
        self.reject(wire(Pair(Unit(),Unit(),Sigma(Sort(0),Var(0))),Sigma(Sort(0),Var(0))))
    def test_reject_too_deep(self):
        t=['unit']
        for _ in range(MAX_DEPTH+1):t=['fst',t]
        self.reject(rewrite(self.base,term=t))
    def test_reject_too_many_nodes(self):
        t=['star']
        for _ in range(MAX_NODES):t=['app',['lam',['unit'],['var',0]],t]
        self.reject(rewrite(self.base,term=t))
    def test_reject_large_variable_index(self):
        self.reject(rewrite(self.base,term=['var',MAX_NODES+1]))
    def test_reject_bool_and_float_in_index(self):
        for n in (1.0,True,None,'0'):
            self.reject(rewrite(self.base,term=['var',n]))
    def test_random_mutations_never_gain_authority(self):
        rng=random.Random(0xC021)
        for _ in range(80):
            obj=json.loads(self.base)
            obj[rng.choice(('term','type'))]=[rng.choice(('admit','var','lambda','sort','trust')),
                                            rng.randrange(-5,1024)]
            blob=json.dumps(obj,sort_keys=True,separators=(',',':')).encode()
            self.assertNotEqual(review(blob).status,'REFERENCE_CHECKED')


if __name__=='__main__':unittest.main()
