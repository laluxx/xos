"""Cycle 52 bounded, adversarial *reference* vertical-slice acceptance tests."""
from __future__ import annotations
import json
import random
import unittest
from dataclasses import replace
from unittest.mock import patch

import cycle52_convergence_reference as c
import cycle51_transactional_reference as tx
import cycle50_dependent_modal_reference as dm
import dual_kernel_reference as dual
import kernel_artifact_reference as wire
import scoped_kernel_reference as sk

U=sk.Unit(); S=sk.Star(); ID=sk.Id(U,S,S); R=sk.Refl(U,S)


def j_example():
    motive=sk.Id(sk.Id(U,S,sk.Var(1)),sk.Var(0),sk.Var(0))
    value=sk.J(U,S,motive,sk.Refl(ID,R),S,R)
    return value,sk.Id(ID,R,R)


class EvaluationPath(unittest.TestCase):
    def test_closed_typed_evaluation_artifact(self):
        result=c.run(c.evaluation_request((),sk.App(sk.Lam(U,sk.Var(0)),S),U,()))
        self.assertEqual(result.status,'REFERENCE_EVALUATED')
        self.assertEqual(result.phase,'evaluation+dual-review')
        self.assertEqual(wire.decode(result.artifacts[0]).term,S)
        self.assertEqual(dual.compare(result.artifacts[0]).status,'AGREED_REFERENCE_CHECKED')
        self.assertIn('no native proof authority',result.detail)

    def test_open_context_instantiation(self):
        ctx=(U,sk.Id(U,S,sk.Var(0)))
        result=c.run(c.evaluation_request(ctx,sk.Var(0),sk.Id(U,S,sk.Var(1)),(S,R)))
        self.assertEqual(result.status,'REFERENCE_EVALUATED')
        self.assertEqual(wire.decode(result.artifacts[0]).term,R)
        self.assertEqual(wire.decode(result.artifacts[0]).goal,ID)

    def test_relevant_j_motive(self):
        term,typ=j_example()
        r=c.run(c.evaluation_request((),term,typ,()))
        self.assertEqual(r.status,'REFERENCE_EVALUATED')
        self.assertEqual(wire.decode(r.artifacts[0]).term,sk.Refl(ID,R))

    def test_sigma_projection(self):
        pair=sk.Pair(S,S,sk.Sigma(U,U))
        result=c.run(c.evaluation_request((),sk.Fst(pair),U,()))
        self.assertEqual(result.status,'REFERENCE_EVALUATED')
        self.assertEqual(wire.decode(result.artifacts[0]).term,S)

    def test_wrong_environment_rolls_back(self):
        engine=tx.Elaborator()
        r=c.run(c.evaluation_request((U,),sk.Var(0),U,(U,)),engine=engine)
        self.assertEqual(r.status,'REJECTED')
        self.assertEqual((r.revision,engine.published()),(0,()))

    def test_invalid_dependent_type_rejected(self):
        self.assertEqual(c.run(c.evaluation_request((),S,sk.Sort(0),())).status,'REJECTED')

    def test_illegal_universe_rejected(self):
        self.assertEqual(c.run(c.evaluation_request((),sk.Sort(0),sk.Sort(0),())).status,'REJECTED')

    def test_unknown_budget_no_artifacts(self):
        r=c.run(c.evaluation_request((),sk.Lam(U,sk.Var(0)),sk.Pi(U,U),()),budget=1)
        self.assertEqual(r.status,'UNKNOWN')
        self.assertFalse(r.artifacts)

    def test_reference_disagreement_fails_closed(self):
        with patch.object(c.dual,'compare',return_value=dual.Comparison('DISAGREEMENT','REFERENCE_CHECKED','REJECTED')):
            r=c.run(c.evaluation_request((),S,U,()))
        self.assertEqual(r.status,'DISAGREEMENT')
        self.assertEqual(r.revision,0)
        self.assertFalse(r.artifacts)

    def test_reference_unknown_fails_closed(self):
        with patch.object(c.dual,'compare',return_value=dual.Comparison('UNKNOWN','REFERENCE_CHECKED','UNKNOWN')):
            r=c.run(c.evaluation_request((),S,U,()))
        self.assertEqual(r.status,'UNKNOWN')
        self.assertEqual(r.revision,0)

    def test_random_identity_beta(self):
        rng=random.Random(0xC052)
        for _ in range(15):
            n=rng.randrange(1,9)
            term=S
            for _ in range(n):term=sk.App(sk.Lam(U,sk.Var(0)),term)
            r=c.run(c.evaluation_request((),term,U,()))
            self.assertEqual(r.status,'REFERENCE_EVALUATED')
            self.assertEqual(wire.decode(r.artifacts[0]).term,S)


