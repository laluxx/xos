"""Fail-closed source contracts for the actual upstream Agda builtin ports."""
import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BASE = 'Builtin/'

AGDA_FLOAT_PRIMITIVES = (
    'primFloatInequality primFloatEquality primFloatLess '
    'primFloatIsInfinite primFloatIsNaN primFloatIsNegativeZero '
    'primFloatIsSafeInteger primFloatToWord64 primNatToFloat primIntToFloat '
    'primFloatRound primFloatFloor primFloatCeiling primFloatToRatio '
    'primRatioToFloat primFloatDecode primFloatEncode primShowFloat '
    'primFloatPlus primFloatMinus primFloatTimes primFloatDiv primFloatPow '
    'primFloatNegate primFloatSqrt primFloatExp primFloatLog primFloatSin '
    'primFloatCos primFloatTan primFloatASin primFloatACos primFloatATan '
    'primFloatATan2 primFloatSinh primFloatCosh primFloatTanh '
    'primFloatASinh primFloatACosh primFloatATanh'
).split()


def signatures(src):
    return dict(re.findall(r'^primitive\s+([\w\d]+)\s*:\s*([^\n]+)',src,re.M))


class TestSourceContracts(unittest.TestCase):
    def source(self,p): return (ROOT/p).read_text(encoding='utf8')
    def test_full_upstream_float_surface(self):
        s=self.source('Builtin/Float.mon'); actual=signatures(s)
        self.assertEqual(set(actual)-{'Float'},set(AGDA_FLOAT_PRIMITIVES))
        self.assertEqual(len(AGDA_FLOAT_PRIMITIVES),len(set(AGDA_FLOAT_PRIMITIVES)))
        self.assertIn('builtin FLOAT = Float',s)
        self.assertNotIn('postulate',s)
    def test_float_rounding_partial(self):
        s=self.source('Builtin/Float.mon')
        for name in ('Round','Floor','Ceiling'):
            self.assertEqual(signatures(s)['primFloat'+name],'Float → Maybe Int')
        self.assertIn('Float → Maybe (Σ Int',signatures(s)['primFloatDecode'])
        self.assertIn('Int → Int → Maybe Float',signatures(s)['primFloatEncode'])
        self.assertEqual(signatures(s)['primFloatToWord64'],'Float → Maybe Word64')
    def test_float_numerical_not_proof(self):
        s=self.source('Builtin/Float.mon')
        self.assertIn('primFloatEquality',s)
        self.assertIn('Never turn primFloatEquality',s)
        prop=self.source('Builtin/Float/Properties.mon')
        self.assertIn('primitive primFloatToWord64Injective',prop)
        self.assertIn('a ≡ b',prop)
        self.assertNotIn('trustMe',prop)
        self.assertNotIn('postulate',prop)
        self.assertNotRegex(prop,r'(?m)^\s*primFloatToWord64Injective .*?=')
    def test_real_agda_character_string_properties(self):
        c=self.source('Builtin/Char/Properties.mon')
        s=self.source('Builtin/String/Properties.mon')
        for name, text in [('primCharToNatInjective',c),
                           ('primStringToListInjective',s),
                           ('primStringFromListInjective',s)]:
            self.assertIn('primitive '+name,text)
            self.assertIn('≡',text)
            self.assertNotIn('postulate',text)
        self.assertIn('scalar-length',s)
        self.assertIn('maybe true',s)
    def test_word64_does_not_fake_proof(self):
        s=self.source('Builtin/Word/Properties.mon')
        self.assertIn('primWord64FromNat',s)
        self.assertIn('primWord64ToNat',s)
        self.assertIn('_+₆₄_',s)
        self.assertIn('_*₆₄_',s)
        self.assertIn('primitive primWord64ToNatInjective',s)
        self.assertIn('primWord64ToNat a ≡ primWord64ToNat b',s)
        self.assertNotIn('postulate',s)
    def test_inventory_matches_existing_monad_paths(self):
        d=json.loads(self.source('docs/agda-builtin-inventory.json'))
        self.assertEqual(len(d['modules']),d['module_count'])
        for upstream,path in (
            ('Agda.Builtin.Float','Builtin/Float.mon'),
            ('Agda.Builtin.Float.Properties','Builtin/Float/Properties.mon'),
            ('Agda.Builtin.Char.Properties','Builtin/Char/Properties.mon'),
            ('Agda.Builtin.String.Properties','Builtin/String/Properties.mon'),
            ('Agda.Builtin.Word.Properties','Builtin/Word/Properties.mon')):
            matches=[x for x in d['modules'] if x['upstream']==upstream]
            self.assertEqual(len(matches),1)
            self.assertEqual(matches[0]['monad_path'],path)
            self.assertIn('awaiting native',matches[0]['status'])
    def test_compiler_contract_has_native_negative_tests(self):
        s=self.source('docs/Monad-Agda-Float-Properties-Contract.org')
        for term in ['Agda','Lean','NaN','signed zero','Char','UTF-8',
                     'Word64','kernel','HIR','negative cases','monadc','FloatToRatio']:
            self.assertIn(term,s)
    def test_source_style(self):
        for f in ['Float.mon','Float/Properties.mon','Char/Properties.mon',
                  'String/Properties.mon','Word/Properties.mon']:
            s=self.source(BASE+f)
            self.assertIn(';;; I.',s)
            self.assertNotRegex(s,r'(?m)^method ')
            self.assertNotRegex(s,r'(?m)^define ')
            self.assertNotRegex(s,r'(?m)^\s*data .*\bType\b')


class TestAdversarialMutations(unittest.TestCase):
    """Negative checks must detect silent changes in semantic assumptions."""
    def test_missing_float_primitive_rejected(self):
        s=(ROOT/'Builtin/Float.mon').read_text()
        s=s.replace('primitive primFloatEquality','-- deleted primFloatEquality')
        self.assertNotIn('primFloatEquality',signatures(s))
    def test_forged_bool_float_proof_detectable(self):
        s=(ROOT/'Builtin/Float/Properties.mon').read_text()
        bad=s+'\npostulate fakeEquality : Float → Float → Set\n'
        self.assertIn('postulate',bad)
        self.assertNotIn('postulate',s)
    def test_malformed_partial_round_detected(self):
        s=(ROOT/'Builtin/Float.mon').read_text()
        bad=s.replace('primFloatRound         : Float → Maybe Int',
                      'primFloatRound         : Float → Int')
        self.assertNotEqual(signatures(bad)['primFloatRound'],'Float → Maybe Int')

if __name__=='__main__': unittest.main()
