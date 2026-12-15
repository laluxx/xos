"""Cycle 53 resolved-scope and dependent-telescope regressions."""
from dataclasses import replace
from pathlib import Path
import random
import unittest

import cycle53_agda_modules_reference as m
import scoped_kernel_reference as k


def atom(name, ident=None, typ=None, body=None, public=True):
    return m.Export(name, 'name', ident or 'T.' + name,
                    typ if typ is not None else k.Unit(),
                    body if body is not None else k.Star(), public=public)


def module(path, *entries):
    return m.ModuleInterface(path, (), tuple(entries))


NAT = module('Data.Nat', atom('zero'), atom('suc'), atom('private', public=False))
BOOL = module('Data.Bool', atom('zero', 'B.zero'), atom('true', 'B.true'))
NAT_REF = m.instantiate(NAT)
BOOL_REF = m.instantiate(BOOL)


class TestModuleScope(unittest.TestCase):
    def test_import_qualified_only(self):
        s = m.Scope().import_module(NAT_REF)
        self.assertEqual(s.lookup('Data.Nat.zero').identity, 'T.zero')
        with self.assertRaises(m.ModuleError):
            s.lookup('zero')
        with self.assertRaises(m.ModuleError):
            s.lookup('Nat')

    def test_import_alias(self):
        s = m.Scope().import_module(NAT_REF, 'ℕ')
        self.assertEqual(s.lookup('ℕ.zero').identity, 'T.zero')
        with self.assertRaises(m.ModuleError):
            s.lookup('zero')

    def test_open_existing_import(self):
        s = m.Scope().import_module(NAT_REF).open_module('Data.Nat')
        self.assertEqual(s.lookup('zero').identity, s.lookup('Data.Nat.zero').identity)

    def test_open_import_directive(self):
        s = m.execute(m.Scope(), m.parse_directive('open import Data.Nat using (zero) public'),
                      {'Data.Nat': NAT})
        self.assertEqual(s.lookup('zero').identity, 'T.zero')
        self.assertEqual(s.exported_interface('Prelude').members[0].identity, 'T.zero')
        with self.assertRaises(m.ModuleError):
            s.lookup('suc')

    def test_private_name_hidden(self):
        with self.assertRaises(m.ModuleError):
            m.Scope().import_module(NAT_REF).lookup('Data.Nat.private')

    def test_open_using_hiding_coexist(self):
        s = m.Scope().import_module(NAT_REF)
        options = m.Modifiers(using=(m.Selector('zero'),), hiding=(m.Selector('suc'),))
        self.assertEqual(s.open_module('Data.Nat', options).lookup('zero').identity, 'T.zero')

    def test_using_hiding_overlap_rejected(self):
        with self.assertRaises(m.ModuleError):
            m.Modifiers(using=(m.Selector('zero'),), hiding=(m.Selector('zero'),))

    def test_rename(self):
        s = m.Scope().import_module(NAT_REF)
        options = m.Modifiers(renaming=((m.Selector('zero'),m.Selector('𝟘')),))
        out = s.open_module('Data.Nat',options)
        self.assertEqual(out.lookup('𝟘').identity, out.lookup('Data.Nat.zero').identity)
        with self.assertRaises(m.ModuleError):
            out.lookup('zero')

    def test_renaming_source_cannot_overlap_using(self):
        with self.assertRaises(m.ModuleError):
            m.Modifiers(using=(m.Selector('zero'),),
                        renaming=((m.Selector('zero'),m.Selector('𝟘')),))

    def test_renaming_target_cannot_overlap_using(self):
        with self.assertRaises(m.ModuleError):
            m.Modifiers(using=(m.Selector('suc'),),
                        renaming=((m.Selector('zero'),m.Selector('suc')),))

    def test_duplicate_renaming_rejected(self):
        with self.assertRaises(m.ModuleError):
            m.Modifiers(renaming=((m.Selector('zero'),m.Selector('x')),
                                  (m.Selector('suc'),m.Selector('x'))))

    def test_unknown_selection_fails(self):
        with self.assertRaises(m.ModuleError):
            m.select(NAT_REF,m.Modifiers(using=(m.Selector('absent'),)))

    def test_ambiguous_open_deferred(self):
        s=m.Scope().import_module(NAT_REF,'N').import_module(BOOL_REF,'B')
        s=s.open_module('N').open_module('B')
        with self.assertRaisesRegex(m.ModuleError,'ambiguous'):
            s.lookup('zero')
        self.assertEqual(s.lookup('N.zero').identity,'T.zero')
        self.assertEqual(s.lookup('B.zero').identity,'B.zero')

    def test_duplicate_same_reference_not_ambiguous(self):
        s=m.Scope().import_module(NAT_REF,'N').open_module('N').open_module('N')
        self.assertEqual(s.lookup('zero').identity,'T.zero')

    def test_local_shadows_open(self):
        local=m.Binding('zero','name','Local.zero',typ=k.Unit())
        s=m.Scope().import_module(NAT_REF,'N').open_module('N').define(local)
        self.assertEqual(s.lookup('zero').identity,'Local.zero')

    def test_public_open_reexports_without_changing_identity(self):
        s=m.Scope().import_module(NAT_REF,'N').open_module('N',m.Modifiers(public=True))
        prelude=s.exported_interface('Prelude')
        downstream=m.Scope().import_module(prelude,'P').open_module('P')
        self.assertEqual(downstream.lookup('zero').identity,'T.zero')
        self.assertEqual(downstream.lookup('P.zero').identity,'T.zero')

    def test_private_open_is_not_reexported(self):
        s=m.Scope().import_module(NAT_REF,'N').open_module('N')
        self.assertEqual(s.exported_interface('P').members, ())

    def test_alias_same_module(self):
        s=m.Scope().import_module(NAT_REF,'Original')
        s=m.execute(s,m.parse_directive('module Alias = Original'),{})
        self.assertTrue(s.lookup('Alias.zero').same_object(s.lookup('Original.zero')))

    def test_separate_module_object_and_name_namespace(self):
        inner=module('Parent.Inner',atom('x'))
        dual=module('Parent',atom('Inner'),
                    m.Export('Inner','module','Parent.Inner',child=inner))
        s=m.Scope().import_module(m.instantiate(dual),'P')
        opts=m.Modifiers(using=(m.Selector('Inner','module'),))
        s=s.open_module('P',opts)
        self.assertEqual(s.lookup('Inner.x').identity,'T.x')
        with self.assertRaises(m.ModuleError):
            s.lookup('Inner','name')
        self.assertEqual(s.lookup('P.Inner','name').identity,'T.Inner')

    def test_renaming_module_namespace_only(self):
        inner=module('P.Inner',atom('x'))
        dual=module('P',atom('Inner'),m.Export('Inner','module','P.Inner',child=inner))
        opts=m.Modifiers(renaming=((m.Selector('Inner','module'),m.Selector('I','module')),))
        s=m.Scope().import_module(m.instantiate(dual),'P').open_module('P',opts)
        self.assertEqual(s.lookup('I.x').identity,'T.x')
        self.assertEqual(s.lookup('Inner','name').identity,'T.Inner')

    def test_nested_qualified_module(self):
        inner=module('P.Inner',atom('x'))
        parent=module('P',m.Export('Inner','module','P.Inner',child=inner))
        s=m.Scope().import_module(m.instantiate(parent))
        self.assertEqual(s.lookup('P.Inner.x').identity,'T.x')

    def test_bad_duplicate_export(self):
        with self.assertRaises(m.ModuleError):
            module('P',atom('x'),atom('x','Another.x'))

    def test_wrong_scope_from_unvalidated_raw_export(self):
        with self.assertRaises(m.ModuleError):
            module('P',atom('x',typ=k.Var(0)))

    def test_wrong_type_of_definition_rejected(self):
        with self.assertRaises(m.ModuleError):
            module('P',atom('x',body=k.Unit()))

    def test_invalid_import_does_not_mutate_scope(self):
        scope=m.Scope().import_module(NAT_REF,'N')
        with self.assertRaises(m.ModuleError):
            m.execute(scope,m.parse_directive('open N using (undefined)'),{})
        self.assertEqual(scope.opened,())
        self.assertEqual(scope.lookup('N.zero').identity,'T.zero')

    def test_unloaded_module_requires_loader_effect(self):
        with self.assertRaises(m.ModuleError):
            m.execute(m.Scope(),m.parse_directive('import NotLoaded'),{})

    def test_cannot_forge_bad_identity(self):
        with self.assertRaises(m.ModuleError):
            m.Export('x','name','not nfc \u0065\u0301',typ=k.Unit())


