"""Cycle 66: exact source contracts + inherited independent semantic oracles.

Without monadc none of these tests executes Monad source. This boundary is
explicit; source-level tests are useful regressions, not compiler acceptance.
"""
from __future__ import annotations

from pathlib import Path
import re
import unittest
import sys

ROOT = Path(__file__).resolve().parents[1]
PORT = ROOT / 'Syntax/Agda/Core'
sys.path.insert(0, str(ROOT / 'tests'))
import scoped_kernel_reference as sk
import context_morphisms_reference as cm

NEW = {
    'Syntax/Signature.mon': ['data Definition', 'data Signature', 'SigSnoc', 'lookup-definition', 'append-fresh', 'global-type', 'unfold', 'OpaqueUnfolding'],
    'Reduce/Signature.mon': ['step-in', 'whnf-in', 'normalize-in', 'normalize-in-head', 'Global id', 'S (S n)'],
    'Checkers/GlobalTypeCheck.mon': ['infer-sort-in', 'infer-in', 'check-in', 'Global id', 'whnf-in', 'convert-in'],
    'Checkers/Signature.mon': ['admit fuel', 'validate fuel', 'apply-batch', 'check-and-apply', 'infer-sort-in', 'check-closed-in'],
    'Checkers/Derivations.mon': ['data Synthesized', 'data Checked', 'TyVar', 'TyPi', 'TyLam', 'TyApp', 'TySigma', 'TyJ', 'TyLet', 'ClosedLevel', 'HasType'],
    'Rules/ConversionEvidence.mon': ['step-evidence', 'ConvBeta', 'ConvJ', 'PathStep', 'head-evidence', 'join-path'],
}


def read(rel: str) -> str:
    return (ROOT / rel).read_text(encoding='utf-8')


