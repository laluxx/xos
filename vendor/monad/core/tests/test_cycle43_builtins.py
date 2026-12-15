"""Source integrity and finite reference laws, NOT native compilation."""
import itertools,json,unittest
from pathlib import Path
from builtin_primitive_reference import Refl,Pair,j,add,minus,multiply,join,listfold,maybe_bind
ROOT=Path(__file__).resolve().parents[1]
PORTS={'Agda.Primitive':'Primitive.mon','Agda.Builtin.Bool':'Builtin/Bool.mon',
'Agda.Builtin.Nat':'Builtin/Nat.mon','Agda.Builtin.Equality':'Builtin/Equality.mon',
'Agda.Builtin.Sigma':'Builtin/Sigma.mon','Agda.Builtin.Unit':'Builtin/Unit.mon',
'Agda.Builtin.List':'Builtin/List.mon','Agda.Builtin.Maybe':'Builtin/Maybe.mon'}

class SourcePorts(unittest.TestCase):
    def read(self,name): return (ROOT/name).read_text()
    def test_upstream_inventory_complete(self):
        data=json.loads(self.read('docs/agda-builtin-inventory.json'))
        self.assertEqual(data['module_count'],41)
        self.assertEqual(len(data['modules']),41)
        self.assertEqual(len(set(e['upstream'] for e in data['modules'])),41)
        self.assertTrue(PORTS.items() <= {e['upstream']:e['monad_path'] for e in data['modules'] if e['monad_path']}.items())
    def test_all_ports_exist(self):
        for p in PORTS.values():
            self.assertTrue((ROOT/p).is_file(),p)
            self.assertIn('module ',self.read(p))
    def test_all_entries_have_valid_upstream_paths(self):
        data=json.loads(self.read('docs/agda-builtin-inventory.json'))
        for entry in data['modules']:
            self.assertTrue(entry['upstream_path'].startswith('src/data/lib/prim/Agda/'))
            self.assertTrue(entry['upstream_path'].endswith('.agda'))
    def test_trustme_excluded(self):
        entries=json.loads(self.read('docs/agda-builtin-inventory.json'))['modules']
        entry=next(e for e in entries if e['upstream']=='Agda.Builtin.TrustMe')
        self.assertIn('exclusion',entry['status']);self.assertFalse(entry['monad_path'])
    def test_no_second_canonical_primitive(self):
        for typ in ['Nat','Bool','List','Maybe']:
            text=self.read('Builtin/'+typ+'.mon')
            self.assertIn('type '+typ,text)
            self.assertNotIn('data '+typ+' ',text)
    def test_nat_is_aliased_to_existing_core(self):
        t=self.read('Builtin/Nat.mon')
        self.assertIn('type Nat = Data.Nat.Nat',t)
        self.assertIn('pattern zero  = Data.Nat.Z',t)
        self.assertIn('pattern suc n = Data.Nat.S n',t)
        self.assertIn('suc n - suc m = n - m',t)
    def test_bool_is_aliased_to_existing_core(self):
        t=self.read('Builtin/Bool.mon')
        self.assertIn('type Bool = Data.Bool.Bool',t)
        self.assertIn('pattern true  = Data.Bool.True',t)
        self.assertIn('pattern false = Data.Bool.False',t)
    def test_universes_not_axioms(self):
        t=self.read('Primitive.mon')
        for s in ['primitive Level : LevelUniv','primitive Set : (ℓ : Level)',
                  'primitive lsuc','primitive _⊔_']:
            self.assertIn(s,t)
        self.assertNotIn('\npostulate ',t)
    def test_equality_is_proof_relevant(self):
        t=self.read('Builtin/Equality.mon')
        self.assertIn('data Equality 4 _≡_',t)
        self.assertIn('refl : x ≡ x',t)
        self.assertIn('x ≡ y → Set ℓₚ',t)
        self.assertIn('J P base .x refl = base',t)
        self.assertIn('subst P refl px = px',t)
    def test_sigma_has_dependent_second_projection(self):
        t=self.read('Builtin/Sigma.mon')
        self.assertIn('(x : A) → B x → Sigma A B',t)
        self.assertIn('snd : (p : Sigma A B) → B (fst p)',t)
    def test_absurdity_requires_empty_pattern(self):
        t=self.read('Builtin/Empty.mon')
        self.assertIn('data Empty :: Set',t)
        self.assertIn('absurd P ()',t)
    def test_decidable_carries_proof(self):
        t=self.read('Builtin/Decidable.mon')
        self.assertIn('yes : P → Dec P',t)
        self.assertIn('no  : (P → ⊥) → Dec P',t)
        self.assertNotIn('\npostulate ',t)
    def test_no_trusted_certificate_constructor(self):
        for p in list(PORTS.values())+['Builtin/Empty.mon','Builtin/Decidable.mon']:
            text=self.read(p)
            for forbidden in ['SCAdmit :','TrustMe :','unsafe-axiom','admit :']:
                self.assertNotIn(forbidden,text)
    def test_agda_and_lean_compiler_contract(self):
        text=self.read('docs/Monad-Agda-Primitive-Builtin-Program.org')
        for word in ['Agda.cabal','Lean 4','universe','kernel','HIR','native','41']:
            self.assertIn(word,text)
    def test_source_unicode(self):
        for p in PORTS.values():
            self.assertIn('→',self.read(p))

