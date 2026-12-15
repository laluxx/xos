"""Cycle 120 source contracts; these do not execute Monad definitions."""
from pathlib import Path
import re
import sys
import unittest
CORE=Path(__file__).resolve().parents[1]
K=CORE/'Syntax/Agda/Core'
sys.path.insert(0,str(CORE/'tools'))
from cycle101_bootstrap_closure import closure

class InterleavedContracts(unittest.TestCase):
    def test_same_signature_retains_exact_prefix_and_real_formation(self):
        s=(K/'Syntax/KernelSignature.mon').read_text()
        self.assertIn('KernelDefine :',s)
        self.assertIn('DefinitionFormation prefix definition',s)
        self.assertIn('Fresh Σ (identifier definition)',s)
        self.assertIn('DisjointKeys [identifier definition] occupied',s)
        self.assertIn('data DefinitionDerivation',s)
        self.assertIn('DefinitionDerivation prefix Empty body A',s)
        self.assertNotIn('Bool → DefinitionFormation',s)

    def test_native_check_precedes_certificate_quotation(self):
        s=(K/'Checkers/KernelDefinitionAdmission.mon').read_text()
        body=s.split('certify-kernel-definition fuel prefix',1)[1]
        self.assertLess(body.index('check-native-term'),body.index('quote-definition-typing typed'))
        self.assertIn('UnsupportedDefinitionDerivation',s)
        self.assertIn('definition-typing-native',s)
        self.assertNotIn('data SCExpr',s)

    def test_all_signature_walkers_preserve_new_node(self):
        s=(K/'Syntax/KernelSignature.mon').read_text()
        for name in ('kernel-globals','kernel-keys','lookup-kernel-data','lookup-kernel-linked',
                     'lookup-kernel-indexed','lookup-kernel-record','find-linked-head-family',
                     'kernel-capabilities'):
            self.assertRegex(s,rf'{name} \(KernelDefine ')
        for relation in ('DataMember','LinkedDataMember','IndexedMember','RecordMember'):
            self.assertIn('Definition'+relation,s)
        self.assertIn('find-closed-constructor-family (KernelDefine',
            (K/'Rules/KernelNativeLookup.mon').read_text())
        self.assertIn('kernel-grammar (KernelDefine',
            (K/'Checkers/KernelElaboration.mon').read_text())

    def test_transaction_owns_definition_admission(self):
        s=(K/'Checkers/KernelAdmission.mon').read_text()
        self.assertIn('DeclareDefinition',s)
        self.assertIn('certify-kernel-definition fuel kernel definition',s)
        self.assertIn('KernelDefine kernel definition certificate fresh distinct',s)
        self.assertIn('request-phase (DeclareDefinition _) = IntroductionAdmitted',s)

    def test_native_lookup_and_sort_use_signature_members(self):
        s=(K/'Checkers/KernelBidirectional.mon').read_text()
        self.assertIn('lookup-kernel-definition kernel id',s)
        self.assertIn('KDefinedGlobal member',s)
        s=(K/'Checkers/KernelTypeFormation.mon').read_text()
        self.assertIn('lookup-kernel-definition kernel id',s)
        self.assertIn('KDefinedGlobal member',s)

    def test_delta_replays_both_endpoints_and_actual_transparency(self):
        s=(K/'Checkers/KernelDefinitionAdmission.mon').read_text()
        self.assertIn('Define id A body Transparent',s)
        self.assertIn('DefinitionOpaque',s)
        self.assertIn('check-native-term fuel kernel Γ (embed-closed n body)',s)
        self.assertIn('check-native-term fuel kernel Γ (Global id)',s)
        self.assertIn('same-scoped wanted (embed-closed n body)',s)
        self.assertIn('KCDefinedDelta member source target',s)

    def test_every_admission_constructor_has_native_interpretation_and_quotation(self):
        syntax=(K/'Syntax/KernelSignature.mon').read_text().split('data DefinitionDerivation ::',1)[1].split('data DefinitionFormation ::',1)[0]
        constructors=re.findall(r'^  (D\w+) :',syntax,re.M)
        self.assertEqual(len(constructors),17)
        implementation=(K/'Checkers/KernelDefinitionAdmission.mon').read_text()
        for constructor in constructors:
            self.assertIn('definition-typing-native ('+constructor,implementation)
            self.assertIn('Just ('+constructor,implementation)
        self.assertIn('quote-definition-typing _ = Nothing',implementation)

    def test_goal_returns_original_typed_conversion(self):
        for path in ('Rules/KernelProgramGoals.mon','Checkers/KernelProgramChecking.mon',
                     'Rules/KernelProgramEvidence.mon'):
            self.assertIn('GoalDefinitionDelta',(K/path).read_text())
        self.assertIn('HasTypedConversion (Global id) target A source reduct conversion',
            (K/'Rules/KernelProgramEvidence.mon').read_text())

    def test_safe_model_is_registered_without_being_claimed_as_native(self):
        registry=(CORE.parent/'src/testing/contracts/test_agda_proof_submissions.py').read_text()
        self.assertEqual(registry.count('"Cycle120/SignatureExtension.agda"'),2)
        proof=(CORE/'proofs/Cycle120/SignatureExtension.agda').read_text()
        for theorem in ('weaken-typing :','typing-through-prefix :',
                        'fresh-excludes-member :','new-transparent-delta :'):
            self.assertIn(theorem,proof)
        self.assertIn('--safe --without-K',proof)

    def test_closed_canary_closure_and_real_assertions(self):
        s=(K/'Checkers/KernelDefinitionCanaries.mon').read_text()
        self.assertEqual(len(re.findall(r'^  assert-eq .* True \".+\"$',s,re.M)),24)
        self.assertIn('\n\ntests\n',s)
        self.assertGreater(closure(CORE,'Syntax.Agda.Core.Checkers.KernelDefinitionCanaries')['count'],100)

if __name__=='__main__':unittest.main()
