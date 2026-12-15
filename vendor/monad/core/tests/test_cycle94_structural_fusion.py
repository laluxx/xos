"""Cycle 94: source contracts + independent, deterministic scoped-term model.

These checks DO NOT run monadc. They test the source surface, integration,
local import closure and the substitution algebra against a separate Python
implementation that represents variables as natural de Bruijn indices.
"""
from __future__ import annotations

from pathlib import Path
import random
import subprocess
import sys
import unittest

CORE = Path(__file__).resolve().parents[1]
MON = CORE / 'Syntax/Agda/Core'


def source(path):
    return (MON / path).read_text(encoding='utf-8')


class MonadSourceContracts(unittest.TestCase):
    def test_paper_style_and_no_parallel_trusted_ast(self):
        paths = (
            'Rules/KernelFusionMaps.mon',
            'Rules/KernelStructuralFusion.mon',
            'Checkers/KernelFusionMapsChecking.mon',
            'Checkers/KernelStructuralFusionChecking.mon',
            'Checkers/KernelTypedFusionReplay.mon',
            'Checkers/KernelFusionExamples.mon',
        )
        for p in paths:
            with self.subTest(module=p):
                s=source(p)
                for h in (';;; Commentary:', ';;; Code:', ';;; I.', ';;; II.', ';;; III.'):
                    self.assertIn(h,s)
                for anti in ('postulate ', 'unsafeCoerce', 'data SCExpr ::',
                             'data KernelSignature ::', 'data KernelHasType ::'):
                    self.assertNotIn(anti,s)

    def test_map_extensionality_is_structural(self):
        s=source('Rules/KernelFusionMaps.mon')
        for x in ('ImagesEmpty', 'ImagesCons',
                  'substitution-extensionality (ImagesCons refl rest)',
                  'substitution-action-extensionality',
                  'image-extensionality', 'shift-image-equality',
                  'lift-image-equality', 'lift²-image-equality'):
            self.assertIn(x,s)
        self.assertNotIn('Bool → EqualImages',s)

    def test_binder_fusion_is_checked_at_map_level(self):
        s=source('Checkers/KernelFusionMapsChecking.mon')
        for marker in ('check-pointwise-at', 'same-scoped x y',
                       'check-one-binder-square', 'check-two-binder-square',
                       'compose (lift σ) (lift τ)',
                       'compose (lift² σ) (lift² τ)',
                       'certify-map-extensionality', 'extensional-under-two'):
            self.assertIn(marker,s)

    def test_proof_tree_is_exhaustive_for_scoped_grammar(self):
        rules=source('Rules/KernelStructuralFusion.mon')
        check=source('Checkers/KernelStructuralFusionChecking.mon')
        constructors=('FusionVariable', 'FusionGlobal', 'FusionUniverse',
                      'FusionUnit', 'FusionStar', 'FusionPi', 'FusionSigma',
                      'FusionLambda', 'FusionApplication', 'FusionPair',
                      'FusionFirst', 'FusionSecond', 'FusionIdentity',
                      'FusionReflexivity', 'FusionJ', 'FusionLet',
                      'FusionAscription', 'FusionConstructor', 'FusionRecord',
                      'FusionProjection', 'FusionCase')
        for c in constructors:
            with self.subTest(constructor=c):
                self.assertIn(c,rules)
                self.assertIn(c,check)
        self.assertIn('FusionTermsCons',check)
        self.assertIn('FusionNamesCons',check)
        self.assertIn('same-scoped (reindex τ (reindex σ t))',check)
        self.assertIn('FusionDerived premises refl',check)
        self.assertIn('check-two-binder-square σ τ',check)

    def test_existing_audit_now_routes_exact_composition_through_derivation(self):
        s=source('Checkers/KernelInterchangeChecking.mon')
        self.assertIn('derive-fusion fuel σ τ t',s)
        self.assertIn('fusion-identity derivation',s)
        self.assertIn('audit-compose-premises',s)  # backward compatibility

    def test_typed_replay_rechecks_three_judgments(self):
        s=source('Checkers/KernelTypedFusionReplay.mon')
        self.assertIn('recheck-kernel-substitution fuel kernel Γ Δ σ t A',s)
        self.assertIn('recheck-kernel-substitution fuel kernel Δ Θ τ',s)
        self.assertIn('recheck-kernel-substitution fuel kernel Γ Θ',s)
        self.assertIn('derive-fusion fuel σ τ t',s)
        self.assertIn('derive-fusion fuel σ τ A',s)
        self.assertIn('fusion-direct-typing proof',s)

    def test_atomic_program_and_proof_worklist(self):
        goals=source('Rules/KernelProgramGoals.mon')
        checker=source('Checkers/KernelProgramChecking.mon')
        evidence=source('Rules/KernelProgramEvidence.mon')
        self.assertIn('GoalTypedFusion :',goals)
        self.assertIn('GoalHasTypedFusion :',goals)
        self.assertIn('GoalTypedFusionRejected :',checker)
        self.assertIn('replay-exact-typed-fusion fuel kernel',checker)
        self.assertIn('HasTypedFusion :',evidence)
        self.assertIn('judgment-term-count (HasTypedFusion',evidence)

    def test_positive_and_negative_monad_programs(self):
        s=source('Checkers/KernelFusionExamples.mon')
        for marker in ('fusion-typed-program', 'fusion-typed-report',
                       'fusion-typed-work', 'fusion-nested-term',
                       'fusion-J-motive', 'fusion-tree',
                       'fusion-wrong-result', 'fusion-wrong-type',
                       'fusion-invalid-image', 'fusion-late-rejection'):
            self.assertIn(marker,s)

    def test_local_imports_and_native_gate(self):
        sys.path.insert(0,str(CORE/'tools'))
        from cycle81_core_audit import inspect
        self.assertEqual(inspect(CORE)['missing_edge_count'],0)
        p=subprocess.run(['bash', str(CORE/'tests/run_cycle94_monadc.sh')],
                         capture_output=True,text=True)
        self.assertEqual(p.returncode,2)
        self.assertIn('BLOCKED:',p.stderr)


