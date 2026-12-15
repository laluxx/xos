"""Cycle 89 contracts and independent finite-model tests.

Does not compile Monad, replay Monad proof objects, or mechanically prove
subject reduction. The reference model is deliberately separate from the
Monad implementation; it checks finite semantic scenarios and regressions.
"""
from __future__ import annotations

from pathlib import Path
from random import Random
import subprocess
import unittest
import sys

ROOT = Path(__file__).resolve().parents[1]
AGDA = ROOT / 'Syntax/Agda/Core'


def read(module: str) -> str:
    return (AGDA / module).read_text(encoding='utf8')


class Cycle89SourceContracts(unittest.TestCase):
    SOURCES = (
        'Checkers/KernelNativeBetaReplay.mon',
        'Checkers/KernelSpineBetaReplay.mon',
        'Rules/KernelHeadTrace.mon',
        'Checkers/KernelHeadReplay.mon',
        'Checkers/KernelHeadExamples.mon',
    )

    def test_paper_style_and_single_syntax(self):
        for module in self.SOURCES:
            with self.subTest(module=module):
                s = read(module)
                for literal in (';;; Commentary:', ';;; Code:', ';;; I.'):
                    self.assertIn(literal, s)
                for forbidden in ('unsafeCoerce', 'postulate ', '{!!}',
                                  'data SCExpr', 'data KernelSignature ::'):
                    self.assertNotIn(forbidden, s)

    def test_native_beta_is_in_canonical_conversion_judgment(self):
        rules = read('Rules/KernelCaseTyping.mon')
        self.assertEqual(rules.count('data KernelConverts ::'), 1)
        self.assertEqual(rules.count('data KernelHasType ::'), 1)
        for tok in ('KCBetaNative :',
                    'KernelHasType kernel Γ (App (Lam D body) argument) A',
                    'KernelHasType kernel Γ (instantiate n body argument) A',
                    'KernelConverts kernel Γ (App (Lam D body) argument)'):
            self.assertIn(tok, rules)

    def test_beta_reconstructs_source_and_reduct(self):
        s = read('Checkers/KernelNativeBetaReplay.mon')
        for token in ('public-synth-native fuel kernel Γ',
                      'instantiate n body argument',
                      'check-native-term fuel kernel Γ target A',
                      'KCBetaNative source-proof target-proof',
                      'same-scoped original source',
                      'same-scoped reduct target', 'same-scoped result A'):
            self.assertIn(token, s)
        self.assertLess(s.index('public-synth-native fuel kernel Γ'),
                        s.index('check-native-term fuel kernel Γ target A'))

    def test_application_spine_rechecks_both_endpoints(self):
        s = read('Checkers/KernelSpineBetaReplay.mon')
        for token in ('SpineBetaApplication :', 'reconstruct-spine-beta fuel kernel Γ f',
                      'public-synth-native fuel kernel Γ source',
                      'check-native-term fuel kernel Γ target A',
                      'KCApplication (spine-beta-conversion reduction)',
                      'KCOrdinary ConvRefl'):
            self.assertIn(token, s)
        self.assertNotIn('BetaInArgument', s)

    def test_strategy_is_indexed_not_a_label(self):
        s = read('Rules/KernelHeadTrace.mon')
        for token in ('KernelTypedHeadStep kernel Γ source target A ReduceBeta',
                      'KernelTypedHeadStep kernel Γ source target A ReduceIota',
                      'NativeSpineBetaCertificate kernel Γ source middle A',
                      'NativeIotaCertificate kernel Γ source middle A',
                      'HeadTakeBeta', 'HeadTakeIota',
                      'KCTransitive (spine-beta-conversion first)',
                      'KCTransitive (native-iota-conversion first)'):
            self.assertIn(token, s)

    def test_replay_rejects_partial_prefix_and_wrong_endpoint(self):
        s = read('Checkers/KernelHeadReplay.mon')
        for tok in ('HeadAt Z err', 'HeadAt (S position) err',
                    'HeadWrongType', 'HeadWrongTarget', 'HeadStartRejected',
                    'HeadBetaRejected', 'HeadIotaRejected',
                    'replay-head-steps fuel kernel Γ middle A',
                    'same-scoped actual target',
                    'check-native-term fuel kernel Γ source A'):
            self.assertIn(tok, s)

    def test_atomic_kernel_and_compiler_reuse(self):
        goals = read('Rules/KernelProgramGoals.mon')
        checker = read('Checkers/KernelProgramChecking.mon')
        evidence = read('Rules/KernelProgramEvidence.mon')
        self.assertIn('GoalHeadTrace :', goals)
        self.assertIn('GoalHasHeadTrace :', goals)
        self.assertIn('replay-exact-head-trace fuel kernel Γ', checker)
        self.assertIn('GoalHeadTraceRejected', checker)
        self.assertIn('head-trace-source trace', evidence)
        self.assertIn('head-trace-target trace', evidence)
        self.assertIn('head-trace-conversion trace', evidence)
        self.assertIn('judgments-of goals checked',
                      read('Checkers/KernelTypedHandoff.mon'))

    def test_examples_use_linked_families_and_all_beta_steps(self):
        s = read('Checkers/KernelHeadExamples.mon')
        for tok in ('Program linked-declarations',
                    'GoalHeadTrace [ReduceIota, ReduceBeta]',
                    'GoalHeadTrace [ReduceIota, ReduceBeta, ReduceBeta, ReduceBeta]',
                    'GoalHeadTrace [ReduceBeta]', 'pigment-head-handoff',
                    'palette-head-handoff', 'wrong-beta-target',
                    'extra-beta-step', 'invalid-zero-step', 'failed-tail-atomicity'):
            self.assertIn(tok, s)

    def test_import_closure(self):
        sys.path.insert(0, str(ROOT / 'tools'))
        from cycle81_core_audit import inspect
        report = inspect(ROOT)
        self.assertEqual(report['missing_edge_count'], 0, report)

    def test_native_gate_is_not_a_python_fallback(self):
        gate = ROOT / 'tests/run_cycle89_monadc.sh'
        s = gate.read_text()
        self.assertIn('BLOCKED:', s)
        self.assertIn('MONAD_CYCLE89_NATIVE_DRIVER', s)
        self.assertNotIn('unittest', s)
        run = subprocess.run(['bash', str(gate)], capture_output=True, text=True)
        self.assertEqual(run.returncode, 2)
        self.assertIn('BLOCKED', run.stderr)


