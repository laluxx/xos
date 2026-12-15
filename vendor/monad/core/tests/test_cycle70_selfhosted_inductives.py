"""Cycle 70 source, release, and executable model checks.

These checks *do not* pretend to execute the new Monad source: that requires
monadc. They pin intended scope-indexed operations and exercise a small,
independently written finite reference for constructor coverage, iota and
nominal-field projection. They also verify the embedded Cycle 69 release.
"""
from __future__ import annotations

import hashlib
import itertools
import tarfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "Syntax/Agda/Core"
BUNDLED = ROOT / "releases/core-cycle69-first-class-agda-mutaform-syntax-delta.tar.gz"
EXPECTED_69 = "76a17c363e74f970ddfa2254bb04977bf7b9059da6da251e55357817ff9c977d"


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def exact_coverage(ids, cases):
    names = [c for c, _ in cases]
    if len(set(ids)) != len(ids):
        return False
    if len(set(names)) != len(names):
        return False
    return set(ids) == set(names)


def case_iota(constructor_id, arguments, arms):
    for i, body in arms:
        if i == constructor_id:
            return (body, tuple(arguments))
    return None


def project(field, fields):
    if len({f for f, _ in fields}) != len(fields):
        return None
    return next((v for f, v in fields if f == field), None)


class CanonicalSyntax(unittest.TestCase):
    def test_one_canonical_term_extension(self):
        source = read("Logic/Derivation/ScopedKernel.mon")
        for name in ("SCConstructor", "SCRecordValue", "SCProjection", "SCCase"):
            self.assertIn(name, source)
        for file in SRC.rglob("*.mon"):
            self.assertNotIn("data SCExpr ::", file.read_text(), file.name)

    def test_case_motive_introduces_exactly_one_binder(self):
        self.assertIn("SCCase        : SCExpr n → SCExpr (S n)", read("Logic/Derivation/ScopedKernel.mon"))

    def test_renaming_and_substitution_all_new_forms(self):
        s = read("Logic/Derivation/ContextMorphisms.mon")
        for form in ("SCConstructor", "SCRecordValue", "SCProjection", "SCCase"):
            self.assertIn("rename-with action (" + form, s)
            self.assertIn("substitute-expression σ (" + form, s)
        self.assertIn("rename-with (lift-variable-action action) motive", s)
        self.assertIn("substitute-expression (lift-substitution σ) motive", s)

    def test_nominal_identifiers_never_shift(self):
        s = read("Logic/Derivation/ContextMorphisms.mon")
        self.assertIn("SCConstructor id (rename-terms-with action xs)", s)
        self.assertIn("SCRecordValue id (substitute-fields σ fs)", s)
        self.assertIn("SCProjection id (rename-with action r)", s)

    def test_equality_is_constructive_across_lists_and_branches(self):
        s = read("Syntax/Agda/Core/Checkers/StructuralEquality.mon")
        for text in ("same-terms", "same-fields", "Just refl", "same-identifier f g"):
            self.assertIn(text, s)
        self.assertNotIn("unsafeCoerce", s)

    def test_occurrence_scan_is_exhaustive(self):
        s = read("Syntax/Agda/Core/Checkers/InductiveShape.mon")
        for text in ("occurs-global id (Con", "occurs-global id (Record", "occurs-global id (Proj", "occurs-global id (Case"):
            self.assertIn(text, s)

    def test_globally_unknown_inductives_are_not_admitted(self):
        s = read("Syntax/Agda/Core/Checkers/GlobalTypeCheck.mon")
        for term in ("(Con _ _)", "(Record _ _)", "(Proj _ _)", "(Case _ _ _)"):
            self.assertIn(term, s)
        self.assertIn("UncertifiedInductive", s)


