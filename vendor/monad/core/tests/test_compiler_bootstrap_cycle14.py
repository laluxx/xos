"""Cycle 14: independent Python oracle for module scheduling/link provenance.

This code DOES NOT execute Monad's `.mon` functions. It exercises the declared
model with hostile inputs, checks source import closure, and validates the
necessary ELF relocation multiset invariants. No native monadc or HOL4 proof
is implied. The native test gate is intentionally separate.
"""
from __future__ import annotations

from dataclasses import dataclass, replace
from pathlib import Path
import random
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
B = ROOT / "Compiler" / "Bootstrap"


class Reject(ValueError):
    pass


@dataclass(frozen=True)
class Sig:
    args: tuple[str, ...]
    result: str


@dataclass(frozen=True)
class Function:
    name: str
    signature: Sig
    declared: tuple[tuple[str, Sig], ...] = ()
    calls: tuple[str, ...] = ()
    body: tuple = ()


@dataclass(frozen=True)
class Manifest:
    modules: tuple[Function, ...]
    hosts: tuple[tuple[str, Sig], ...] = ()


def uniqueness(names, description):
    if not all(names):
        raise Reject(f"empty {description} name")
    if len(set(names)) != len(names):
        raise Reject(f"duplicate {description}")


def resolve(manifest):
    """ABI lookup against the original manifest, never against a proposed plan."""
    names = [f.name for f in manifest.modules]
    host_names = [name for name, _ in manifest.hosts]
    uniqueness(names, "export")
    uniqueness(host_names, "host")
    if set(names) & set(host_names):
        raise Reject("host/export collision")
    providers = {m.name: m.signature for m in manifest.modules}
    hosts = dict(manifest.hosts)
    edges = {}
    for module in manifest.modules:
        imports = [name for name, _ in module.declared]
        uniqueness(imports, "foreign") if imports else None
        edges[module.name] = []
        for name, signature in module.declared:
            if name in providers:
                if name == module.name:
                    raise Reject("self-call requires SCC lowering")
                if providers[name] != signature:
                    raise Reject(f"ABI mismatch {module.name} -> {name}")
                edges[module.name].append(name)
            elif name in hosts:
                if hosts[name] != signature:
                    raise Reject(f"host ABI mismatch {name}")
            else:
                raise Reject(f"unresolved symbol {name}")
    return edges


def schedule(manifest):
    edges = resolve(manifest)
    todo = list(manifest.modules)
    done = []
    while todo:
        idx = next((i for i, unit in enumerate(todo)
                    if all(dep in {x.name for x in done} for dep in edges[unit.name])), None)
        if idx is None:
            raise Reject(f"blocked on cycle: {[f.name for f in todo]}")
        done.append(todo.pop(idx))
    return tuple(done)


def audit(manifest, proposed):
    """Does not use the producer's 'ready' predicate or selection algorithm."""
    resolve(manifest)
    orig = {f.name: f for f in manifest.modules}
    if len(orig) != len(proposed):
        raise Reject("schedule length")
    seen = set()
    hosts = dict(manifest.hosts)
    for candidate in proposed:
        if candidate.name in seen:
            raise Reject("duplicated item")
        if candidate.name not in orig:
            raise Reject("unknown item")
        if candidate != orig[candidate.name]:
            raise Reject("mutated typed source")
        for target, signature in orig[candidate.name].declared:
            if target in orig:
                if target not in seen:
                    raise Reject("dependency scheduled too late")
                if signature != orig[target].signature:
                    raise Reject("ABI changed")
            elif hosts.get(target) != signature:
                raise Reject("missing or incompatible host")
        seen.add(candidate.name)
    if seen != set(orig):
        raise Reject("missing source")
    return True


def cycle_witness(edges):
    """Concrete directed path ending in an already visited node."""
    def walk(node, path):
        if node in path:
            return path + (node,)
        for nxt in edges[node]:
            result = walk(nxt, path + (node,))
            if result:
                return result
        return None
    for node in edges:
        witness = walk(node, ())
        if witness:
            return witness
    return None


def check_cycle(edges, witness):
    if not witness or witness[-1] not in witness[:-1]:
        return False
    return all(b in edges.get(a, ()) for a, b in zip(witness, witness[1:]))