# A separate bounded reference semantics: no Monad code is executed.
# Values: de Bruijn variable, annotated lambda, application, constructor,
# or closed-family case with exact constructor inventory.
def v(i): return ('v', i)
def lam(A, body): return ('lam', A, body)
def app(f, a): return ('app', f, a)
def con(name, *xs): return ('con', name, *xs)
def case(scrutinee, family, arms): return ('case', scrutinee, family, tuple(arms))


def shift(t, inc, depth=0):
    tag, *xs = t
    if tag == 'v':
        return v(xs[0] + inc if xs[0] >= depth else xs[0])
    if tag == 'lam':
        return lam(xs[0], shift(xs[1], inc, depth+1))
    if tag == 'app':
        return app(shift(xs[0], inc, depth), shift(xs[1], inc, depth))
    if tag == 'con':
        return con(xs[0], *(shift(x, inc, depth) for x in xs[1:]))
    if tag == 'case':
        return case(shift(xs[0], inc, depth), xs[1],
                    [(k, shift(b, inc, depth)) for k, b in xs[2]])
    raise ValueError('unknown term')


def substitute(t, argument, depth=0):
    tag, *xs = t
    if tag == 'v':
        return shift(argument, depth) if xs[0] == depth else v(xs[0]-1 if xs[0]>depth else xs[0])
    if tag == 'lam':
        return lam(xs[0], substitute(xs[1], argument, depth+1))
    if tag == 'app':
        return app(substitute(xs[0], argument, depth), substitute(xs[1], argument, depth))
    if tag == 'con':
        return con(xs[0], *(substitute(x, argument, depth) for x in xs[1:]))
    if tag == 'case':
        return case(substitute(xs[0], argument, depth), xs[1],
                    [(k, substitute(b, argument, depth)) for k, b in xs[2]])
    raise ValueError('unknown term')


CTOR = {'light':('Shade',()), 'dark':('Shade',()),
        'ink':('Pigment',('Shade',)),
        'empty':('Palette',()),
        'extend':('Palette',('Shade','Pigment','Palette'))}
FAMILIES = {'Shade':('light','dark'), 'Pigment':('ink',),
            'Palette':('empty','extend')}