class TestDependentInstantiation(unittest.TestCase):
    # (A : Set₀) (x : A); export witness : A = x
    PARAMS = (('A', k.Sort(0)), ('x', k.Var(0)))
    MODULE = m.ModuleInterface('Parameterized', PARAMS,
        (m.Export('witness','name','P.witness',k.Var(1),k.Var(0)),))

    def test_successful_dependent_substitution(self):
        resolved=m.instantiate(self.MODULE,(k.Unit(),k.Star()))
        self.assertEqual(resolved.members[0].typ,k.Unit())
        self.assertEqual(resolved.members[0].instantiation,(k.Unit(),k.Star()))

    def test_reject_second_argument_at_dependent_type(self):
        with self.assertRaisesRegex(m.ModuleError,'x'):
            m.instantiate(self.MODULE,(k.Unit(),k.Unit()))

    def test_reject_universe_as_type_argument(self):
        with self.assertRaises(m.ModuleError):
            m.instantiate(self.MODULE,(k.Sort(0),k.Star()))

    def test_reject_wrong_arity(self):
        for args in ((),(k.Unit(),),(k.Unit(),k.Star(),k.Star())):
            with self.subTest(args=args),self.assertRaises(m.ModuleError):
                m.instantiate(self.MODULE,args)

    def test_bad_telescope(self):
        with self.assertRaises(m.ModuleError):
            m.ModuleInterface('Bad',(('A',k.Var(0)),),())

    def test_export_body_checked_in_dependent_context(self):
        with self.assertRaises(m.ModuleError):
            m.ModuleInterface('Bad',self.PARAMS,
                (m.Export('bad','name','Bad.bad',k.Var(1),k.Var(1)),))

    def test_distinct_instances_preserve_origin_not_type(self):
        one=m.instantiate(self.MODULE,(k.Unit(),k.Star()))
        two=m.instantiate(self.MODULE,(k.Sigma(k.Unit(),k.Unit()),
            k.Pair(k.Star(),k.Star(),k.Sigma(k.Unit(),k.Unit()))))
        self.assertEqual(one.members[0].identity,two.members[0].identity)
        self.assertNotEqual(one.members[0].typ,two.members[0].typ)
        self.assertFalse(one.members[0].same_object(two.members[0]))


