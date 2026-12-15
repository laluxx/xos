"""Adversarial source contract tests for injection GADT/module ownership."""
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from shutil import copy2
from check_cycle33_module_ownership import REQUIRED, inspect

ROOT=Path(__file__).resolve().parents[1]

class ModuleOwnership(unittest.TestCase):
    def test_clean_source(self): self.assertEqual(inspect(ROOT), [])
    def mutate(self, rel, old, new):
        with TemporaryDirectory() as d:
            dest=Path(d)
            for p in REQUIRED:
                (dest/p).parent.mkdir(parents=True,exist_ok=True)
                copy2(ROOT/p,dest/p)
            p=dest/rel; s=p.read_text('utf8');self.assertIn(old,s)
            p.write_text(s.replace(old,new,1),encoding='utf8')
            self.assertNotEqual(inspect(dest),[],f'undetected mutation: {rel} {old!r}')
    def test_drop_injection_type(self):
        self.mutate('prelude/Data/Injection.mon','data Injection :: Type -> Type -> Type','data Wrong :: Type -> Type -> Type')
    def test_drop_embedding_type(self):
        self.mutate('prelude/Data/Embedding.mon','data Embedding :: Type -> Type -> Type','data Wrong :: Type -> Type -> Type')
    def test_drop_finite_map_type(self):
        self.mutate('prelude/Data/FiniteMap.mon','data FiniteMap :: Nat -> Nat -> Type','data Wrong :: Nat -> Nat -> Type')
    def test_drop_setoid_type(self):
        self.mutate('prelude/Data/DecidableSetoid.mon','data DecidableSetoid :: Nat -> Type','data Wrong :: Nat -> Type')
    def test_forge_arbitrary_constructor(self):
        self.mutate('prelude/Data/Injection.mon',
                    '  ComposeInjection : Injection a b -> Injection b c -> Injection a c',
                    '  UnsafeInjection : (a -> b) -> Injection a b')
    def test_duplicate_or_missing_composition(self):
        self.mutate('prelude/Data/Injection.mon',
                    'apply-injection second (apply-injection first x)',
                    'apply-injection first (apply-injection second x)')
    def test_unsound_skip(self):
        self.mutate('prelude/Data/Injection.mon',
                    '(SkipFinInjection hole) x -> insert-index hole x',
                    '(SkipFinInjection hole) x -> x')
    def test_embedding_discarding_evidence(self):
        self.mutate('prelude/Data/Embedding.mon',
                    'AsEmbedding : Injection a b -> Embedding a b',
                    'AsEmbedding : (a -> b) -> Embedding a b')
    def test_unchecked_setoid_relation(self):
        self.mutate('prelude/Data/DecidableSetoid.mon',
                    '  UniversalFinSetoid : DecidableSetoid n',
                    '  GeneralSetoid : (Fin n -> Fin n -> Bool) -> DecidableSetoid n')
    def test_missing_module_ownership(self):
        self.mutate('prelude/Data/FiniteMap.mon','module Data.FiniteMap','module Data.FiniteCompute')

if __name__=='__main__':unittest.main()
