"""Cycle 103: source contracts plus independently implemented finite semantics.

These are NOT Monad-native compilation, an Agda theorem or a universal
substitution-preservation proof. They exercise a small finite dependent
calculus and assert precise source-level trust-boundary contracts.
"""
from __future__ import annotations

import random
import re
import unittest
from dataclasses import dataclass
from pathlib import Path

CORE = Path(__file__).resolve().parents[1]
ROOT = CORE / "Syntax/Agda/Core"
FILES = (
    "Rules/KernelTypedSubstitutions.mon",
    "Checkers/KernelTypedSubstitutionChecking.mon",
    "Rules/KernelSubstitutionPreservation.mon",
    "Checkers/KernelSubstitutionPreservationChecking.mon",
    "Rules/KernelSubstitutionCoherence.mon",
    "Checkers/KernelSubstitutionCoherenceChecking.mon",
    "Rules/KernelTelescopeMorphismBridge.mon",
    "Checkers/KernelTelescopeMorphismChecking.mon",
    "Checkers/KernelSubstitutionProgram.mon",
    "Checkers/KernelSubstitutionExamples.mon",
)


def source(name):
    return (ROOT / name).read_text(encoding="utf8")


class SourceContracts(unittest.TestCase):
    def test_all_modules_substantial(self):
        for relative in FILES:
            data = source(relative)
            self.assertGreaterEqual(len(data.splitlines()), 100, relative)
            self.assertIn(";;; I.", data)
            self.assertIn(";;; Code:", data)
            for forbidden in (
                "postulate ", "unsafeCoerce", "admitProof", "fromBoolProof",
                "data SCExpr ::", "data KernelHasType ::", "data KernelConverts ::",
                "data KernelSignature ::", "runPython", "undefined",
            ):
                self.assertNotIn(forbidden, data, relative)

    def test_all_local_imports_resolve(self):
        for relative in FILES:
            imports = re.findall(r"^import ([\w.]+)$", source(relative), re.M)
            for mod in imports:
                loc = mod.replace(".", "/") + ".mon"
                self.assertTrue(any((CORE / base / loc).is_file()
                                    for base in ("", "prelude")),
                                f"{relative} -> {mod}")

    def test_one_substitution_implementation(self):
        for relative in FILES:
            data = source(relative)
            self.assertNotRegex(data, r"\bdata\s+(?:Term|SCExpr|Sub|Context)\s*::")
            self.assertNotIn("type Sub =", data)
        self.assertIn("CMConsSubstitution x σ", source(FILES[0]))
        self.assertIn("reindex σ A", source(FILES[1]))
        self.assertIn("compose σ τ", source(FILES[4]))

    def test_dependent_map_reconstructs_every_image(self):
        rule, check = source(FILES[0]), source(FILES[1])
        for expected in (
            "KernelHasType kernel Δ x (reindex σ A)",
            "KernelHasType kernel Γ A (U ℓ)",
            "KernelValidContext kernel Δ",
            "KernelTypedMap kernel (Extend Γ A) Δ (CMConsSubstitution x σ)",
        ):
            self.assertIn(expected, rule)
        self.assertIn("native-sort fuel kernel Γ", check)
        self.assertIn("check-native fuel kernel Δ valid x (reindex σ A)", check)
        self.assertIn("check-typed-map-with fuel kernel Γ Δ valid σ", check)
        self.assertIn("check-native-context fuel kernel Δ", check)

    def test_preservation_is_two_independent_typing_judgments(self):
        rule, check = source(FILES[2]), source(FILES[3])
        self.assertIn("KernelHasType kernel Γ t A", rule)
        self.assertIn("KernelHasType kernel Δ (reindex σ t) (reindex σ A)", rule)
        self.assertIn("check-native fuel kernel Γ (map-source-context checked) t A", check)
        self.assertIn("check-native fuel kernel Δ (map-target-context checked)", check)
        self.assertIn("check-kernel-definitional comparisonFuel headBudget checkFuel", check)
        self.assertIn("PreservationTargetEqualityRejected", check)
        self.assertNotRegex(rule, r"\bTransportAllTyping\b")

    def test_composition_is_rechecked_not_axiomatized(self):
        rule, check = source(FILES[4]), source(FILES[5])
        self.assertIn("KernelTypedMap kernel Γ Θ (compose σ τ)", rule)
        self.assertIn("FusionDerivation σ τ t", rule)
        self.assertIn("FusionDerivation σ τ A", rule)
        self.assertIn("fusion-identity value", rule)
        self.assertIn("check-typed-map-with fuel kernel Γ Θ", check)
        self.assertIn("derive-fusion fuel σ τ t", check)
        self.assertIn("derive-fusion fuel σ τ A", check)
        self.assertIn("check-preserved-typing-with fuel kernel Γ Θ (compose σ τ)", check)

    def test_binder_and_J_lift_have_distinct_contexts(self):
        rule, check = source(FILES[4]), source(FILES[5])
        for term in ("path-binder A x", "source-J-context Γ A x",
                     "target-J-context Δ σ A x", "lift (lift σ)",
                     "KernelOneBinderLift", "KernelTwoBinderLift"):
            self.assertIn(term, rule + check)
        self.assertIn("check-native-context fuel kernel (source-J-context Γ A x)", check)
        self.assertIn("check-native-context fuel kernel", check)
        self.assertIn("CoherenceAnchorTarget", check)
        self.assertIn("CoherenceTwoBinderMap", check)

    def test_telescope_bridge_has_two_independent_maps(self):
        rule, check = source(FILES[6]), source(FILES[7])
        for stmt in (
            "(raw-left-context Γ raw) Γ (left-environment-sub values)",
            "(raw-right-context Γ raw) Γ (right-environment-sub values)",
            "KernelTelescopeEnvironment kernel Γ raw values",
        ):
            self.assertIn(stmt, rule)
        self.assertIn("check-typed-map fuel kernel (raw-left-context Γ raw) Γ", check)
        self.assertIn("check-typed-map fuel kernel (raw-right-context Γ raw) Γ", check)
        self.assertIn("check-instantiated-term-with", check)

    def test_atomic_program_checks_every_goal(self):
        code = source(FILES[8])
        for item in (
            "SubstitutionTypingGoal", "SubstitutionFormationGoal",
            "SubstitutionEqualityGoal", "CheckedSubstitutionGoals",
            "check-substitution-goals-from", "GoalFailureAt position err",
            "certify checkFuel Σ", "admit-kernel-batch checkFuel",
            "check-typed-map checkFuel kernel Γ Δ σ", "SubstitutionProgramCommitted",
            "inspect-substitution-program",
        ):
            self.assertIn(item, code)
        self.assertLess(code.index("certify checkFuel Σ"),
                        code.index("SubstitutionProgramCommitted\n                            keys kernel checked completed"))

    def test_examples_include_late_and_early_rejections(self):
        code = source(FILES[9])
        for item in (
            "sound-one-binder-program", "sound-two-binder-program",
            "sound-three-binder-program", "bad-dependent-image-program",
            "invalid-terminal-equality-program", "bad-demanded-family-program",
            "CMConsSubstitution", "Refl (Global 8701)", "V (FS FZ)",
            "shade-refl-closed-sub", "shade-proof-variable", "linked-declarations",
        ):
            self.assertIn(item, code)
        self.assertNotIn("TypedMapExtend", code)
        self.assertNotIn("PreservedEquality", code)