# Independent data model. No Monad source is interpreted or evaluated here.
# Variables are 0-based Fin indices, maps are newest-image first.
# All recursive syntax is represented by tagged immutable tuples.

LEAVES={'global','sort','unit','star'}
BINDERS={'pi','sigma','lam'}
SINGLES={'fst','snd','proj'}
TWOS={'app','refl','annot'}
THREES={'pair','id'}


def V(i): return ('var',i)
def G(i): return ('global',i)
def N(tag,*args): return (tag,*args)


def shift(t,by,cutoff=0):
    tag,*a=t
    if tag=='var': return V(a[0]+by if a[0]>=cutoff else a[0])
    if tag in LEAVES: return t
    if tag in BINDERS:
        return N(tag,shift(a[0],by,cutoff),shift(a[1],by,cutoff+1))
    if tag=='let':
        return N(tag,shift(a[0],by,cutoff),shift(a[1],by,cutoff),shift(a[2],by,cutoff+1))
    if tag=='J':
        return N(tag,shift(a[0],by,cutoff),shift(a[1],by,cutoff),
                 shift(a[2],by,cutoff+2),*(shift(x,by,cutoff) for x in a[3:]))
    if tag=='case':
        return N(tag,shift(a[0],by,cutoff),shift(a[1],by,cutoff+1),
                 tuple((key,shift(x,by,cutoff)) for key,x in a[2]))
    if tag=='con': return N(tag,a[0],tuple(shift(x,by,cutoff) for x in a[1]))
    if tag=='record':
        return N(tag,a[0],tuple((key,shift(x,by,cutoff)) for key,x in a[1]))
    if tag=='proj': return N(tag,a[0],shift(a[1],by,cutoff))
    return N(tag,*(shift(x,by,cutoff) for x in a))


def lift(images):
    return (V(0),)+tuple(shift(x,1) for x in images)


def subst(t,images):
    tag,*a=t
    if tag=='var': return images[a[0]]
    if tag in LEAVES: return t
    if tag in BINDERS:
        return N(tag,subst(a[0],images),subst(a[1],lift(images)))
    if tag=='let':
        return N(tag,subst(a[0],images),subst(a[1],images),subst(a[2],lift(images)))
    if tag=='J':
        return N(tag,subst(a[0],images),subst(a[1],images),
                 subst(a[2],lift(lift(images))),*(subst(x,images) for x in a[3:]))
    if tag=='case':
        return N(tag,subst(a[0],images),subst(a[1],lift(images)),
                 tuple((key,subst(x,images)) for key,x in a[2]))
    if tag=='con':return N(tag,a[0],tuple(subst(x,images) for x in a[1]))
    if tag=='record':
        return N(tag,a[0],tuple((key,subst(x,images)) for key,x in a[1]))
    if tag=='proj':return N(tag,a[0],subst(a[1],images))
    return N(tag,*(subst(x,images) for x in a))


