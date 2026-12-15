"""Reference and negative-source checks for the Agda builtin scalar port."""
import json
import random
import unittest
from pathlib import Path
from builtin_scalar_reference import (
    REPLACEMENT,WORD_MODULUS,Positive,NegativeSuccessor,
    scalar, nat_to_char,char_to_nat,checked_text,text_to_bytes,uncons,
    from_chars,to_chars,encode_integer,decode_integer,
    word_from_nat,word_to_nat,integer_add,integer_mul,integer_sub, LiteralDictionary, LiteralError, resolve_literal,
)

ROOT=Path(__file__).resolve().parents[1]
UPSTREAM={
    'Agda.Builtin.Char':'Builtin/Char.mon',
    'Agda.Builtin.String':'Builtin/String.mon',
    'Agda.Builtin.Int':'Builtin/Int.mon',
    'Agda.Builtin.Word':'Builtin/Word.mon',
    'Agda.Builtin.FromNat':'Builtin/FromNat.mon',
    'Agda.Builtin.FromNeg':'Builtin/FromNeg.mon',
    'Agda.Builtin.FromString':'Builtin/FromString.mon',
    'Agda.Builtin.Equality.Rewrite':'Builtin/Equality/Rewrite.mon',
}

class TestReference(unittest.TestCase):
    def test_scalar_boundaries(self):
        for n in [0,1,0x7f,0x80,0xd7ff,0xe000,0xffff,0x10000,0x10ffff]:
            self.assertEqual(char_to_nat(nat_to_char(n)),n)
        for n in [-1,0x110000,0xd800,0xdfff]:
            with self.assertRaises(ValueError): scalar(n)
    def test_nat_to_char_agda_surrogate_and_modulus(self):
        for n in [0xd800,0xdbff,0xdc00,0xdfff]:
            self.assertEqual(ord(nat_to_char(n)),REPLACEMENT)
        for n in [0,1,0xd7ff,0xe000,0x10ffff,0x110000,0x110001,0x220000]:
            self.assertEqual(nat_to_char(n),nat_to_char(n % 0x110000))
        with self.assertRaises(ValueError): nat_to_char(-1)
    def test_invalid_char_rejected(self):
        for text in ['', 'ab', '\ud800']:
            with self.assertRaises(ValueError): char_to_nat(text)
    def test_valid_utf8_roundtrip(self):
        for text in ['', 'a', 'π', '中', '🙂', 'a\u0301', '🏳️‍🌈']:
            self.assertEqual(checked_text(text_to_bytes(text)),text)
            self.assertEqual(from_chars(to_chars(text)),text)
            self.assertEqual(list(text),to_chars(text))
    def test_malformed_utf8_rejected(self):
        for raw in [b'\xff',b'\xc0\xaf',b'\xed\xa0\x80',b'\xf4\x90\x80\x80',b'\xe2\x82']:
            with self.assertRaises(UnicodeError): checked_text(raw)
    def test_uncons_character_not_byte(self):
        self.assertIsNone(uncons(''))
        self.assertEqual(uncons('🙂a'),('🙂','a'))
        self.assertEqual(uncons('a\u0301'),('a','\u0301'))
        with self.assertRaises(ValueError): uncons('\ud800')
    def test_scalar_vs_grapheme(self):
        text='a\u0301'
        self.assertEqual(len(to_chars(text)),2)
        self.assertEqual(len(text_to_bytes(text)),3)
    def test_integer_normal_forms(self):
        for n in [-(10**120),-65,-2,-1,0,1,2,2**63,10**120]:
            rep=encode_integer(n)
            self.assertEqual(decode_integer(rep),n)
            self.assertEqual(type(rep),Positive if n>=0 else NegativeSuccessor)
        self.assertEqual(decode_integer(NegativeSuccessor(0)),-1)
        with self.assertRaises(ValueError): Positive(-1)
    def test_integer_arithmetic_all_signs(self):
        for a in [-999,-5,-1,0,1,5,999]:
            for b in [-101,-3,-1,0,1,3,101]:
                x,y=encode_integer(a),encode_integer(b)
                self.assertEqual(decode_integer(integer_add(x,y)),a+b)
                self.assertEqual(decode_integer(integer_mul(x,y)),a*b)
                self.assertEqual(decode_integer(integer_sub(x,y)),a-b)

    def test_word64_modulo(self):
        for n in [0,1,2**32,2**64-1,2**64,2**64+7,2**128+99]:
            self.assertEqual(word_to_nat(word_from_nat(n)),n%WORD_MODULUS)
        for n in [-1,2**64]:
            with self.assertRaises(ValueError): word_to_nat(n)
        with self.assertRaises(ValueError): word_from_nat(-1)
    def test_literal_constraints(self):
        nat=LiteralDictionary(int,lambda n:n>=0,int)
        self.assertEqual(resolve_literal(12,int,[nat]),12)
        for n in [-1]:
            with self.assertRaises(LiteralError): resolve_literal(n,int,[nat])
        with self.assertRaises(LiteralError): resolve_literal(3,int,[])
        with self.assertRaises(LiteralError): resolve_literal(3,int,[nat,nat])
        with self.assertRaises(LiteralError): resolve_literal(3,int,[nat],evidence=False)
    def test_random_integer_and_word_conversion(self):
        rng=random.Random(44)
        for _ in range(300):
            n=rng.randrange(-(2**160),2**160)
            self.assertEqual(decode_integer(encode_integer(n)),n)
            self.assertEqual(word_from_nat(abs(n)),abs(n)%WORD_MODULUS)

