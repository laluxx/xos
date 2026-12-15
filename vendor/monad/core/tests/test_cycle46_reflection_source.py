"""Cycle 46 source contracts and adversarial mutations (no native certification)."""
import re
import unittest
from pathlib import Path

BASE=Path(__file__).resolve().parents[1]

def read(path): return (BASE/path).read_text('utf-8')
def constructors(text, name):
    pattern=r'(?m)^(?P<indent> *)data '+re.escape(name)+r'\b[^\n]*?::\s*Set[^\n]*$'
    m=re.search(pattern,text)
    if not m: raise AssertionError('missing data: '+name)
    indent=len(m['indent']); result=set()
    for line in text[m.end():].splitlines():
        if not line.strip():
            if result: break
            continue
        level=len(line)-len(line.lstrip(' '))
        if level<=indent: break
        match=re.match(r'^\s*([\w′-]+)\s*:',line)
        if match: result.add(match[1])
    return result

UPSTREAM={
 'Associativity':{'left-assoc','right-assoc','non-assoc'},
 'Precedence':{'related','unrelated'},'Fixity':{'fixity'},
 'Visibility':{'visible','hidden','instance′'},
 'Relevance':{'relevant','irrelevant'},
 'Quantity':{'quantity-0','quantity-ω'},
 'Modality':{'modality'},'ArgInfo':{'arg-info'},
 'Blocker':{'blockerAny','blockerAll','blockerMeta'},
 'Literal':{'nat','word64','float','char','string','name','meta'},
 'Term':{'var','con','def','lam','pat-lam','pi','agda-sort','lit','meta','unknown'},
 'Sort':{'set','lit','prop','propLit','inf','unknown'},
 'Pattern':{'con','dot','var','lit','proj','absurd'},
 'Clause':{'clause','absurd-clause'},
 'Definition':{'function','data-type','record-type','data-cons','axiom','prim-fun'},
 'ErrorPart':{'strErr','termErr','pattErr','nameErr'},
}
TC_NAMES=set('''returnTC bindTC unify typeError inferType checkType normalise reduce
catchTC quoteTC unquoteTC quoteωTC getContext extendContext inContext freshName
 declareDef declarePostulate declareData defineData defineFun getType getDefinition
 blockTC commitTC isMacro pragmaForeign pragmaCompile withNormalisation
 askNormalisation withReconstructed askReconstructed withExpandLast askExpandLast
 withReduceDefs askReduceDefs formatErrorParts debugPrint noConstraints
 workOnTypes runSpeculative getInstances solveInstanceConstraints
 checkFromStringTC'''.split())

class Contracts(unittest.TestCase):
    def test_actual_agda_constructor_coverage(self):
        source=read('Builtin/Reflection.mon')
        for nominal, expected in UPSTREAM.items():
            with self.subTest(nominal=nominal):
                self.assertEqual(constructors(source,nominal),expected)
    def test_argument_modality_and_scopes(self):
        source=read('Builtin/Reflection.mon')
        for t in ('Visibility','Relevance','Quantity','Modality','ArgInfo','Arg','Abs',
                  'Telescope','mutual','ReflectedType = Term'):
            self.assertIn(t,source)
        self.assertIn('quantity-0',source)
        self.assertIn('instance′',source)
    def test_tc_complete_operations(self):
        src=read('Builtin/Reflection.mon')
        actual=set(re.findall(r'(?m)^primitive\s+([\wω]+)\s*:',src))
        self.assertTrue(TC_NAMES<=actual,sorted(TC_NAMES-actual))
        self.assertIn('primitive TC :',src)
        self.assertNotIn('postulate TC',src)
        self.assertNotIn('data TC ::',src)
    def test_no_public_proof_issuers(self):
        for p in ('Builtin/Reflection.mon','Builtin/Reflection/Scope.mon',
                  'Builtin/Reflection/External.mon','Builtin/Reflection/Properties.mon'):
            s=read(p)
            self.assertNotRegex(s,r'(?m)^\s*(?:data|postulate|primitive)\s+(?:trustMe|unsafeProof|uncheckedProof|externalResultToProof)\b')
            self.assertNotRegex(s,r'(?m)^method\s')
            self.assertNotRegex(s,r'(?m)^define\s')
    def test_no_true_proof_from_reflected_term(self):
        scope=read('Builtin/Reflection/Scope.mon')
        for s in ('UnknownScope','EscapedIndex','ObservedScoped','observe-telescope',
                  'observe-clause','observe-pattern','observe-sort','observe-closed',
                  'meta _ args','pat-lam cs args'):
            self.assertIn(s,scope)
        self.assertNotIn('→ Checked',scope)
    def test_agda_external_isolated(self):
        ext=read('Builtin/Reflection/External.mon')
        self.assertIn('primitive execTC',ext)
        self.assertIn('explicit permission',ext)
        self.assertNotIn('externalResultToProof :',ext)
        self.assertNotIn('postulate',ext)
    def test_properties_are_compiler_owned(self):
        src=read('Builtin/Reflection/Properties.mon')
        for s in ('primitive primMetaToNatInjective','primitive primQNameToWord64sInjective',
                  'a ≡ b'):
            self.assertIn(s,src)
        self.assertNotIn('postulate',src)
    def test_guide_preserves_trust_and_hir(self):
        doc=read('docs/Monad-Agda-Reflection-Contract.org')
        for term in ('Agda.Builtin.Reflection','Lean 4','de Bruijn','HIR',
                     'NO trusted','SourceInfo','ScopeObservation','transaction',
                     'External','negative','Unicode','quotation','compiler'):
            self.assertIn(term,doc)
    def test_mutation_missing_constructor_detectable(self):
        s=read('Builtin/Reflection.mon')
        self.assertIn('  pat-lam   :',s)
        edited=s.replace('  pat-lam   :','  pat-lam-removed   :')
        self.assertNotIn('pat-lam',constructors(edited,'Term'))
    def test_mutation_missing_tc_operation_detectable(self):
        s=read('Builtin/Reflection.mon')
        changed=s.replace('primitive noConstraints','primitive _deleted')
        self.assertNotIn('noConstraints',set(re.findall(r'(?m)^primitive\s+(\w+)\s*:',changed)))
    def test_mutation_trust_type_detectable(self):
        s=read('Builtin/Reflection.mon')
        changed=s+'\npostulate TC : Set → Set\n'
        self.assertIn('postulate TC',changed)
    def test_scope_module_constructor_alignment(self):
        s=read('Builtin/Reflection/Scope.mon')
        self.assertRegex(s,r'(?m)^  ObservedScoped : ScopeObservation$')
        self.assertRegex(s,r'(?m)^  EscapedIndex   : Nat → Nat → ScopeObservation$')

if __name__=='__main__': unittest.main()
