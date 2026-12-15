"""Adversarial tests for untrusted reflection and scope-only observations."""
import json
import sys
import unittest
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parent))
from reflection_scope_reference import (inspect,load_canonical,
                                        InvalidReflectedSyntax,Result)

ARG={'visibility':'visible','relevance':'relevant','quantity':'quantity-ω'}
def arg(value,**kwargs): return {**ARG,**kwargs,'value':value}
def var(n): return {'kind':'var','index':n,'args':[]}
def lam(b): return {'kind':'lam','visibility':'visible','name':'x','body':b}
def lit(n): return {'kind':'lit','value':{'kind':'nat','value':n}}
def sort(n=0): return {'kind':'sort','sort':{'kind':'lit','level':n}}
def pi(a,b): return {'kind':'pi','name':'x','domain':arg(a),'body':b}
def clause(tel,ps,body): return {'kind':'clause','telescope':tel,'patterns':ps,'body':body}
def ty(n): return {'name':'x','type':arg(n)}
def plam(cs):return {'kind':'pat-lam','clauses':cs,'args':[]}

class ScopeTests(unittest.TestCase):
    def test_closed_lambda(self): self.assertEqual(inspect(lam(var(0))).status,'OBSERVED_SCOPED')
    def test_alpha_equivalent(self):
        a=lam(var(0)); b=lam(var(0));b['name']='different'
        self.assertEqual(inspect(a),inspect(b))
    def test_escaping_variable(self):
        self.assertEqual(inspect(var(0)).status,'REJECTED')
        self.assertIn('escaped',inspect(lam(var(1))).issue)
    def test_pi_domain_not_under_binder(self):
        self.assertEqual(inspect(pi(var(0),sort())).status,'REJECTED')
    def test_pi_codomain_under_binder(self):
        self.assertEqual(inspect(pi(sort(),var(0))).status,'OBSERVED_SCOPED')
    def test_binder_stack(self):
        self.assertEqual(inspect(lam(pi(var(0),var(1)))).status,'OBSERVED_SCOPED')
    def test_telescope_dependency_oldest_to_newest(self):
        cs=[clause([ty(sort()),ty(var(0))],[arg({'kind':'var','index':0})],var(1))]
        self.assertEqual(inspect(plam(cs)).status,'OBSERVED_SCOPED')
    def test_telescope_no_forward_reference(self):
        self.assertEqual(inspect(plam([clause([ty(var(0))],[],var(0))])).status,'REJECTED')
    def test_telescope_body_escape(self):
        self.assertEqual(inspect(plam([clause([ty(sort())],[],var(1))])).status,'REJECTED')
    def test_dot_pattern_uses_clause_scope(self):
        cs=[clause([ty(sort())],[arg({'kind':'dot','term':var(0)})],var(0))]
        self.assertEqual(inspect(plam(cs)).status,'OBSERVED_SCOPED')
    def test_absurd_clause_has_no_body(self):
        c={'kind':'absurd-clause','telescope':[ty(sort())],
           'patterns':[arg({'kind':'absurd','index':0})]}
        self.assertEqual(inspect(plam([c])).status,'OBSERVED_SCOPED')
        c['body']=var(0)
        self.assertEqual(inspect(plam([c])).status,'REJECTED')
    def test_clause_pattern_binder_reject(self):
        self.assertEqual(inspect(plam([clause([], [arg({'kind':'var','index':0})],sort())])).status,'REJECTED')
    def test_nested_con_pattern(self):
        cs=[clause([ty(sort())],[arg({'kind':'con','name':'Just','args':[arg({'kind':'var','index':0})]})],var(0))]
        self.assertEqual(inspect(plam(cs)).status,'OBSERVED_SCOPED')
    def test_arg_modality_validation(self):
        a=pi(sort(),sort());a['domain']['quantity']='garbage'
        self.assertEqual(inspect(a).status,'REJECTED')
        a['domain']['quantity']=[]
        self.assertEqual(inspect(a).status,'REJECTED')
    def test_hidden_instance_accepted(self):
        a=pi(sort(),sort());a['domain']['visibility']='instance′'
        a['domain']['relevance']='irrelevant';a['domain']['quantity']='quantity-0'
        self.assertEqual(inspect(a).status,'OBSERVED_SCOPED')
    def test_unsolved_meta_unknown(self):
        self.assertEqual(inspect({'kind':'meta','meta':'?m','args':[]}).status,'UNKNOWN')
    def test_unknown_syntax_unknown(self):self.assertEqual(inspect({'kind':'unknown'}).status,'UNKNOWN')
    def test_unknown_sort_unknown(self):
        self.assertEqual(inspect({'kind':'sort','sort':{'kind':'unknown'}}).status,'UNKNOWN')
    def test_unsupported_prop_unknown(self):
        self.assertEqual(inspect({'kind':'sort','sort':{'kind':'propLit','level':0}}).status,'UNKNOWN')
    def test_known_lit_set_passes(self): self.assertEqual(inspect(sort()).status,'OBSERVED_SCOPED')
    def test_huge_nat_is_unbounded(self):
        self.assertEqual(inspect(lit(10**200)).status,'OBSERVED_SCOPED')
    def test_word64_boundary(self):
        x={'kind':'lit','value':{'kind':'word64','value':2**64-1}}
        self.assertEqual(inspect(x).status,'OBSERVED_SCOPED')
        x['value']['value']=2**64
        self.assertEqual(inspect(x).status,'REJECTED')
    def test_bool_not_nat(self):
        x=lit(True)
        self.assertEqual(inspect(x).status,'REJECTED')
    def test_float_bits_not_nan_json(self):
        x={'kind':'lit','value':{'kind':'float','value':'7ff8000000000000'}}
        self.assertEqual(inspect(x).status,'OBSERVED_SCOPED')
        x['value']['value']=float('nan')
        self.assertEqual(inspect(x).status,'REJECTED')
    def test_unicode_scalar(self):
        x={'kind':'lit','value':{'kind':'char','value':'𝛌'}}
        self.assertEqual(inspect(x).status,'OBSERVED_SCOPED')
        x['value']['value']='\ud800'
        self.assertEqual(inspect(x).status,'REJECTED')
    def test_unexpected_fields_rejected(self):
        x=lam(var(0)); x['trusted']=True
        self.assertEqual(inspect(x).status,'REJECTED')
    def test_forged_authority_rejected(self):
        x={'kind':'con','name':'$trusted_PROOF','args':[]}
        self.assertEqual(inspect(x).status,'REJECTED')
    def test_infinite_budget_unknown(self):
        self.assertEqual(inspect(lam(lam(var(0))),fuel=1).status,'UNKNOWN')
    def test_malformed_kind_types_fail_closed(self):
        for kind in ([],{},0,False,None):
            self.assertEqual(inspect({'kind':kind}).status,'REJECTED')
            self.assertEqual(inspect({'kind':'sort','sort':{'kind':kind}}).status,'REJECTED')
            self.assertEqual(inspect({'kind':'lit','value':{'kind':kind,'value':0}}).status,'REJECTED')
    def test_malformed_fuzz_fails_closed(self):
        import random
        rng=random.Random(46)
        atoms=[None,0,1,-1,True,False,'', 'unknown','var','sort',[],{},[0], {'kind':'var'}]
        for _ in range(400):
            obj={'kind':rng.choice(['var','lit','sort','pi','lam','con','pat-lam','unknown'])}
            for field in rng.sample(['index','name','args','body','domain','sort','value',
                                     'clauses','visibility','meta'], rng.randrange(11)):
                obj[field]=rng.choice(atoms)
            outcome=inspect(obj,fuel=100)
            self.assertIn(outcome.status,{'REJECTED','UNKNOWN','OBSERVED_SCOPED'})
    def test_many_nodes_bounded(self):
        x=lit(1)
        for _ in range(50): x=lam(x)
        self.assertEqual(inspect(x,fuel=5).status,'UNKNOWN')
    def test_literal_constructor_names_not_proofs(self):
        self.assertEqual(inspect({'kind':'con','name':'refl','args':[]}).status,'OBSERVED_SCOPED')
        # Observation means *only* scoping, not that refl has a valid target.

class ArtifactTests(unittest.TestCase):
    def test_canonical_roundtrip(self):
        x=pi(sort(),lam(var(1)))
        raw=json.dumps(x,sort_keys=True,separators=(',',':'),ensure_ascii=False).encode()
        self.assertEqual(load_canonical(raw),x)
    def test_noncanonical_whitespace_rejected(self):
        with self.assertRaises(InvalidReflectedSyntax):load_canonical(b'{"kind": "unknown"}')
    def test_duplicate_keys_rejected(self):
        with self.assertRaises(InvalidReflectedSyntax):load_canonical(b'{"kind":"unknown","kind":"var"}')
    def test_nan_rejected(self):
        with self.assertRaises(InvalidReflectedSyntax):load_canonical(b'{"kind":NaN}')
    def test_invalid_utf8_rejected(self):
        with self.assertRaises(InvalidReflectedSyntax):load_canonical(b'\xff')
    def test_size_bounded(self):
        with self.assertRaises(InvalidReflectedSyntax):load_canonical(b'{}',byte_limit=1)

if __name__=='__main__': unittest.main()
