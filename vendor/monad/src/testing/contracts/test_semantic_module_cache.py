"""Cross-process semantic cache must preserve a certified leaf module."""

import os
import subprocess
import tempfile
import unittest
from pathlib import Path

from src.testing.monad_binary import find_test_asset


ROOT = Path(__file__).resolve().parents[3]
BINARY = ROOT / "build" / "bin" / "monad"


class SemanticModuleCacheTests(unittest.TestCase):
    def test_local_module_publishes_one_all_in_one_object(self):
        """A certified local module leaves one linkable metadata object."""
        if not BINARY.is_file():
            self.skipTest("compiler binary is not built")
        with tempfile.TemporaryDirectory(prefix="monad-local-mo-") as scratch:
            work = Path(scratch)
            (work / "Provider.mon").write_text("""
module Provider [answer]
define answer :: Int -> Int
  x -> x + 1
""")
            consumer = work / "Consumer.mon"
            consumer.write_text("""
import Provider
module Consumer []
show (answer 41)
""")
            env = os.environ.copy()
            env["MONAD_CORE"] = str(ROOT / "core")
            first = subprocess.run(
                [str(BINARY), str(consumer), "-q", "-o", str(work / "first")],
                cwd=work, env=env, capture_output=True, text=True, timeout=120,
            )
            self.assertEqual(first.returncode, 0, first.stdout + first.stderr)
            artifact = work / "Provider.module.mo"
            self.assertTrue(artifact.is_file(), sorted(p.name for p in work.iterdir()))
            self.assertFalse((work / "Provider.module.o").exists())
            self.assertFalse((work / "Provider.module.mqti").exists())
            self.assertFalse((work / "Provider.module.msem").exists())
            self.assertTrue((work / "Consumer.mo").is_file())
            self.assertFalse((work / "Consumer.o").exists())
            self.assertFalse((work / "Consumer.mqti").exists())
            ran = subprocess.run([str(work / "first")], cwd=work,
                                 capture_output=True, text=True, timeout=30)
            self.assertEqual(ran.returncode, 0, ran.stderr)
            self.assertEqual(ran.stdout, "42\n")
            before = artifact.stat().st_mtime_ns
            second = subprocess.run(
                [str(BINARY), str(consumer), "-v", "-o", str(work / "second")],
                cwd=work, env=env, capture_output=True, text=True, timeout=120,
            )
            self.assertEqual(second.returncode, 0, second.stdout + second.stderr)
            self.assertIn("Provider.mon (.mo is up to date)", second.stdout)
            self.assertEqual(artifact.stat().st_mtime_ns, before)

    def test_source_free_nullary_constructors_round_trip(self):
        if not BINARY.is_file():
            self.skipTest("compiler binary is not built")
        with tempfile.TemporaryDirectory(prefix="monad-semantic-ctor-") as scratch:
            work = Path(scratch)
            cache = work / "core-cache"
            prelude = work / "core" / "prelude"
            prelude.mkdir(parents=True)
            provider = prelude / "Tags.mon"
            provider.write_text("""
module Tags [Tags TagA TagB]
data Tags
  = TagA
  | TagB
""")
            source = work / "Consumer.mon"
            source.write_text("""
import Tags
module Consumer []
define choose :: Tags -> Int
  TagA -> 1
  TagB -> 2
show (choose TagB)
""")
            env = os.environ.copy()
            env["MONAD_CORE"] = str(work / "core")
            env["MONAD_CORE_CACHE"] = str(cache)
            env["MONAD_SEMANTIC_CACHE_TRACE"] = "1"

            def compile_to(name):
                return subprocess.run(
                    [str(BINARY), str(source), "-q", "-o", str(work / name)],
                    cwd=work, env=env, capture_output=True, text=True,
                    timeout=120,
                )

            first = compile_to("first")
            self.assertEqual(first.returncode, 0, first.stderr)
            artifact = cache / "prelude_Tags.module.mo"
            self.assertTrue(artifact.is_file(), first.stdout + first.stderr +
                            "\ncache=" + repr(sorted(str(p) for p in cache.glob("*"))))
            self.assertTrue(b".monad.sema" in artifact.read_bytes(),
                            first.stdout + first.stderr)
            provider.unlink()
            for suffix in (".module.o", ".module.mqti", ".module.msem"):
                candidate = cache / ("prelude_Tags" + suffix)
                if candidate.exists():
                    candidate.unlink()
            second = compile_to("second")
            self.assertEqual(second.returncode, 0, second.stderr)
            ran = subprocess.run([str(work / "second")], cwd=work,
                                 capture_output=True, text=True, timeout=30)
            self.assertEqual(ran.returncode, 0, ran.stderr)
            self.assertIn("2", ran.stdout)

    def test_default_build_links_metadata_object_without_semantic_cache_hit(self):
        if not BINARY.is_file():
            self.skipTest("compiler binary is not built")
        with tempfile.TemporaryDirectory(prefix="monad-default-mo-") as scratch:
            work = Path(scratch)
            core = work / "core"
            prelude = core / "prelude"
            prelude.mkdir(parents=True)
            (prelude / "Provider.mon").write_text("""
module Provider [answer]
define answer :: Int -> Int
  x -> x + 1
""")
            source = work / "Consumer.mon"
            source.write_text("""
import Provider
module Consumer []
show (answer 41)
""")
            env = os.environ.copy()
            env["MONAD_CORE"] = str(core)
            env["MONAD_CORE_CACHE"] = str(work / "cache")
            env.pop("MONAD_DISABLE_SEMANTIC_CACHE", None)
            result = subprocess.run(
                [str(BINARY), str(source), "-q", "-o", str(work / "program")],
                cwd=work, env=env, capture_output=True, text=True, timeout=120,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertTrue((work / "cache" / "prelude_Provider.module.mo").is_file())
            self.assertFalse((work / "cache" / "prelude_Provider.module.msem").exists())
            self.assertTrue(b".monad.sema" in
                            (work / "cache" / "prelude_Provider.module.mo").read_bytes())
            ran = subprocess.run([str(work / "program")], cwd=work,
                                 capture_output=True, text=True, timeout=30)
            self.assertEqual(ran.returncode, 0, ran.stderr)
            self.assertIn("42", ran.stdout)

    def test_finite_constructor_module_falls_back_to_source(self):
        if not BINARY.is_file():
            self.skipTest("compiler binary is not built")
        with tempfile.TemporaryDirectory(prefix="monad-semantic-bool-") as scratch:
            work = Path(scratch)
            cache = work / "core-cache"
            cache.mkdir()
            source = find_test_asset("core_data_list_algorithms.mon")
            env = os.environ.copy()
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_CORE_CACHE"] = str(cache)
            env["MONAD_SEMANTIC_CACHE_TRACE"] = "1"
            for name in ("first", "second"):
                result = subprocess.run(
                    [str(BINARY), str(source), "-q", "-o", str(work / name)],
                    cwd=work, env=env, capture_output=True, text=True,
                    timeout=120,
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertNotIn("[semantic-cache] hit Data.Bool", result.stdout)
            self.assertFalse((cache / "prelude_Data_Bool.module.msem").exists())

    def test_certified_leaf_survives_cross_process_cache_hit(self):
        if not BINARY.is_file():
            self.skipTest("compiler binary is not built")
        with tempfile.TemporaryDirectory(prefix="monad-semantic-cache-") as scratch:
            work = Path(scratch)
            cache = work / "core-cache"
            cache.mkdir()
            core = work / "core"
            prelude = core / "prelude"
            prelude.mkdir(parents=True)
            leaf = prelude / "CachedLeaf.mon"
            leaf.write_text("""
module CachedLeaf [answer answer-value]
define answer-value :: Int
  41
define answer :: Int -> Int
  x -> x + 1
""")
            source = work / "Consumer.mon"
            source.write_text("""
import CachedLeaf
module Consumer []
show (answer 41)
show answer-value
tests
  assert-eq (answer 41) 42 "cached function"
  assert-eq answer-value 41 "cached value"
""")
            env = os.environ.copy()
            env["MONAD_CORE"] = str(core)
            env["MONAD_CORE_CACHE"] = str(cache)
            env["MONAD_SEMANTIC_CACHE_TRACE"] = "1"

            def compile_to(name, *, timings=False):
                command = [str(BINARY), str(source), "-q", "-o", str(work / name)]
                if timings:
                    command.append("--timings")
                return subprocess.run(
                    command,
                    cwd=work, env=env, capture_output=True, text=True, timeout=120,
                )

            disabled_env = env.copy()
            disabled_env["MONAD_DISABLE_SEMANTIC_CACHE"] = "1"
            disabled = subprocess.run(
                [str(BINARY), str(source), "-q", "-o", str(work / "disabled")],
                cwd=work, env=disabled_env, capture_output=True, text=True,
                timeout=120,
            )
            self.assertEqual(disabled.returncode, 0, disabled.stderr)
            self.assertFalse((cache / "prelude_CachedLeaf.module.msem").exists())

            first = compile_to("first")
            self.assertEqual(first.returncode, 0, first.stderr)
            self.assertFalse((cache / "prelude_CachedLeaf.module.msem").exists())
            self.assertFalse((cache / "prelude_CachedLeaf.module.o").exists())
            self.assertFalse((cache / "prelude_CachedLeaf.module.mqti").exists())
            self.assertTrue(b".monad.sema" in
                            (cache / "prelude_CachedLeaf.module.mo").read_bytes())
            leaf_source = leaf.read_text()
            leaf.unlink()
            second = compile_to("second", timings=True)
            self.assertEqual(second.returncode, 0, second.stderr)
            self.assertIn("[semantic-cache] hit CachedLeaf", second.stdout)
            self.assertNotIn(f"[timing]\t{leaf}\twisp+parse", second.stdout)
            executed = subprocess.run(
                [str(work / "second")], cwd=work, capture_output=True,
                text=True, timeout=30,
            )
            self.assertEqual(executed.returncode, 0, executed.stderr)
            self.assertIn("42", executed.stdout)

            leaf.write_text(leaf_source.replace("x + 1", "x + 2"))
            changed = compile_to("changed")
            self.assertEqual(changed.returncode, 0, changed.stderr)
            self.assertNotIn("[semantic-cache] hit CachedLeaf", changed.stdout)
            executed = subprocess.run(
                [str(work / "changed")], cwd=work, capture_output=True,
                text=True, timeout=30,
            )
            self.assertEqual(executed.returncode, 0, executed.stderr)
            self.assertIn("43", executed.stdout)

            snapshot = cache / "prelude_CachedLeaf.module.mo"
            snapshot.write_bytes(b"truncated")
            malformed = compile_to("malformed")
            self.assertEqual(malformed.returncode, 0, malformed.stderr)
            self.assertNotIn("[semantic-cache] hit CachedLeaf", malformed.stdout)

            object_file = cache / "prelude_CachedLeaf.module.mo"
            object_file.write_bytes(b"truncated-object")
            mismatched = compile_to("mismatched")
            self.assertEqual(mismatched.returncode, 0, mismatched.stderr)
            self.assertNotIn("[semantic-cache] hit CachedLeaf", mismatched.stdout)

            interface = cache / "prelude_CachedLeaf.module.mo"
            interface.write_bytes(b"truncated-interface")
            changed_interface = compile_to("changed-interface")
            self.assertEqual(changed_interface.returncode, 0,
                             changed_interface.stderr)
            self.assertNotIn("[semantic-cache] hit CachedLeaf",
                             changed_interface.stdout)

            leaf.write_text("""
module CachedLeaf [answer answer-value]
define answer-value :: Int
  40
define helper :: Int -> Int
  x -> x + 2
define answer :: Int -> Int
  x -> helper x
""")
            source_dependent = compile_to("source-dependent")
            self.assertEqual(source_dependent.returncode, 0,
                             source_dependent.stderr)
            self.assertNotIn("[semantic-cache] hit CachedLeaf",
                             source_dependent.stdout)


if __name__ == "__main__":
    unittest.main()