class TestSourceContracts(unittest.TestCase):
    def read(self,p): return (ROOT/p).read_text(encoding='utf-8')
    def test_all_modules_exist(self):
        for path in UPSTREAM.values():
            with self.subTest(path=path): self.assertIn('module ',self.read(path))
    def test_updated_inventory(self):
        data=json.loads(self.read('docs/agda-builtin-inventory.json'))
        for e in data['modules']:
            if e['upstream'] in UPSTREAM:
                self.assertEqual(e['monad_path'],UPSTREAM[e['upstream']])
                self.assertIn('native',e['status'])
        self.assertEqual(len(data['modules']),data['module_count'])
    def test_no_byte_char_alias(self):
        source=self.read('Builtin/Char.mon')
        self.assertIn('Text.Unicode.UnicodeScalar',source)
        self.assertNotIn('type Char = Data.Char.Char',source)
        self.assertIn('primitive primNatToChar',source)
    def test_unicode_string_refinement(self):
        s=self.read('Builtin/String.mon')
        self.assertIn('Text.Unicode.valid-utf8? text',s)
        self.assertIn('primStringUncons',s)
        self.assertIn('List Char',s)
        self.assertNotIn('data String :: Set',s)
    def test_unbounded_int_not_i64(self):
        s=self.read('Builtin/Int.mon')
        self.assertIn('data Int :: Set',s)
        self.assertIn('negsuc : Nat → Int',s)
        self.assertIn('difference (suc n) (suc m)   = difference n m',s)
        self.assertIn('negsuc n + negsuc m = negsuc (suc (n + m))',s)
        self.assertNotIn('type Int = Data.Int.Int',s)
    def test_modular_words(self):
        s=self.read('Builtin/Word.mon')
        self.assertIn('Data.Int.U64',s)
        self.assertIn('primWord64FromNat',s)
        self.assertIn('mod',s)
    def test_literal_constraints_proof_valued(self):
        for file,record in [('FromNat','Number'),('FromNeg','Negative'),('FromString','IsString')]:
            s=self.read('Builtin/'+file+'.mon')
            self.assertIn('record '+record,s)
            self.assertIn('Constraint',s)
            self.assertIn('Set ℓ',s)
            self.assertIn('{{_ : Constraint',s)
    def test_equality_rewrite_no_new_axiom(self):
        s=self.read('Builtin/Equality/Rewrite.mon')
        self.assertIn('rewrite P refl px = px',s)
        self.assertNotIn('postulate',s)
        self.assertNotIn('trustMe',s)
        self.assertIn('builtin REWRITE = Equality._≡_',s)
    def test_kernel_and_license_contract(self):
        s=self.read('docs/Monad-Agda-Builtin-Scalar-Literal-Contract.org')
        for word in ['Agda','Lean','unicode','Unicode','literal','kernel','license','UTF-8','I64','Word64','HIR']:
            self.assertIn(word,s)
    def test_gadt_colon_alignment(self):
        s=self.read('Builtin/Int.mon')
        self.assertIn('  pos    : Nat → Int',s)
        self.assertIn('  negsuc : Nat → Int',s)

if __name__=='__main__': unittest.main()