def audit_relocations(function, elf_owner, elf_relocations):
    """Calls and relocations are multisets; PLT32 addend is exactly -4."""
    if function.name != elf_owner:
        raise Reject("unexpected ELF owner")
    if len(function.calls) != len(elf_relocations):
        raise Reject("missing or duplicated call site")
    inventory = list(function.calls)
    for symbol, kind, addend in elf_relocations:
        if kind != "PLT32" or addend != -4:
            raise Reject("not a sysv call relocation")
        if symbol not in inventory:
            raise Reject("call provenance mismatch")
        inventory.remove(symbol)
    if inventory:
        raise Reject("unconsumed call")
    return True


NAT = "unsigned64"
PTR = "pointer64"
BOOL = "boolean64"
LEAF = Function("leaf", Sig((), NAT), (), (), ("return 37",))
MIDDLE = Function("middle", Sig((), NAT), (("leaf", Sig((), NAT)),),
                  ("leaf",), ("call leaf", "return"))
ROOT_FN = Function("root", Sig((), NAT), (("middle", Sig((), NAT)),),
                   ("middle",), ("call middle", "return"))
SHUFFLED = Manifest((ROOT_FN, LEAF, MIDDLE))


class BootstrapCycle14ReferenceTests(unittest.TestCase):
    def assert_rejected(self, fn):
        with self.assertRaises(Reject):
            fn()

    def test_stable_schedule(self):
        result = schedule(SHUFFLED)
        self.assertEqual(tuple(f.name for f in result), ("leaf", "middle", "root"))
        self.assertTrue(audit(SHUFFLED, result))

    def test_rejects_early_caller(self):
        self.assert_rejected(lambda: audit(SHUFFLED, SHUFFLED.modules))

    def test_rejects_omission_and_duplicate(self):
        self.assert_rejected(lambda: audit(SHUFFLED, (LEAF, MIDDLE)))
        self.assert_rejected(lambda: audit(SHUFFLED, (LEAF, LEAF, ROOT_FN)))
        self.assert_rejected(lambda: resolve(Manifest((LEAF, LEAF))))

    def test_rejects_source_mutation_under_same_symbol(self):
        modified = replace(MIDDLE, body=("forged code",))
        self.assert_rejected(lambda: audit(SHUFFLED, (LEAF, modified, ROOT_FN)))
        modified = replace(MIDDLE, calls=("different",))
        self.assert_rejected(lambda: audit(SHUFFLED, (LEAF, modified, ROOT_FN)))

    def test_rejects_external_provider_and_abi_spoofing(self):
        self.assert_rejected(lambda: resolve(Manifest((ROOT_FN,))))
        wrong = replace(MIDDLE, declared=(("leaf", Sig((NAT,), NAT)),))
        self.assert_rejected(lambda: resolve(Manifest((LEAF, wrong))))
        wrong = replace(MIDDLE, declared=(("leaf", Sig((), PTR)),))
        self.assert_rejected(lambda: resolve(Manifest((LEAF, wrong))))

    def test_rejects_duplicate_names_and_host_collision(self):
        self.assert_rejected(lambda: resolve(Manifest((replace(LEAF, name=""),))))
        self.assert_rejected(lambda: resolve(Manifest((LEAF,), (("leaf", LEAF.signature),))))
        self.assert_rejected(lambda: resolve(Manifest((LEAF,), (("h", LEAF.signature),
                                                           ("h", LEAF.signature)))))
        duplicate = replace(ROOT_FN, declared=(("leaf", LEAF.signature),
                                               ("leaf", LEAF.signature)))
        self.assert_rejected(lambda: resolve(Manifest((LEAF, duplicate))))

    def test_host_contract_is_explicit_and_not_self_hosting(self):
        user = Function("consumer", Sig((), NAT), (("ffi", Sig((PTR,), NAT)),),
                        ("ffi",), ("extern",))
        manifest = Manifest((user,), (("ffi", Sig((PTR,), NAT)),))
        self.assertEqual(len(schedule(manifest)), 1)
        self.assertTrue(manifest.hosts)  # hosted != closed
        self.assert_rejected(lambda: resolve(Manifest((user,))))
        self.assert_rejected(lambda: resolve(Manifest((user,),
                                      (("ffi", Sig((NAT,), NAT)),))))

    def test_self_and_mutual_recursion_rejected_with_real_witness(self):
        rec = Function("rec", Sig((), NAT), (("rec", Sig((), NAT)),))
        self.assert_rejected(lambda: resolve(Manifest((rec,))))
        a = Function("a", Sig((), NAT), (("b", Sig((), NAT)),))
        b = Function("b", Sig((), NAT), (("a", Sig((), NAT)),))
        manifest = Manifest((a, b))
        graph = resolve(manifest)
        self.assert_rejected(lambda: schedule(manifest))
        self.assertTrue(check_cycle(graph, cycle_witness(graph)))
        self.assertFalse(check_cycle(graph, ("a", "b", "a", "x")))

    def test_relocations_multiplicity_and_abi(self):
        fn = replace(ROOT_FN, calls=("middle", "middle", "middle"))
        self.assertTrue(audit_relocations(fn, "root", [("middle", "PLT32", -4)] * 3))
        self.assert_rejected(lambda: audit_relocations(fn, "root",
                                 [("middle", "PLT32", -4)] * 2))
        self.assert_rejected(lambda: audit_relocations(fn, "root",
                                 [("middle", "PLT32", -4),
                                  ("wrong", "PLT32", -4),
                                  ("middle", "PLT32", -4)]))
        self.assert_rejected(lambda: audit_relocations(fn, "root",
                                 [("middle", "PC32", -4)] * 3))
        self.assert_rejected(lambda: audit_relocations(fn, "root",
                                 [("middle", "PLT32", 0)] * 3))
        self.assert_rejected(lambda: audit_relocations(fn, "other",
                                 [("middle", "PLT32", -4)] * 3))

    def test_randomized_dag_topologies_and_stable_order(self):
        randomizer = random.Random(14012026)
        for count in (1, 2, 3, 7, 17, 35):
            for _ in range(80):
                dependencies = {}
                functions = []
                for i in range(count):
                    picks = tuple(f"f{j}" for j in range(i)
                                  if randomizer.randrange(4) == 0)
                    dependencies[f"f{i}"] = list(picks)
                    functions.append(Function(f"f{i}", Sig((), NAT),
                                     tuple((name, Sig((), NAT)) for name in picks),
                                     picks, (i,)))
                randomizer.shuffle(functions)
                manifest = Manifest(tuple(functions))
                plan = schedule(manifest)
                self.assertTrue(audit(manifest, plan))
                self.assertFalse(cycle_witness(resolve(manifest)))
                position = {m.name: i for i, m in enumerate(plan)}
                for m in plan:
                    self.assertTrue(all(position[dep] < position[m.name]
                                        for dep in dependencies[m.name]))
                self.assertEqual(schedule(manifest), plan)

    def test_randomized_adversarial_mutations(self):
        randomizer = random.Random(14)
        plan = list(schedule(SHUFFLED))
        for i in range(120):
            corrupted = plan.copy()
            index = randomizer.randrange(3)
            corrupted[index] = replace(corrupted[index], body=("poison", i))
            self.assert_rejected(lambda: audit(SHUFFLED, tuple(corrupted)))

    def test_source_import_closure_and_documented_capability(self):
        modules = [*B.glob("*.mon"), ROOT / "Compiler/Test/BootstrapCycle14.mon"]
        self.assertGreaterEqual(len(modules), 8)
        code_lines = 0
        for path in modules:
            source = path.read_text()
            self.assertNotIn("|||", source)
            self.assertIn("module Compiler.", source)
            for import_name in re.findall(r"^import\s+([\w.]+)", source, re.M):
                if import_name.startswith("Compiler."):
                    imported = ROOT / (import_name.replace(".", "/") + ".mon")
                    self.assertTrue(imported.is_file(), (path.name, import_name))
            code_lines += sum(bool(line.strip()) and
                              not line.lstrip().startswith((";;;", "|", ":"))
                              for line in source.splitlines())
        self.assertGreaterEqual(code_lines, 1000)
        self.assertLessEqual(code_lines, 2000)


if __name__ == "__main__":
    unittest.main()