class TestPresentationCategory(unittest.TestCase):
    def test_identity_composition_and_associativity(self):
        src=NAT_REF.members
        mid=tuple(replace(x,visible='a'+str(i)) for i,x in enumerate(src))
        dst=tuple(replace(x,visible='b'+str(i)) for i,x in enumerate(src))
        end=tuple(replace(x,visible='c'+str(i)) for i,x in enumerate(src))
        f=m.ScopeView.to(src,mid);g=m.ScopeView.to(mid,dst);h=m.ScopeView.to(dst,end)
        self.assertEqual(m.ScopeView.identity(src).then(f),f)
        self.assertEqual(f.then(m.ScopeView.identity(mid)),f)
        self.assertEqual(f.then(g).then(h),f.then(g.then(h)))

    def test_dependent_type_cannot_be_changed_by_view(self):
        src=m.instantiate(TestDependentInstantiation.MODULE,(k.Unit(),k.Star())).members
        with self.assertRaises(m.ModuleError):
            m.ScopeView(src,(replace(src[0],typ=k.Sort(0)),),(0,))

    def test_incomplete_or_forged_map_rejected(self):
        src=NAT_REF.members
        for mapping in ((),(0,99)):
            with self.assertRaises(m.ModuleError):
                m.ScopeView(src,src,mapping)

    def test_noncomposable_views_rejected(self):
        with self.assertRaises(m.ModuleError):
            m.ScopeView.identity(NAT_REF.members).then(m.ScopeView.identity(BOOL_REF.members))

    def test_random_permutations_preserve_category_laws(self):
        rng=random.Random(0xC053)
        src=tuple(m.instantiate(module('E',*(atom(f'x{i}') for i in range(12)))).members)
        for _ in range(40):
            shuffled=list(src);rng.shuffle(shuffled)
            target=tuple(replace(x,visible=f'new{n}') for n,x in enumerate(shuffled))
            f=m.ScopeView.to(src,target)
            self.assertEqual(m.ScopeView.identity(src).then(f),f)
            self.assertEqual(f.then(m.ScopeView.identity(target)),f)