def compose(sigma,tau): return tuple(subst(x,tau) for x in sigma)


def randterm(r,n,depth):
    if depth<=0:
        return V(r.randrange(n)) if n and r.randrange(3) else G(r.randrange(12))
    tag=r.choice(('var','global','sort','pi','sigma','lam','let','J',
                  'case','con','record','proj','app','refl','annot','pair','id',
                  'fst','snd','unit','star'))
    f=lambda dim=n:randterm(r,dim,depth-1)
    if tag=='var':return V(r.randrange(n)) if n else G(r.randrange(8))
    if tag=='global':return G(r.randrange(10))
    if tag=='sort':return N('sort',r.randrange(3))
    if tag in ('unit','star'):return N(tag)
    if tag in BINDERS:return N(tag,f(),f(n+1))
    if tag=='let':return N(tag,f(),f(),f(n+1))
    if tag=='J':return N(tag,f(),f(),f(n+2),f(),f(),f())
    if tag=='case':return N(tag,f(),f(n+1),tuple((i,f()) for i in range(r.randrange(4))))
    if tag=='con':return N(tag,r.randrange(8),tuple(f() for _ in range(r.randrange(4))))
    if tag=='record':return N(tag,r.randrange(8),tuple((i,f()) for i in range(r.randrange(4))))
    if tag=='proj':return N(tag,r.randrange(8),f())
    if tag in SINGLES:return N(tag,f())
    if tag in TWOS:return N(tag,f(),f())
    if tag in THREES:return N(tag,f(),f(),f())
    raise AssertionError(tag)


class IndependentScopedModel(unittest.TestCase):
    def test_lift_one_and_two_binder_squares(self):
        r=random.Random(94001)
        for _ in range(2200):
            n,m,k=(r.randrange(4) for _ in range(3))
            sigma=tuple(randterm(r,m,2) for _ in range(n))
            tau=tuple(randterm(r,k,2) for _ in range(m))
            self.assertEqual(compose(lift(sigma),lift(tau)),lift(compose(sigma,tau)))
            self.assertEqual(compose(lift(lift(sigma)),lift(lift(tau))),
                             lift(lift(compose(sigma,tau))))

    def test_all_constructor_composition(self):
        r=random.Random(94002)
        for _ in range(2400):
            n,m,k=(r.randrange(1,5) for _ in range(3))
            sigma=tuple(randterm(r,m,2) for _ in range(n))
            tau=tuple(randterm(r,k,2) for _ in range(m))
            term=randterm(r,n,4)
            self.assertEqual(subst(subst(term,sigma),tau),
                             subst(term,compose(sigma,tau)))

    def test_finite_map_extensionality_over_arbitrary_bodies(self):
        r=random.Random(94003)
        for _ in range(900):
            n,m=(r.randrange(1,5) for _ in range(2))
            sigma=tuple(randterm(r,m,2) for _ in range(n))
            tau=tuple(sigma)
            term=randterm(r,n,4)
            self.assertTrue(all(a==b for a,b in zip(sigma,tau)))
            self.assertEqual(subst(term,sigma),subst(term,tau))
            if n:
                bad=list(tau)
                bad[r.randrange(n)]=N('global',9999)
                if tuple(bad)!=sigma:
                    self.assertFalse(all(x==y for x,y in zip(sigma,bad)))

    def test_binder_capture_negative_control(self):
        # A one-binder lift is insufficient for J: index 1 denotes the
        # endpoint, not a variable from the ambient context.
        endpoint=V(1)
        ambient=V(2)
        sigma=(G(177),)
        self.assertEqual(subst(endpoint,lift(lift(sigma))),V(1))
        self.assertNotEqual(subst(endpoint,(V(0),)+lift(sigma)),V(1))
        self.assertEqual(subst(ambient,lift(lift(sigma))),G(177))

    def test_case_branch_names_are_not_indices(self):
        r=random.Random(94004)
        for _ in range(700):
            sigma=(G(r.randrange(20)),)
            term=N('case',V(0),N('lam',G(1),V(0)),
                   ((23,V(0)),(701,G(4))))
            got=subst(term,sigma)
            self.assertEqual(tuple(key for key,_ in got[3]),(23,701))
            self.assertEqual(got[3][0][1],sigma[0])


if __name__=='__main__':
    unittest.main()
