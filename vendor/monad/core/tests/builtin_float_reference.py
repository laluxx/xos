"""Independent executable reference for the Cycle 45 scalar semantics.

Never issue logical equality proof terms from this model. Python floats here
supply the binary64 *behavioral* reference only, not Monad kernel evidence.
"""
from __future__ import annotations
import math
import struct
from fractions import Fraction

WORD_BITS = 64
WORD_MODULUS = 1 << WORD_BITS
SAFE_INTEGER_LIMIT = 1 << 53


def bits(x: float) -> int:
    return struct.unpack('>Q', struct.pack('>d', x))[0]


def from_bits(n: int) -> float:
    if not (0 <= n < WORD_MODULUS):
        raise ValueError('outside Word64')
    return struct.unpack('>d', struct.pack('>Q', n))[0]


def float_to_word64(x: float) -> int | None:
    # Only NaN collapses; signed zeros and infinities retain distinct bits.
    return None if math.isnan(x) else bits(x)


def numerical_eq(x: float, y: float) -> bool:
    return x == y


def numerical_ne(x: float, y: float) -> bool:
    return x != y


def numerical_lt(x: float, y: float) -> bool:
    return x < y


def logical_identity(x: float, y: float) -> bool:
    # The reference model collapses all NaN representations to one logical value.
    return float_to_word64(x) == float_to_word64(y)


def is_negative_zero(x: float) -> bool:
    return x == 0.0 and math.copysign(1.0, x) < 0


def is_safe_integer(x: float) -> bool:
    return math.isfinite(x) and x.is_integer() and abs(x) <= SAFE_INTEGER_LIMIT - 1


def round_maybe(x: float) -> int | None:
    return round(x) if math.isfinite(x) else None


def floor_maybe(x: float) -> int | None:
    return math.floor(x) if math.isfinite(x) else None


def ceil_maybe(x: float) -> int | None:
    return math.ceil(x) if math.isfinite(x) else None


def to_ratio(x: float) -> Fraction | None:
    return Fraction.from_float(x) if math.isfinite(x) else None


def decode(x: float) -> tuple[int,int] | None:
    if not math.isfinite(x):
        return None
    n, d = x.as_integer_ratio()
    if n == 0:
        return (0,0)
    exponent = -(d.bit_length()-1)
    while n % 2 == 0:
        n //= 2
        exponent += 1
    return n, exponent


def encode_exact(mantissa: int, exponent: int) -> float | None:
    # Reference-only EXACT encodability: upstream encode can accept rounded
    # results. This conservative model is used for exact-roundtrip tests only.
    if not isinstance(mantissa,int) or not isinstance(exponent,int):
        raise TypeError('integer mantissa/exponent required')
    if exponent >= 0:
        if exponent > 1024 and mantissa != 0:
            return None
        fraction = Fraction(mantissa << exponent, 1)
    else:
        if exponent < -1074 and mantissa != 0:
            # A large numerator might still be representable; this reference
            # deliberately declines rather than guesses.
            return None
        fraction = Fraction(mantissa, 1 << -exponent)
    try:
        candidate = float(fraction)
    except OverflowError:
        return None
    return candidate if math.isfinite(candidate) and Fraction.from_float(candidate) == fraction else None


def char_to_nat(c: str) -> int:
    if len(c) != 1 or 0xD800 <= ord(c) <= 0xDFFF:
        raise ValueError('not a single Unicode scalar')
    return ord(c)


def chars(text: str) -> list[str]:
    for c in text:
        char_to_nat(c)
    return list(text)


def text_from_chars(xs: list[str]) -> str:
    return ''.join(chr(char_to_nat(c)) for c in xs)


def word_add(x: int, y: int) -> int:
    if not (0 <= x < WORD_MODULUS and 0 <= y < WORD_MODULUS):
        raise ValueError('Word64 must be canonical')
    return (x+y) % WORD_MODULUS


def word_mul(x: int, y: int) -> int:
    if not (0 <= x < WORD_MODULUS and 0 <= y < WORD_MODULUS):
        raise ValueError('Word64 must be canonical')
    return (x*y) % WORD_MODULUS