class TestDirectiveParsing(unittest.TestCase):
    def test_directive_samples(self):
        lines = ('import Data.Nat', 'import Data.Nat as ℕ',
                 'open import Data.Nat public using (zero; suc)',
                 'open ℕ using (zero) renaming (suc to successor)',
                 'open ℕ using (module Inner) hiding (bad) public',
                 'module Alias = ℕ',
                 'open ℕ renaming (module Inner to module I)')
        for line in lines:
            with self.subTest(line=line):
                self.assertIsInstance(m.parse_directive(line),m.Directive)

    def test_fail_closed_unsupported_forms(self):
        lines = ('module M = Param Nat leqNat', 'open', 'import',
                 'open N using (x', 'open N using (x y)',
                 'open N unknown', 'open N using (x) using (y)',
                 'import A renaming (x to y)', 'open N using (x) hiding (x)',
                 'module M =', 'open N renaming (x to x; y to x)')
        for line in lines:
            with self.subTest(line=line),self.assertRaises(m.ModuleError):
                m.parse_directive(line)


class TestSourceContract(unittest.TestCase):
    def test_compiler_facing_module_exists(self):
        root=Path(__file__).resolve().parents[1]
        native=(root/'Syntax'/'Agda'/'ModuleTheory.mon').read_text()
        for requirement in ('module Syntax.Agda.ModuleTheory',
                            'import Syntax.Agda', 'import Builtin.Reflection',
                            'data AgdaNamespace', 'data ModuleCandidate',
                            'data ModuleScope', 'module-reindex',
                            'opaque primitive check-module-applicationTC',
                            'NoModuleEvidence', 'ModuleBlocked'):
            self.assertIn(requirement,native)
        self.assertNotIn('unsafeCoerce',native)

    def test_existing_agda_reader_now_projects_directives(self):
        root=Path(__file__).resolve().parents[1]
        source=(root/'Syntax'/'Agda.mon').read_text()
        self.assertIn('agda-module-directive-tokens-in',source)
        self.assertIn('agda-module-directive-head?',source)
        self.assertIn('agda-module-directive-tokens agda-proof-module-projection',source)
        self.assertIn('AgdaOtherDeclaration tokens',source)
        self.assertIn('agda-module-directive-tokens\n   expand-agda-block]',source)

    def test_native_gate_not_substitutable_with_reference(self):
        root=Path(__file__).resolve().parents[1]
        gate=(root/'tests'/'run_cycle53_native.sh').read_text()
        self.assertIn('command -v monadc',gate)
        self.assertIn('MONAD_NATIVE_AGDA_MODULE_GATE',gate)
        self.assertIn('command -v agda',gate)
        self.assertIn('exit 2',gate)


if __name__=='__main__':
    unittest.main()