# Independent, small de Bruijn model: deliberately NOT a transcription of
# the Monad implementation. All types below are interpreted syntactically,
# and the only closed inhabitants are dark/light and their reflexivity proofs.
@dataclass(frozen=True)
class E:
    head: str
    args: tuple = ()


def V(i): return E('v', (i,))
def Shade(): return E('shade')
def Dark(): return E('dark')
def Light(): return E('light')
def Eq(a, b, c): return E('eq', (a,b,c))
def Refl(a, x): return E('refl', (a,x))
def U(): return E('U')


def shift(t, count, cutoff=0):
    if t.head == 'v':
        return V(t.args[0] + count) if t.args[0] >= cutoff else t
    return E(t.head, tuple(shift(a, count, cutoff) if isinstance(a, E) else a
                           for a in t.args))


def subst(t, images):
    if t.head == 'v':
        return images[t.args[0]]
    return E(t.head, tuple(subst(a, images) if isinstance(a,E) else a
                           for a in t.args))


def composition(images, after):
    return tuple(subst(t, after) for t in images)


def type_of(t, ctx):
    if t.head == 'v':
        ix = t.args[0]
        if ix >= len(ctx):
            raise ValueError('unbound variable')
        return shift(ctx[-1-ix], ix+1)
    if t.head == 'shade': return U()
    if t.head in ('dark', 'light'): return Shade()
    if t.head == 'eq':
        a,x,y = t.args
        if type_of(a,ctx) != U() or type_of(x,ctx) != a or type_of(y,ctx) != a:
            raise ValueError('malformed identity type')
        return U()
    if t.head == 'refl':
        a,x = t.args
        if type_of(a,ctx) != U() or type_of(x,ctx) != a:
            raise ValueError('malformed reflexivity')
        return Eq(a,x,x)
    if t.head == 'U': return E('U1')
    raise ValueError('unsupported')


def valid_context(ctx):
    for j, A in enumerate(ctx):
        if type_of(A, ctx[:j]) != U():
            raise ValueError('invalid source domain')
    return True


def check_map(source_ctx, target_ctx, images):
    if len(images) != len(source_ctx):
        raise ValueError('wrong arity')
    valid_context(source_ctx)
    valid_context(target_ctx)
    for prefix_len, domain in enumerate(source_ctx):
        # Images are newest first. Prefix maps are the final suffix.
        previous = images[len(source_ctx)-prefix_len:]
        current = images[len(source_ctx)-1-prefix_len]
        expected = subst(domain, previous)
        if type_of(current, target_ctx) != expected:
            raise ValueError(f'image {prefix_len} has wrong dependent type')
    return True


