"""Independent executable semantics for Cycle 44.

This is a *reference*, not Monad native execution, a proof kernel, or an
Agda verification. It intentionally rejects malformed representations.
"""
from __future__ import annotations
from dataclasses import dataclass
import unicodedata

REPLACEMENT = 0xfffd
SCALAR_MODULUS = 0x110000
WORD_MODULUS = 1 << 64


def scalar(n: int) -> int:
    if not 0 <= n <= 0x10ffff or 0xd800 <= n <= 0xdfff:
        raise ValueError('not a Unicode scalar')
    return n


def nat_to_char(n: int) -> str:
    if n < 0:
        raise ValueError('negative Nat')
    cp = n % SCALAR_MODULUS
    return chr(cp if cp < 0xd800 or cp > 0xdfff else REPLACEMENT)


def char_to_nat(c: str) -> int:
    if len(c) != 1:
        raise ValueError('expected exactly one Unicode scalar')
    return scalar(ord(c))


def checked_text(raw: bytes) -> str:
    return raw.decode('utf-8', errors='strict')


def text_to_bytes(s: str) -> bytes:
    for c in s:
        scalar(ord(c))
    return s.encode('utf-8',errors='strict')


def uncons(s: str):
    text_to_bytes(s)
    return None if not s else (s[0], s[1:])


def from_chars(chars):
    return ''.join(nat_to_char(char_to_nat(c)) for c in chars)


def to_chars(s: str):
    text_to_bytes(s)
    return list(s)


@dataclass(frozen=True)
class Positive:
    value: int
    def __post_init__(self):
        if self.value < 0: raise ValueError('negative Nat constructor')


@dataclass(frozen=True)
class NegativeSuccessor:
    value: int
    def __post_init__(self):
        if self.value < 0: raise ValueError('negative Nat constructor')


def decode_integer(v):
    if isinstance(v,Positive): return v.value
    if isinstance(v,NegativeSuccessor): return -(v.value + 1)
    raise TypeError('no arbitrary unbounded integer representation')


def encode_integer(n: int):
    return Positive(n) if n >= 0 else NegativeSuccessor(-n-1)


def integer_add(x, y):
    return encode_integer(decode_integer(x) + decode_integer(y))


def integer_mul(x, y):
    return encode_integer(decode_integer(x) * decode_integer(y))


def integer_sub(x, y):
    return encode_integer(decode_integer(x) - decode_integer(y))


def word_from_nat(n: int):
    if n < 0: raise ValueError('negative Nat')
    return n % WORD_MODULUS


def word_to_nat(n: int):
    if not 0 <= n < WORD_MODULUS:
        raise ValueError('invalid Word64')
    return n


class LiteralError(Exception): pass

@dataclass(frozen=True)
class LiteralDictionary:
    domain: type
    constraint: object
    decode: object


def resolve_literal(value, expected: type, dictionaries, *, evidence=None):
    candidates=[dictionary for dictionary in dictionaries if dictionary.domain is expected]
    if len(candidates) != 1:
        raise LiteralError('missing or ambiguous instance')
    dictionary=candidates[0]
    if not dictionary.constraint(value):
        raise LiteralError('unsatisfied literal constraint')
    # The model uses a Boolean predicate. Monad MUST typecheck a proof term.
    if evidence is False:
        raise LiteralError('invalid evidence')
    return dictionary.decode(value)
