"""Compiler Cycle 01 static source-contract and independent oracle tests.

The Python checks DO NOT compile Monad .mon files or certify kernel terms.
They test integration invariants and a separate reference model used to spot
incorrect phi conventions and word/partial-register assumptions.
Run from any directory: python3 -m unittest discover -s core/tests -p
  'test_compiler_missing_modules_cycle01.py' -v
"""
from __future__ import annotations

from dataclasses import dataclass, replace
from pathlib import Path
import random
import re
import unittest

CORE = Path(__file__).resolve().parents[1]
NEW_MODULES = (
    'Compiler.Driver.RuntimeHIR',
    'Compiler.Pass.Erasure.Construct',
    'Compiler.Pass.Erasure.Verify',
    'Compiler.Semantics.Word.X64.Local.Arithmetic',
    'Compiler.Semantics.Word.X64.Local.BitLaws',
    'Compiler.Semantics.Word.X64.Local.Footprint',
    'Compiler.Semantics.Word.X64.Local.Universal',
)


def source(module: str) -> str:
    return (CORE / (module.replace('.', '/') + '.mon')).read_text(encoding='utf8')


def all_modules() -> dict[str, Path]:
    result = {}
    for path in CORE.rglob('*.mon'):
        content = path.read_text(encoding='utf8')
        match = re.search(r'^module\s+([\w.]+)\s+where', content, re.M)
        if match:
            result[match.group(1)] = path
    return result


@dataclass(frozen=True)
class ReferenceEdge:
    predecessor: int
    target: int
    arguments: tuple[int, ...]


@dataclass(frozen=True)
class ReferencePhi:
    value: int
    predecessors: tuple[tuple[int, int], ...]


def reference_erase(binder: int, target: int, edges: tuple[ReferenceEdge, ...], slot: int) -> ReferencePhi:
    # Conversion by source predecessor, never by the chronological block index.
    relevant = [(e.predecessor, e.arguments[slot]) for e in edges if e.target == target]
    if len({owner for owner, _ in relevant}) != len(relevant):
        raise ValueError('ambiguous phi predecessor')
    return ReferencePhi(binder, tuple(relevant))


def independent_phi_validates(phi: ReferencePhi, binder: int, target: int,
                               edges: tuple[ReferenceEdge, ...], slot: int) -> bool:
    # Independent mathematical relation: compare multisets of key/value pairs.
    expected = [(e.predecessor, e.arguments[slot]) for e in edges if e.target == target]
    if len(expected) != len({owner for owner, _ in expected}):
        return False
    if phi.value != binder or len(phi.predecessors) != len(expected):
        return False
    return sorted(phi.predecessors) == sorted(expected)


MOD64 = 1 << 64


def word(x: int) -> int:
    return x % MOD64


def setcc(old: int, truth: bool) -> int:
    return (old & (MOD64 - 256)) | int(truth)


class ModuleDependencyTests(unittest.TestCase):
    def test_all_seven_missing_imports_exist_at_exact_locations(self):
        for name in NEW_MODULES:
            self.assertTrue((CORE / (name.replace('.', '/') + '.mon')).is_file(), name)
            self.assertIn(f'module {name} where', source(name))

    def test_new_module_imports_are_satisfied_by_full_core_or_builtins(self):
        known = all_modules()
        for module in NEW_MODULES + ('Compiler.Test.MissingModulesCycle1',):
            for imp in re.findall(r'^import\s+([\w.]+)', source(module), re.M):
                self.assertTrue(imp in known or imp.startswith(('Builtin.', 'Data.')),
                                f'{module} imports unknown {imp}')

    def test_all_new_module_imports_are_acyclic(self):
        known = all_modules()
        deps = {name: re.findall(r'^import\s+([\w.]+)', p.read_text(encoding='utf8'), re.M)
                for name, p in known.items()}
        visiting, visited = set(), set()

        def visit(name):
            if name in visited:
                return
            self.assertNotIn(name, visiting, f'import cycle at {name}')
            visiting.add(name)
            for dependency in deps.get(name, []):
                if dependency in deps:
                    visit(dependency)
            visiting.remove(name)
            visited.add(name)

        for name in NEW_MODULES:
            visit(name)

    def test_no_triple_pipe_documentation(self):
        for module in NEW_MODULES + ('Compiler.Test.MissingModulesCycle1',):
            self.assertNotIn('|||', source(module))


