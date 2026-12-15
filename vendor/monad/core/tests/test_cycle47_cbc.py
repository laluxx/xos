"""Cycle 47 positive/negative/reference and independent replay checks."""
import unittest
from dataclasses import replace
from cycle47_cbc_reference import (
    BASE, Arrow, Budget, Derivation, Term, Ty, check, infer, replay,
    review_artifact, NoDerivation, OutOfFuel,
)

I = {'tag':'ι'}
def a(x=I,y=I): return {'tag':'⇒','domain':x,'codomain':y}
def v(i): return {'tag':'var','index':i}
def lam(body):return {'tag':'lam','body':body}
def ann(term,ty):return {'tag':'annotate','term':term,'type':ty}
def app(f,x):return {'tag':'app','function':f,'argument':x}
def art(term,ty=I,context=None):
    return {'version':1,'context':[] if context is None else context,'term':term,'expected':ty}

class CbCReference(unittest.TestCase):
    def success(self,term,ty,context=None):
        out=review_artifact(art(term,ty,context))
        self.assertEqual(out.status,'REFERENCE_DERIVATION',out.reason)
        self.assertTrue(replay(out.derivation, Budget(512)))
        return out.derivation
    def reject(self,doc):
        out=review_artifact(doc)
        self.assertEqual(out.status,'REJECTED',out.reason)

    def test_closed_identity(self):
        d=self.success(lam(v(0)),a())
        self.assertEqual(d.rule,'abstraction')
        self.assertEqual(d.premises[0].rule,'variable')

    def test_closed_identity_annotated(self):
        self.success(ann(lam(v(0)),a()),a())

    def test_application_with_annotation(self):
        self.success(app(ann(lam(v(0)),a(a(),a())),ann(lam(v(0)),a())),a())

    def test_combinator_k(self):
        self.success(lam(lam(v(1))),a(I,a(I,I)))

    def test_application_in_context(self):
        self.success(app(v(1),v(0)),I,context=[a(),I])

    def test_newest_debruijn(self):
        self.success(v(0),I,context=[a(),I])
        self.success(v(1),a(),context=[a(),I])

    def test_noninferable_lambda(self):
        with self.assertRaises(NoDerivation): infer((),Term('lam',(Term('var',(0,)),)),Budget(50))

    def test_application_head_not_arrow(self):
        self.reject(art(app(v(0),v(0)),I,[I]))

    def test_context_mismatch(self):
        self.reject(art(v(0),a(),[I]))

    def test_escaped_index(self):
        self.reject(art(v(2),I,[I]))

    def test_lambda_non_arrow(self):
        self.reject(art(lam(v(0)),I))

    def test_wrong_argument_type(self):
        self.reject(art(app(v(1),v(0)),I,[a(a(),I),I]))

    def test_untyped_annotation_is_rejected(self):
        self.reject(art(ann(lam(v(1)),a()),a()))

    def test_bad_version(self):
        x=art(v(0),I,[I]);x['version']=2;self.reject(x)

    def test_forged_authority_field(self):
        x=art(v(0),I,[I]);x['trusted']=True;self.reject(x)

    def test_forged_axiom_field(self):
        x=art(v(0),I,[I]);x['axiom']='anything';self.reject(x)

    def test_bad_type(self):
        x=art(v(0),{'tag':'⇒','domain':I},[I]);self.reject(x)

    def test_bad_index_bool(self):
        self.reject(art(v(True),I,[I]))

    def test_bad_index_negative(self):
        self.reject(art(v(-1),I,[I]))

    def test_unknown_constructor(self):
        self.reject(art({'tag':'postulate'},I))

    def test_unknown_meta(self):
        self.reject(art({'tag':'meta','name':'?0'},I))

    def test_noncanonical_additional_type_field(self):
        x=art(v(0),{'tag':'ι','certified':True},[I]);self.reject(x)

    def test_unknown_empty_budget(self):
        self.assertEqual(review_artifact(art(v(0),I,[I]),fuel=0).status,'UNKNOWN')

    def test_unknown_small_budget(self):
        self.assertEqual(review_artifact(art(lam(v(0)),a()),fuel=5).status,'UNKNOWN')

    def test_budget_invalid(self):
        self.assertEqual(review_artifact(art(v(0),I,[I]),fuel=-1).status,'REJECTED')

    def test_replay_wrong_type_fails(self):
        proof=self.success(lam(v(0)),a())
        self.assertFalse(replay(replace(proof,ty=BASE),Budget(512)))

    def test_replay_wrong_context_fails(self):
        proof=self.success(lam(v(0)),a())
        self.assertFalse(replay(replace(proof,ctx=(BASE,)),Budget(512)))

    def test_replay_wrong_premise_fails(self):
        proof=self.success(lam(v(0)),a())
        bad=replace(proof.premises[0],ty=Arrow(BASE,BASE))
        self.assertFalse(replay(replace(proof,premises=(bad,)),Budget(512)))

    def test_replay_forged_rule_fails(self):
        proof=self.success(lam(v(0)),a())
        self.assertFalse(replay(replace(proof,rule='unchecked'),Budget(512)))

    def test_replay_forged_variable_negative_fails(self):
        fake=Derivation('variable',(BASE,),Term('var',(-1,)),BASE)
        self.assertFalse(replay(fake,Budget(512)))

    def test_deep_term_work_budget(self):
        t=v(0)
        for _ in range(200): t=ann(t,I)
        self.assertEqual(review_artifact(art(t,I,[I]),fuel=40).status,'UNKNOWN')

    def test_immutability(self):
        proof=self.success(lam(v(0)),a())
        with self.assertRaises(Exception):proof.rule='unsafe'

    def test_same_term_allows_distinct_contexts(self):
        self.success(v(0),I,[I])
        self.success(v(0),I,[a(),I])
        self.reject(art(v(0),I,[I,a()]))

if __name__=='__main__': unittest.main()