def check_preserved(source, target, images, term, type):
    check_map(source, target, images)
    if type_of(term,source) != type:
        raise ValueError('source typing failed')
    result_type = subst(type, images)
    if type_of(subst(term,images),target) != result_type:
        raise ValueError('target typing failed')
    return result_type


def check_equality(source,target,images,x,y,A):
    check_preserved(source,target,images,x,A)
    check_preserved(source,target,images,y,A)
    if x != y or subst(x,images) != subst(y,images):
        raise ValueError('not definitionally equal in finite model')
    return True


def atomic(source,target,images,goals):
    check_map(source,target,images)
    checked=[]
    for tag, args in goals:
        if tag=='typing': checked.append(check_preserved(source,target,images,*args))
        elif tag=='equality': checked.append(check_equality(source,target,images,*args))
        elif tag=='formation':
            a,=args
            if type_of(a,source)!=U() or type_of(subst(a,images),target)!=U():
                raise ValueError('bad formation')
            checked.append(U())
        else: raise ValueError('unsupported goal')
    return tuple(checked)


class IndependentFiniteModel(unittest.TestCase):
    def setUp(self):
        self.ctx1=(Shade(),)
        self.ctx2=self.ctx1+(Eq(Shade(),V(0),V(0)),)
        self.ctx3=self.ctx2+(Eq(Eq(Shade(),V(1),V(1)),V(0),V(0)),)
        self.empty=()
        self.dark=(Dark(),)
        self.light=(Light(),)
        self.two_dark=(Refl(Shade(),Dark()),Dark())
        self.two_light=(Refl(Shade(),Light()),Light())
        self.three_dark=(Refl(Eq(Shade(),Dark(),Dark()),Refl(Shade(),Dark())),)+self.two_dark

    def test_dependent_image_accepts_matching_proof(self):
        for sigma in (self.two_dark,self.two_light):
            self.assertTrue(check_map(self.ctx2,self.empty,sigma))
            self.assertEqual(check_preserved(self.ctx2,self.empty,sigma,V(0),
                Eq(Shade(),V(1),V(1))), Eq(Shade(),sigma[1],sigma[1]))

    def test_mismatched_dependent_image_rejected(self):
        for images in ((Refl(Shade(),Light()),Dark()),
                       (Refl(Shade(),Dark()),Light())):
            with self.assertRaises(ValueError):
                check_map(self.ctx2,self.empty,images)

    def test_triple_dependency_correct_scope(self):
        self.assertTrue(check_map(self.ctx3,self.empty,self.three_dark))
        T=self.ctx3[-1]
        self.assertEqual(check_preserved(self.ctx3,self.empty,self.three_dark,V(0),
                                         shift(T,1)), subst(shift(T,1),self.three_dark))

    def test_composition_through_nonempty_context(self):
        intermediate=self.ctx1
        images=(Refl(Shade(),V(0)),V(0))
        self.assertTrue(check_map(self.ctx2,intermediate,images))
        for end in (self.dark,self.light):
            self.assertTrue(check_map(intermediate,self.empty,end))
            composed=composition(images,end)
            self.assertTrue(check_map(self.ctx2,self.empty,composed))
            for t in (V(0),V(1),Eq(Shade(),V(1),V(1))):
                self.assertEqual(subst(subst(t,images),end),subst(t,composed))

    def test_independent_multiple_trials(self):
        rng=random.Random(103)
        for _ in range(5800):
            c=rng.choice((self.ctx1,self.ctx2,self.ctx3))
            atom=rng.choice((Dark(),Light()))
            proof=Refl(Shade(),atom)
            proof2=Refl(Eq(Shade(),atom,atom),proof)
            images={1:(atom,),2:(proof,atom),3:(proof2,proof,atom)}[len(c)]
            self.assertTrue(check_map(c,self.empty,images))
            for i in range(len(c)):
                actual=type_of(V(i),c)
                self.assertEqual(check_preserved(c,self.empty,images,V(i),actual),
                                 subst(actual,images))

    def test_reflexivity_not_equality_reflection(self):
        with self.assertRaises(ValueError):
            check_equality(self.ctx1,self.empty,self.dark,V(0),Light(),Shade())

    def test_wrong_demanded_type_rejected(self):
        with self.assertRaises(ValueError):
            check_preserved(self.ctx2,self.empty,self.two_dark,V(0),Shade())

    def test_atomic_failure_has_no_partial_result(self):
        good=('typing',(V(0),Eq(Shade(),V(1),V(1))))
        bad=('typing',(V(0),Shade()))
        self.assertEqual(len(atomic(self.ctx2,self.empty,self.two_dark,[good,good])),2)
        with self.assertRaises(ValueError):
            atomic(self.ctx2,self.empty,self.two_dark,[good,bad])
        with self.assertRaises(ValueError):
            atomic(self.ctx2,self.empty,(Refl(Shade(),Light()),Dark()),[good])

    def test_empty_context_and_bad_arity(self):
        self.assertTrue(check_map((),(),()))
        with self.assertRaises(ValueError): check_map(self.ctx2,self.empty,self.dark)


if __name__ == '__main__':
    unittest.main()
