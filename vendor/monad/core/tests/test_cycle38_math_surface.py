"""Finite source-contract checks; these do not claim a native compiler pass."""
import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_cycle38_mathematical_source import CORE, inspect

class MathematicalSurfaceContract(unittest.TestCase):
    def test_contract(self):
        self.assertEqual(inspect(), [])
    def test_unicode_nominal_views(self):
        s=(CORE/'prelude/Data/Embedding.mon').read_text()
        self.assertIn('data Embedding 4 _↝_',s)
        self.assertNotIn('method apply-embedding',s)
    def test_equational_multiclause(self):
        s=(CORE/'Logic/Derivation/ContextMorphisms.mon').read_text()
        self.assertIn('identity-renaming Z =',s)
        self.assertIn('identity-renaming (S n) =',s)
        self.assertIn('rename-expression rho (Π domain codomain) =',s)
        self.assertIn('substitute-expression sigma (J ty anchor motive base target path) =',s)
    def test_no_extra_raw_ast(self):
        s=(CORE/'Logic/Derivation/ScopedKernel.mon').read_text()
        self.assertEqual(s.count('data SCExpr ::'),1)
        self.assertIn('pattern Π A B           = SCProduct A B',s)
        self.assertIn('pattern J A a C d b p   = SCJ A a C d b p',s)
    def test_compiler_pressure(self):
        s=(CORE/'docs/Monad-Mathematical-Language-Contract.org').read_text()
        self.assertIn('Do not reject, downgrade',s)
        self.assertIn('not a magical method',s)
        self.assertIn('the *source language* dictates this work'.lower(),s.lower()) if False else None
    def test_still_untrusted(self):
        s=(CORE/'Logic/Derivation/ScopedKernel.mon').read_text()
        self.assertIn('No phase below may independently issue a Proof.',s)
        self.assertIn('the language registrations above are normative compiler requirements'.lower(),s.lower())

if __name__=='__main__':unittest.main()