class PublicationPath(unittest.TestCase):
    def test_checked_atomic_publication(self):
        engine=tx.Elaborator()
        defs=(('unit',U,S),('id',sk.Pi(U,U),sk.Lam(U,sk.Var(0))))
        r=c.run(c.publication_request(defs),engine=engine)
        self.assertEqual(r.status,'REFERENCE_PUBLISHED')
        self.assertEqual(len(r.artifacts),2)
        self.assertEqual(len(engine.published()),2)
        self.assertTrue(all(d.state=='DEFINED' for d in engine.published()))

    def test_invalid_second_declaration_rolls_back_all(self):
        engine=tx.Elaborator()
        defs=(('unit',U,S),('incorrect',U,U))
        r=c.run(c.publication_request(defs),engine=engine)
        self.assertEqual(r.status,'REJECTED')
        self.assertEqual(engine.published(),())
        self.assertEqual(r.artifacts,())

    def test_disagreement_rolls_back_all(self):
        engine=tx.Elaborator()
        with patch.object(c.dual,'compare',return_value=dual.Comparison('DISAGREEMENT','REFERENCE_CHECKED','REJECTED')):
            r=c.run(c.publication_request((('x',U,S),)),engine=engine)
        self.assertEqual((r.status,engine.published()),('DISAGREEMENT',()))

    def test_rollback_does_not_overwrite_previous_published(self):
        engine=tx.Elaborator()
        first=c.run(c.publication_request((('unit',U,S),)),engine=engine)
        self.assertEqual(first.status,'REFERENCE_PUBLISHED')
        second=c.run(c.publication_request((('bad',U,U),)),engine=engine)
        self.assertEqual(second.status,'REJECTED')
        self.assertEqual(tuple(d.name.hint for d in engine.published()),('unit',))
        self.assertEqual(second.revision,first.revision)

    def test_no_duplicate_names(self):
        r=c.run(c.publication_request((('x',U,S),('x',U,S))))
        self.assertEqual(r.status,'REJECTED')

    def test_no_unsafe_postulate_or_global_dependencies(self):
        blob=c.publication_request((('axiom',U,sk.Var(0)),))
        self.assertEqual(c.run(blob).status,'REJECTED')

    def test_reject_invalid_publication_names(self):
        for bad in ('', 'x.y','e\u0301','0bad','a b'):
            with self.subTest(name=bad):
                blob=c.publication_request(((bad,U,S),))
                self.assertEqual(c.run(blob).status,'REJECTED')

    def test_too_many_declarations(self):
        items=tuple((f'n{i}',U,S) for i in range(17))
        self.assertEqual(c.run(c.publication_request(items)).status,'REJECTED')


class WireSafety(unittest.TestCase):
    def setUp(self):self.base=c.evaluation_request((),S,U,())
    def assertRejected(self,blob):
        result=c.run(blob)
        self.assertEqual(result.status,'REJECTED',(blob,result))
        self.assertEqual(result.artifacts,())

    def _edited(self,**kwargs):
        obj=json.loads(self.base)
        obj.update(kwargs)
        return c._canonical(obj)

    def test_canonical_roundtrip(self):
        self.assertEqual(c._canonical(json.loads(self.base)),self.base)

    def test_forged_authority_fields_rejected(self):
        for k in ('proof','trusted','native_kernel_certified','certificate','runTC','axiom'):
            self.assertRejected(self._edited(**{k:True}))

    def test_noncanonical_rejected(self):
        self.assertRejected(self.base+b'\n')
        self.assertRejected(json.dumps(json.loads(self.base),indent=2).encode())

    def test_duplicate_json_key_rejected(self):
        self.assertRejected(self.base.replace(b'"type":["unit"]',b'"type":["unit"],"type":["unit"]'))

    def test_non_json_literals_rejected(self):
        self.assertRejected(self.base.replace(b'["star"]',b'NaN'))

    def test_malformed_utf8_rejected(self):self.assertRejected(self.base+b'\xff')

    def test_unknown_opcode_rejected(self):self.assertRejected(self._edited(operation='evalTC'))

    def test_escaping_context_rejected(self):self.assertRejected(self._edited(term=['var',0]))

    def test_unrecognized_tag_rejected(self):self.assertRejected(self._edited(term=['admit']))

    def test_invalid_machine_bool_index(self):self.assertRejected(self._edited(term=['var',True]))

    def test_large_request_rejected(self):self.assertRejected(self.base+b' '*(c.MAX_BYTES+1))

    def test_wrong_environment_shape(self):self.assertRejected(self._edited(environment=[['star']]))

    def test_invalid_budget(self):
        for n in (0,-1,True,2_000_000,'100'):
            self.assertEqual(c.run(self.base,budget=n).status,'REJECTED')

    def test_random_mutations_never_issue_authority(self):
        rng=random.Random(52)
        for _ in range(40):
            obj=json.loads(self.base)
            obj[rng.choice(('term','type','format'))] = rng.choice((None,0,True,['proof'],['var',0],['sort',999]))
            r=c.run(c._canonical(obj))
            self.assertNotIn(r.status,('REFERENCE_EVALUATED','REFERENCE_PUBLISHED'))


if __name__=='__main__':unittest.main()
