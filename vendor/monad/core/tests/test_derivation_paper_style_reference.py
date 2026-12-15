"""Cycle 08 editorial conformance of the Monad derivation subsystem.

These are source-level checks, deliberately separate from native monadc
parsing and from the independent mathematical/behavioral reference oracles.
"""
import re
import hashlib
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LOGIC = ROOT / 'Logic'
FILES = tuple(sorted(LOGIC.rglob('*.mon')))
SOURCE = {p.relative_to(LOGIC).as_posix(): p.read_text() for p in FILES}
NOTATION = SOURCE['Derivation/Notation.mon']
CONCRETE = SOURCE['Derivation/ConcreteSearch.mon']
ADMISSIBILITY = SOURCE['Derivation/Admissibility.mon']
JUDGMENT = SOURCE['Derivation/Judgment.mon']

class PaperSourceConformance(unittest.TestCase):
    def test_all_derivation_source_modules_including_refinement(self):
        self.assertGreaterEqual(len(FILES), 10)
        self.assertIn("Derivation/Refinement.mon", SOURCE)

    def test_no_redundant_case_dispatch_in_any_module(self):
        for name, source in SOURCE.items():
            with self.subTest(name=name):
                code = source.split(';;; Code:', 1)[-1]
                # Exclude mathematical commentary in the source section.
                code = '\n'.join(line for line in code.splitlines()
                                 if not line.lstrip().startswith('|'))
                self.assertNotRegex(code, r'\bcase\s+[^\n]*\s+of\b')

    def test_all_sources_use_org_highlighting(self):
        for name, source in SOURCE.items():
            with self.subTest(name=name):
                self.assertNotIn('`', source)

    def test_notation_matches_constructor_once_and_orders_diagnostics(self):
        body = NOTATION.split('method check-diagram ::', 1)[1].split('\n\n', 1)[0]
        self.assertIn('| Diagram _ rule binders premises _ _ conclusion', body)
        conditions = ('InvalidSource','InvalidBar','InvalidTelescope',
                      'InvalidJudgment','UnadmittedRule')
        positions = [body.index(label) for label in conditions]
        self.assertEqual(positions,sorted(positions))
        self.assertIn('known-plus? binders premises conclusion',body)
        self.assertIn('known-lambda? binders premises conclusion',body)

    def test_telescope_uses_refinement_witnesses_not_casts(self):
        body = CONCRETE.split('method discover-premise ::', 1)[1].split('| The sole recursive fallback', 1)[0]
        for witness in ('ScopeRefl','ExprRefl','ReflTy'):
            self.assertIn('| '+witness, body)
        self.assertIn('| ReflTy -> FirstPremise',body)
        self.assertIn('tel\n    | NoPremises',body)
        self.assertIn('discover-later other candidate actual rest gamma expression ty',body)
        for forbidden in ('unsafe-cast','assume-axiom','trust-me'):
            self.assertNotIn(forbidden,body)

    def test_tail_witness_has_exact_dependent_type(self):
        self.assertIn('PremiseMember (AddPremise other candidate actual rest)',CONCRETE)
        self.assertIn('| older -> LaterPremise older',CONCRETE)

    def test_discover_plan_preserves_unknown_fuel(self):
        self.assertIn('fuel\n    | <= 0 -> PlanOutOfFuel',CONCRETE)
        self.assertIn('| nil -> discover-structural tel gamma expression ty fuel',CONCRETE)
        self.assertIn('  fuel ->\n    expression\n      | At a position',CONCRETE)

    def test_schema_evaluation_matches_instance_not_untrusted_name(self):
        self.assertIn('  (SupplyPremises evidence) ->',ADMISSIBILITY)
        self.assertIn('| ClosedSchema tel gamma expression ty plan ->',ADMISSIBILITY)
        self.assertIn('checked-closed tel gamma expression ty plan evidence',ADMISSIBILITY)

    def test_quotation_directly_decomposes_evidence(self):
        self.assertIn('  (DVariable a position) ->',JUDGMENT)
        self.assertIn('  (DLambda domain body codomain proof) ->',JUDGMENT)
        self.assertIn('check-derivation',JUDGMENT)

    def test_new_paper_uses_unicode_and_distinct_trust_levels(self):
        paper = (ROOT/'docs/Derivation-Style.org').read_text()
        for fragment in ('Π ; Γ ⊢','────────────────','=Proof=',
                         'PremiseMember','PlanOutOfFuel','monadc'):
            self.assertIn(fragment,paper)

    def test_frozen_semantic_constructor_fingerprints(self):
        # Portable fingerprints: no absolute paths to historical worktrees.
        # Deliberate changes to the kernel-facing signature require review.
        expected = {
          'Derivation/Indexed.mon': {
            'data Typed ::': 'c866cd8d24023206de69eba0064fac0a3399009c393ead4207b10fe764259c47',
          },
          'Derivation/Judgment.mon': {
            'data Derives ::': 'e782f05b604c9700b8df925d034478919d131c057b8941a8a30c2864caf4d0ed',
            'data SameTy ::': '78cbdb0f666611cd0f70e3a620321d5432c61b35dac832892be35774104019c8',
          },
          'Derivation/Admissibility.mon': {
            'data RulePlan ::': 'addd564c557ea17da914f4a01f643108bd87ae5b9e05ad3d357408410e0cc163',
            'data PremiseTel ::': 'db935b3c4720d4acfc27093a94b107186b5b16685200d9d7a7e4fa461601ce79',
          },
        }
        for name, entries in expected.items():
            for marker, expected_sha in entries.items():
                with self.subTest(name=name, declaration=marker):
                    source=SOURCE[name]
                    self.assertIn(marker, source)
                    signature=marker+source.split(marker,1)[1].split('\n\n',1)[0]
                    self.assertEqual(hashlib.sha256(signature.encode()).hexdigest(), expected_sha)

if __name__=='__main__':
    unittest.main()