class CaseAndRecords(unittest.TestCase):
    def test_constructor_coverage_exact(self):
        for size in range(0, 7):
            ids = list(range(size))
            arms = [(x, f"branch{x}") for x in ids]
            self.assertTrue(exact_coverage(ids, arms))
            if ids:
                self.assertFalse(exact_coverage(ids, arms[:-1]))
                self.assertFalse(exact_coverage(ids, arms + [arms[0]]))
                self.assertFalse(exact_coverage(ids, arms + [(99, "bad")]))

    def test_coverage_permutation_invariance(self):
        ids = [31, 14, 19, 42]
        for perm in itertools.permutations(ids):
            self.assertTrue(exact_coverage(ids, [(x, x) for x in perm]))

    def test_reject_duplicate_inventory(self):
        for i in range(30):
            self.assertFalse(exact_coverage([i, i], [(i, "once")]))

    def test_iota_replays_curried_constructor_fields(self):
        for constructor in range(1, 30):
            args = ["x", "y", constructor]
            arms = [(constructor + 1, "wrong"), (constructor, "curried")]
            self.assertEqual(case_iota(constructor, args, arms), ("curried", tuple(args)))
            self.assertIsNone(case_iota(999, args, arms))

    def test_projection_by_nominal_identity(self):
        for n in range(1, 40):
            fields = [(100 + i, i * 2) for i in range(n)]
            self.assertEqual(project(100 + n - 1, fields), 2 * (n - 1))
            self.assertIsNone(project(3, fields))
        self.assertIsNone(project(5, [(5, "a"), (5, "b")]))

    def test_case_tree_checks_are_total_not_boolean_certificates(self):
        s = read("Syntax/Agda/Core/Syntax/CaseTrees.mon")
        for name in ("unique-branches", "check-required", "check-no-extras", "compile-complete", "lookup-decision"):
            self.assertIn(name, s)
        self.assertIn("Either CaseError", s)
        self.assertNotIn("HasType", s)

    def test_case_machine_reuses_existing_frames(self):
        s = read("Syntax/Agda/Core/Reduce/Machine.mon")
        self.assertIn("EliminateCase motive branches ∷ frames", s)
        self.assertIn("reduce-constructor-case", s)
        self.assertIn("ProjectNamed field ∷ frames", s)
        self.assertIn("project-record", s)

    def test_reification_and_reindexing_case_stack(self):
        s = read("Syntax/Agda/Core/Reduce/Stack.mon")
        for text in ("plug-frame (EliminateCase", "weaken-frame n (EliminateCase", "reindex-frame σ (EliminateCase", "lift σ", "lift-renaming ρ"):
            self.assertIn(text, s)

    def test_dependent_record_type_substitutes_prior_fields(self):
        s = read("Syntax/Agda/Core/Checkers/RecordElaboration.mon")
        self.assertIn("substitute-fields (single n value) rest", s)
        self.assertIn("check-in fuel Σ n Γ value", s)
        self.assertIn("WrongField", s)
        self.assertIn("ExtraField", s)

    def test_inductive_constructor_arguments_checked_in_order(self):
        s = read("Syntax/Agda/Core/Checkers/ConstructorElaboration.mon")
        self.assertIn("substitute-constructor (single n x) body", s)
        self.assertIn("check-in fuel Σ n Γ x (parameter-type p)", s)

    def test_no_case_reduction_is_trusted_theorem_evidence(self):
        s = read("Syntax/Agda/Core/Rules/InductiveTyping.mon")
        self.assertIn("HasType Σ Γ branch target", s)
        self.assertNotRegex(s, r"(?m)^\s*(?:data|method|define)\s+\w*FromBool")
        self.assertIn("CertifiedElimination", s)

    def test_full_normalizers_cover_new_forms(self):
        for file in ("Syntax/Agda/Core/Reduce.mon", "Syntax/Agda/Core/Reduce/Strong.mon", "Syntax/Agda/Core/Reduce/Signature.mon"):
            with self.subTest(file=file):
                s = read(file)
                for name in ("(Con ", "(Record ", "(Proj ", "(Case "):
                    self.assertIn(name, s)

    def test_batch_failure_cannot_commit_a_partial_registry(self):
        s = read("Syntax/Agda/Core/Checkers/DeclarationBatch.mon")
        self.assertIn("stage-one globals request", s)
        self.assertIn("Left err → Left err", s)
        self.assertIn("stage-all staged rest", s)


class BundledCycle69(unittest.TestCase):
    def test_cycle69_tar_is_embedded_byte_identical(self):
        self.assertTrue(BUNDLED.is_file())
        self.assertEqual(hashlib.sha256(BUNDLED.read_bytes()).hexdigest(), EXPECTED_69)

    def test_inner_tar_extracts_under_core(self):
        with tarfile.open(BUNDLED, "r:gz") as tar:
            members = [m.name for m in tar.getmembers() if m.isfile()]
        self.assertGreaterEqual(len(members), 10)
        self.assertTrue(all(p.startswith("core/") and ".." not in Path(p).parts for p in members))


if __name__ == "__main__":
    unittest.main()