class LoweringContracts(unittest.TestCase):
    def test_predecessor_argument_derivation(self):
        construction = source('Compiler.Pass.Erasure.Construct')
        for fragment in ('source-term-edges', 'source-edge-owner edge',
                         'runtime-target-arguments', 'incoming-at index incoming',
                         'make-block-phis', 'source-edges-unambiguous?',
                         'ConstructAmbiguousPredecessor'):
            self.assertIn(fragment, construction)

    def test_verifier_is_independent_of_constructor(self):
        verification = source('Compiler.Pass.Erasure.Verify')
        self.assertNotIn('import Compiler.Pass.Erasure.Construct', verification)
        self.assertNotIn('lower-runtime-graph', verification)
        for fragment in ('atom-corresponds?', 'instruction-corresponds?',
                         'verify-phi-sources', 'phi-source-exists?',
                         'term-corresponds?', 'verify-effect-ssa fuel graph'):
            self.assertIn(fragment, verification)

    def test_driver_checks_before_object_emission(self):
        driver = source('Compiler.Driver.RuntimeHIR')
        section = driver.split('compile-runtime-object : ', 1)[1].split(';;; IV.', 1)[0]
        self.assertLess(section.index('propose-runtime-lowering source'),
                        section.index('verify-runtime-lowering fuel source proposal'))
        self.assertLess(section.index('verify-runtime-lowering fuel source proposal'),
                        section.index('compile-effect-object fuel'))
        self.assertIn('readback-runtime-object', driver)
        self.assertIn('runtime-source-identical?', driver)
        self.assertIn('bytes-same?', driver)

    def test_precise_diamond_phi(self):
        edges = (ReferenceEdge(1, 3, (10,)), ReferenceEdge(2, 3, (11,)))
        proposal = reference_erase(12, 3, edges, 0)
        self.assertEqual(proposal, ReferencePhi(12, ((1, 10), (2, 11))))
        self.assertTrue(independent_phi_validates(proposal, 12, 3, edges, 0))
        self.assertFalse(independent_phi_validates(replace(proposal, predecessors=((1, 11), (2, 10))),
                                                   12, 3, edges, 0))

    def test_duplicate_source_to_target_is_not_silently_collapsed(self):
        edges = (ReferenceEdge(1, 3, (10,)), ReferenceEdge(1, 3, (11,)))
        with self.assertRaises(ValueError):
            reference_erase(12, 3, edges, 0)
        self.assertFalse(independent_phi_validates(ReferencePhi(12, ((1, 10), (1, 11))),
                                                   12, 3, edges, 0))

    def test_randomized_mutations_of_phi_inputs_fail(self):
        randomizer = random.Random(0xA6DA)
        for _ in range(1000):
            count = randomizer.randrange(2, 15)
            values = [randomizer.randrange(MOD64) for _ in range(count)]
            owners = randomizer.sample(range(100), count)
            edges = tuple(ReferenceEdge(owner, 50, (v,)) for owner, v in zip(owners, values))
            proposal = reference_erase(99, 50, edges, 0)
            self.assertTrue(independent_phi_validates(proposal, 99, 50, edges, 0))
            corrupt = list(proposal.predecessors)
            idx = randomizer.randrange(count)
            p, v = corrupt[idx]
            corrupt[idx] = (p, word(v + 1))
            self.assertFalse(independent_phi_validates(replace(proposal, predecessors=tuple(corrupt)),
                                                       99, 50, edges, 0))


class NativeWordContracts(unittest.TestCase):
    def test_universal_laws_do_not_promote_finite_checks_to_proofs(self):
        module = source('Compiler.Semantics.Word.X64.Local.Universal')
        self.assertIn('Refines rho S C', module)
        self.assertIn('step-native instruction S ≡ Right M', module)
        self.assertIn('StepCompletion rho instruction S M C', module)
        self.assertNotIn('import Compiler.Semantics.Word.X64.Local.BitLaws', module)
        self.assertNotIn('check-circuit-agreement', module)
        self.assertNotRegex(module, r'(?m)^\s*(axiom|postulate|assume)\b')

    def test_machine_word_operations_use_pre_state(self):
        arithmetic = source('Compiler.Semantics.Word.X64.Local.Arithmetic')
        self.assertIn('expected-binary operation destination operand before', arithmetic)
        self.assertIn('read-concrete-register destination before', arithmetic)
        self.assertIn('read-concrete-source operand before', arithmetic)
        self.assertIn('set-low-byte-value old truth', arithmetic)
        self.assertIn('flags-semantically-correct?', arithmetic)
        self.assertIn('fits-signed64?', arithmetic)
        self.assertIn('import Compiler.Target.X64.Select', arithmetic)

    def test_footprint_owns_memory_and_register_writes(self):
        footprint = source('Compiler.Semantics.Word.X64.Local.Footprint')
        for token in ('profile-write-registers', 'profile-write-memory',
                      'same-register-domain?', 'same-memory-domain?',
                      'concrete-state-equal?', 'register-frame-from',
                      'memory-frame-from', 'FootprintUndefinedRead',
                      'FootprintUnownedWrite'):
            self.assertIn(token, footprint)

    def test_full_adder_checks_all_eight_bit_triples(self):
        bitlaws = source('Compiler.Semantics.Word.X64.Local.BitLaws')
        for a in range(2):
            for b in range(2):
                for carry in range(2):
                    self.assertIn(f'full-adder-row? {a} {b} {carry}', bitlaws)
                    actual_sum = (a ^ b) ^ carry
                    actual_carry = (a & b) | (carry & (a | b))
                    self.assertEqual((actual_sum, actual_carry),
                                     ((a + b + carry) % 2, (a + b + carry) // 2))

    def test_random_word_two_address_alias_and_setcc(self):
        rng = random.Random(0x1EA4)
        for _ in range(5000):
            initial = rng.randrange(MOD64)
            other = rng.randrange(MOD64)
            self.assertEqual(word(initial + initial), ((initial << 1) & (MOD64 - 1)))
            self.assertEqual(word(initial - initial), 0)
            self.assertEqual(word(initial * other), (initial * other) & (MOD64 - 1))
            self.assertEqual(setcc(initial, True) >> 8, initial >> 8)
            self.assertEqual(setcc(initial, False) >> 8, initial >> 8)
            self.assertEqual(setcc(initial, True) & 255, 1)
            self.assertEqual(setcc(initial, False) & 255, 0)

    def test_adversarial_native_canaries_exposed(self):
        probes = source('Compiler.Test.MissingModulesCycle1')
        for name in ('addition-forgery-checker-rejected?',
                     'diamond-forgery-checker-rejected?',
                     'ambiguous-edge-rejected?', 'local-add-in-place?',
                     'local-sub-in-place?', 'local-setcc-byte?',
                     'missing-memory-rejected?', 'forged-add-rejected?',
                     'unknown-register-rejected?',
                     'all-missing-module-canaries?'):
            self.assertIn(name, probes)


if __name__ == '__main__':
    unittest.main()
