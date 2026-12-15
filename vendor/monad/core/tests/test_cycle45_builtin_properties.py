"""Cycle 45: dynamic reference regressions and negative semantic cases."""
import math
import random
import unittest
from fractions import Fraction
from builtin_float_reference import (
    WORD_MODULUS, bits, from_bits, float_to_word64, numerical_eq,
    numerical_ne, numerical_lt, logical_identity, is_negative_zero,
    is_safe_integer, round_maybe, floor_maybe, ceil_maybe, to_ratio,
    decode, encode_exact, char_to_nat, chars, text_from_chars,
    word_add, word_mul)


class TestFloatIdentity(unittest.TestCase):
    def test_nan_logical_identity_not_numerical_equality(self):
        xs=[float('nan'), from_bits(0x7ff8000000000001),
            from_bits(0xfff8000000000007)]
        for x in xs:
            self.assertFalse(numerical_eq(x,x))
            self.assertTrue(numerical_ne(x,x))
            self.assertFalse(numerical_lt(x,x))
            self.assertIsNone(float_to_word64(x))
        for x in xs:
            for y in xs: self.assertTrue(logical_identity(x,y))
    def test_signed_zero_remains_distinct(self):
        self.assertTrue(numerical_eq(+0.0,-0.0))
        self.assertFalse(logical_identity(+0.0,-0.0))
        self.assertFalse(is_negative_zero(+0.0))
        self.assertTrue(is_negative_zero(-0.0))
        self.assertEqual(float_to_word64(+0.0),0)
        self.assertEqual(float_to_word64(-0.0),1<<63)
    def test_infinities_and_subnormals_have_unique_bits(self):
        for n in [0x0000000000000001,0x8000000000000001,
                  0x7fefffffffffffff,0xffefffffffffffff,
                  0x7ff0000000000000,0xfff0000000000000]:
            self.assertEqual(float_to_word64(from_bits(n)),n)
        self.assertFalse(logical_identity(math.inf,-math.inf))
    def test_round_floor_ceil_partiality(self):
        for x in [float('nan'), math.inf, -math.inf]:
            self.assertIsNone(round_maybe(x))
            self.assertIsNone(floor_maybe(x))
            self.assertIsNone(ceil_maybe(x))
            self.assertIsNone(decode(x))
            self.assertIsNone(to_ratio(x))
        self.assertEqual([round_maybe(x) for x in [0.5,1.5,2.5,-1.5]], [0,2,2,-2])
        self.assertEqual([floor_maybe(x) for x in [-1.2,1.8]], [-2,1])
        self.assertEqual([ceil_maybe(x) for x in [-1.2,1.8]], [-1,2])
    def test_safe_integer_boundaries(self):
        for n in [0.,-0.,2.**53-1,-(2.**53-1)]:
            self.assertTrue(is_safe_integer(n))
        for n in [2.**53, -2.**53, 0.25, math.inf, math.nan]:
            self.assertFalse(is_safe_integer(n))
    def test_exact_finite_decode(self):
        for f in [1.,-1.,1.5,-2.5, 2.**-1074, -2.**-1074,2.**100]:
            pair=decode(f)
            self.assertIsNotNone(pair)
            self.assertEqual(pair[0] % 2,1)
            self.assertEqual(encode_exact(*pair),f)
            self.assertEqual(to_ratio(f),Fraction.from_float(f))
    def test_random_bitwise_roundtrip(self):
        r=random.Random(45)
        for _ in range(600):
            n=r.getrandbits(64)
            x=from_bits(n)
            if math.isnan(x):
                self.assertIsNone(float_to_word64(x))
            else:
                self.assertEqual(float_to_word64(x),n)


class TestUnicodeAndWord(unittest.TestCase):
    def test_char_injective_across_unicode_planes(self):
        values=['A','ß','π','中','\U0001f642','\x00','\U0010ffff']
        self.assertEqual(len(set(map(char_to_nat,values))),len(values))
        for c in values: self.assertEqual(chr(char_to_nat(c)),c)
        for c in ['\ud800','\udfff','ab','']:
            with self.assertRaises(ValueError): char_to_nat(c)
    def test_string_injection_not_byte_count(self):
        samples=['','a','π','中','🙂','a\u0301','🇮🇹']
        for s in samples:
            self.assertEqual(text_from_chars(chars(s)),s)
        self.assertNotEqual(chars('π'),chars('x'))
        self.assertEqual(len(chars('a\u0301')),2)
        self.assertEqual(len('π'.encode()),2)
    def test_word64_modular_laws(self):
        r=random.Random(451)
        xs=[0,1,2,WORD_MODULUS-1, 2**63, 99]
        for _ in range(200): xs.append(r.randrange(WORD_MODULUS))
        for i in range(100):
            x,y,z=xs[i],xs[i+1],xs[i+2]
            self.assertEqual(word_add(word_add(x,y),z),word_add(x,word_add(y,z)))
            self.assertEqual(word_mul(x,word_add(y,z)),word_add(word_mul(x,y),word_mul(x,z)))
        self.assertEqual(word_add(WORD_MODULUS-1,1),0)
        self.assertEqual(word_mul(2**63,2),0)
        for bad in [-1,WORD_MODULUS]:
            with self.assertRaises(ValueError): word_add(bad,0)

if __name__=='__main__': unittest.main()