class SelfhostedSourceContracts(unittest.TestCase):
    def test_all_new_monad_algorithms_nontrivial(self):
        for rel, markers in NEW.items():
            with self.subTest(rel=rel):
                src = read('Syntax/Agda/Core/' + rel)
                self.assertGreater(len(src.splitlines()), 50)
                self.assertIn(';;; Code:', src)
                for token in markers:
                    self.assertIn(token, src)
                self.assertNotRegex(src, r'(?m)^\s*postulate\b|\bunsafeCoerce\b|\btrustMe\b')

    def test_only_one_canonical_term_family(self):
        src = read('Logic/Derivation/ScopedKernel.mon')
        self.assertEqual(len(re.findall(r'(?m)^data SCExpr\b', src)), 1)
        self.assertIn('SCGlobal      : Nat → SCExpr n', src)
        self.assertIn('pattern global id', src)
        self.assertIn('pattern Global id', read('Syntax/Agda/Core/Syntax/Term.mon'))
        for p in PORT.rglob('*.mon'):
            self.assertNotRegex(p.read_text(), r'(?m)^data (Term|SCExpr)\b')

    def test_substitution_renaming_both_preserve_global_identity(self):
        src = read('Logic/Derivation/ContextMorphisms.mon')
        self.assertIn('rename-expression _ (global id) = global id', src)
        self.assertIn('substitute-expression _ (global id) = global id', src)

    def test_global_unfolding_is_distinct_from_lookup(self):
        src = read('Syntax/Agda/Core/Syntax/Signature.mon')
        self.assertRegex(src, r'(?s)global-type : .*?global-type Γ n id =')
        self.assertRegex(src, r'(?s)unfold Γ n id =.*?Transparent.*?OpaqueUnfolding')
        self.assertIn('Define : Nat → Term 0 → Term 0 → Transparency → Definition', src)
        self.assertNotIn('Define : Nat → Term 0 → Maybe', src)

    def test_signature_validation_rechecks_prior_prefix(self):
        src = read('Syntax/Agda/Core/Checkers/Signature.mon')
        self.assertIn('infer-sort-in fuel Γ 0 Empty (declared-type d)', src)
        self.assertIn('check-closed-in fuel Γ (definition-body d) (declared-type d)', src)
        self.assertIn('validate fuel Γ', src)
        self.assertIn('apply-batch fuel Γ′ ds', src)
        self.assertNotIn('Right Γ′  → Right (SigSnoc', src)

    def test_delta_reduces_only_transparent_bodies(self):
        src = read('Syntax/Agda/Core/Reduce/Signature.mon')
        self.assertIn('unfold Γ n id', src)
        self.assertIn('step-in Γ n f', src)
        self.assertIn('normalize-in fuel Γ (S (S n)) P', src)
        self.assertIn('normalize-in-result fuel Γ n result', src)

    def test_j_beta_requires_matching_ends(self):
        for rel in ('Syntax/Agda/Core/Reduce.mon', 'Syntax/Agda/Core/Reduce/Signature.mon',
                    'Syntax/Agda/Core/Rules/ConversionEvidence.mon'):
            s = read(rel)
            self.assertRegex(s, r'ElimJ A a .*? a \(Refl A a\)')

    def test_proof_checker_has_no_boolean_to_proof_cast(self):
        src = read('Syntax/Agda/Core/Checkers/Derivations.mon')
        for marker in ('TyUniverse', 'TyPi', 'TySigma', 'TyLam', 'TyJ',
                       'TyPair', 'TyApp', 'TyRefl', 'TyLet'):
            self.assertIn(marker, src)
        self.assertNotIn('convert-in', src)
        self.assertNotIn('Right True', src)
        self.assertIn('Left OutsideSignature', src)

    def test_conversion_proof_results_are_indexed(self):
        src = read('Syntax/Agda/Core/Rules/ConversionEvidence.mon')
        # Cycle 67 strengthens both judgments with a certified global signature.
        for x in ('Converts Σ Γ t u', 'ReductionPath Σ Γ t result', 'PathStep proof trace',
                  'path-conversion', 'ConvTrans'):
            self.assertIn(x, src)

    def test_compiler_requirements_include_native_blockers(self):
        src = read('Syntax/Agda/Core/README.org')
        for k in range(1, 11):
            self.assertIn('C66.C%02d' % k, src)
        for token in ('Cycle 67', 'Agda.Core.Syntax.Signature', 'Checkers/Derivations.mon'):
            self.assertIn(token, src)

    def test_every_port_import_has_in_tree_path(self):
        for p in PORT.rglob('*.mon'):
            for module in re.findall(r'(?m)^import ([A-Za-z_][\w.]+)\s*$', p.read_text()):
                filename = ROOT / (module.replace('.', '/') + '.mon')
                if module == 'Data.Fin':
                    continue
                self.assertTrue(filename.exists(), (p.relative_to(ROOT), module))

    def test_proof_file_has_no_holes(self):
        proof = read('proofs/Cycle66/PrefixSignatures.agda')
        self.assertIn('--safe --without-K', proof)
        self.assertIn('new-name-fresh', proof)
        self.assertIn('preserve-on-two-extensions', proof)
        for token in ('postulate', '{!!}', 'primTrustMe', 'TERMINATING'):
            self.assertNotIn(token, proof)


class IndependentOracleSmokes(unittest.TestCase):
    """These checks run older independent semantics; *not* the Monad port."""

    def test_beta_under_binding(self):
        x = sk.Lam(sk.Unit(), sk.Var(0))
        self.assertTrue(sk.convertible(sk.App(x, sk.Star()), sk.Star()))

    def test_dependent_sigma_projections(self):
        T = sk.Sigma(sk.Unit(), sk.Unit())
        p = sk.Pair(sk.Star(), sk.Star(), T)
        self.assertTrue(sk.convertible(sk.Fst(p), sk.Star()))
        self.assertTrue(sk.convertible(sk.Snd(p), sk.Star()))

    def test_j_two_binder_motive(self):
        j = sk.J(sk.Unit(), sk.Star(), sk.Var(1), sk.Star(), sk.Star(),
                 sk.Refl(sk.Unit(), sk.Star()))
        self.assertTrue(sk.scoped(j, 0))
        self.assertTrue(sk.convertible(j, sk.Star()))

    def test_closed_invalid_term_rejected(self):
        with self.assertRaises(sk.KernelError):
            sk.check_closed(sk.Star(), sk.Pi(sk.Unit(), sk.Unit()))

    def test_local_substitution_preserves_original_type_scope(self):
        source = sk.J(sk.Var(0), sk.Var(0), sk.App(sk.Var(1), sk.Var(0)),
                      sk.Var(0), sk.Var(0), sk.Var(0))
        sigma = cm.Substitution(1, 2, (sk.Var(1),))
        after = cm.substitute(source, sigma)
        self.assertTrue(sk.scoped(after, 2))
        self.assertEqual(after.motive, source.motive)


if __name__ == '__main__':
    unittest.main()