class FiniteSemantics(unittest.TestCase):
    def test_add(self):
        for a,b in itertools.product(range(9),repeat=2):
            self.assertEqual(add(a,b),a+b)
    def test_multiply(self):
        for a,b in itertools.product(range(9),repeat=2):
            self.assertEqual(multiply(a,b),a*b)
    def test_truncated_subtraction(self):
        for a,b in itertools.product(range(9),repeat=2):
            self.assertEqual(minus(a,b),max(0,a-b))
    def test_nat_negative_rejected(self):
        for f in [add,minus,multiply]:
            with self.assertRaises(ValueError): f(-1,2)
    def test_level_max_monoid(self):
        for a,b,c in itertools.product(range(6),repeat=3):
            self.assertEqual(join(a,0),a)
            self.assertEqual(join(a,a),a)
            self.assertEqual(join(a,join(b,c)),join(join(a,b),c))
    def test_level_successor_distribution(self):
        for a,b in itertools.product(range(6),repeat=2):
            self.assertEqual(join(a,b)+1,join(a+1,b+1))
    def test_level_negative_rejected(self):
        with self.assertRaises(ValueError): join(-1,2)
    def test_J_only_reflexive_beta(self):
        for n in range(10):
            self.assertEqual(j(('base',n),source=n,target=n,proof=Refl(n)),('base',n))
    def test_J_malformed_rejected(self):
        for forged in [None,object(),(1,),Refl(3)]:
            with self.assertRaises(ValueError): j(4,source=2,target=2,proof=forged)
        with self.assertRaises(ValueError): j(4,source=2,target=3,proof=Refl(2))
    def test_sigma_pair(self):
        for a,b in itertools.product(range(7),repeat=2):
            pair=Pair(a,(a,b))
            self.assertEqual(pair.snd[0],pair.fst)
    def test_list_fold(self):
        for n in range(8):
            xs=list(range(n))
            self.assertEqual(listfold(lambda x,acc:x+acc,0,xs),sum(xs))
            self.assertEqual(listfold(lambda x,acc:[x]+acc,[],xs),xs)
    def test_maybe_bind(self):
        self.assertEqual(maybe_bind(3,lambda x:x+1),4)
        self.assertIsNone(maybe_bind(None,lambda x:x+1))
        self.assertIsNone(maybe_bind(3,lambda _:None))

if __name__=='__main__': unittest.main()