def infer(t, ctx=()):
    tag,*xs=t
    if tag == 'v': return ctx[xs[0]]
    if tag == 'lam': return ('arr',xs[0],infer(xs[1],(xs[0],)+ctx))
    if tag == 'app':
        f=infer(xs[0],ctx); a=infer(xs[1],ctx)
        if not (isinstance(f, tuple) and len(f) == 3 and f[0] == 'arr' and f[1] == a):
            raise ValueError('ill-typed application')
        return f[2]
    if tag == 'con':
        family,domains=CTOR[xs[0]]
        if len(xs)-1 != len(domains) or any(infer(a,ctx)!=d for a,d in zip(xs[1:],domains)):
            raise ValueError('unsaturated or ill-typed constructor')
        return family
    if tag == 'case':
        scrutinee,family,arms=xs
        if infer(scrutinee,ctx)!=family: raise ValueError('case of foreign family')
        if len(arms)!=len(FAMILIES[family]) or {k for k,_ in arms}!=set(FAMILIES[family]):
            raise ValueError('missing or extra branch')
        codomain=None
        for key, body in arms:
            _,domains=CTOR[key]
            actual=infer(body,ctx)
            for d in domains:
                if not isinstance(actual,tuple) or actual[0]!='arr' or actual[1]!=d:
                    raise ValueError('branch telescope not checked')
                actual=actual[2]
            if codomain is None: codomain=actual
            elif actual!=codomain: raise ValueError('inconsistent case motive')
        return codomain
    raise ValueError('unknown term')


def beta_spine(t):
    if t[0]!='app': raise ValueError('neutral beta')
    f,a=t[1:]
    if f[0]=='lam': return substitute(f[2],a)
    return app(beta_spine(f),a)


def iota(t):
    if t[0]!='case' or t[1][0]!='con': raise ValueError('neutral iota')
    _, scrutinee,family,arms=t
    name,*args=scrutinee[1:]
    if name not in FAMILIES[family]: raise ValueError('foreign head')
    branch = dict(arms)[name]
    for a in args: branch=app(branch,a)
    return branch


def replay(t, A, instructions, expected):
    if infer(t)!=A: raise ValueError('invalid source')
    for tag in instructions:
        nxt={'beta':beta_spine,'iota':iota}[tag](t)
        if infer(nxt)!=A: raise ValueError('subject reduction failed')
        t=nxt
    if t!=expected: raise ValueError('forged final endpoint')
    return t


class IndependentFiniteModel(unittest.TestCase):
    def test_iota_beta_chain(self):
        dark=con('dark'); ink=con('ink',dark)
        source=case(ink,'Pigment',[('ink',lam('Shade',v(0)))])
        self.assertEqual(replay(source,'Shade',['iota','beta'],dark),dark)

    def test_curried_spine_four_step(self):
        dark=con('dark'); ink=con('ink',dark); empty=con('empty')
        branch=lam('Shade',lam('Pigment',lam('Palette',empty)))
        arms=[('empty',empty),('extend',branch)]
        pal=con('extend',dark,ink,empty)
        source=case(pal,'Palette',arms)
        self.assertEqual(replay(source,'Palette',['iota','beta','beta','beta'],empty),empty)

    def test_seeded_capture_avoiding_spine(self):
        rng=Random(89081)
        shades=[con('light'),con('dark')]
        for _ in range(3200):
            a=rng.choice(shades)
            b=rng.choice(shades)
            term=app(app(lam('Shade',lam('Shade',v(1))),a),b)
            self.assertEqual(replay(term,'Shade',['beta','beta'],a),a)
            with self.assertRaises(ValueError):
                replay(term,'Shade',['beta','beta'],b if a!=b else con('ink',a))

    def test_seeded_adversarial_steps(self):
        rng=Random(89082)
        shades=[con('light'),con('dark')]
        for _ in range(3200):
            a=rng.choice(shades)
            term=app(lam('Shade',v(0)),a)
            with self.assertRaises(ValueError): replay(term,'Pigment',['beta'],a)
            with self.assertRaises(ValueError): replay(term,'Shade',['iota'],a)
            with self.assertRaises(ValueError): replay(term,'Shade',['beta','beta'],a)
            with self.assertRaises(ValueError): replay(con('ink'),'Pigment',[],con('ink'))

    def test_bogus_family_coverage_and_branch_types(self):
        dark=con('dark')
        with self.assertRaises(ValueError): infer(case(dark,'Shade',[('dark',dark)]))
        with self.assertRaises(ValueError): infer(case(dark,'Shade',
            [('light',con('ink',dark)),('dark',dark)]))
        with self.assertRaises(ValueError): infer(con('extend',dark))
        with self.assertRaises(ValueError): infer(case(con('ink',dark),'Shade',
            [('light',dark),('dark',dark)]))


if __name__=='__main__': unittest.main()
