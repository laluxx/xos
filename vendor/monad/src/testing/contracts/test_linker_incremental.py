"""Contracts for Monad's incremental linker foundation.

The first linker stage intentionally leaves ELF emission to the system linker,
but its file-space model and persistence are production code and must obey the
same fail-closed invariants as later native emission stages.
"""

from __future__ import annotations

import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest

from src.testing.monad_binary import resolve_monad_binary, resolve_runtime_archive


ROOT = Path(__file__).resolve().parents[3]
LINKER = ROOT / "src" / "tooling" / "linker"
FIXTURE = ROOT / "src" / "testing" / "contracts" / "fixtures" / "linker_incremental_space_test.c"
MONAD = resolve_monad_binary()
RUNTIME = resolve_runtime_archive(MONAD)


class LinkerIncrementalContracts(unittest.TestCase):
    def test_design_document_commits_the_incremental_invariants(self):
        design = (LINKER / "design.org").read_text(encoding="utf-8")
        for phrase in (
            "stable linker allocation identity",
            "high end",
            "size + size / 3",
            "reconstructible",
            ".mldstate",
            "transaction",
            "oracle",
            "deterministic",
        ):
            self.assertIn(phrase.lower(), design.lower())

    def test_allocator_and_state_round_trip_under_sanitizers(self):
        cc = shutil.which(os.environ.get("CC", "clang")) or shutil.which("cc")
        self.assertIsNotNone(cc)
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            binary = root / "linker-space-contract"
            state = root / "fixture.mldstate"
            cmd = [
                cc,
                "-std=c11", "-Wall", "-Wextra", "-Werror",
                "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
                "-I", str(LINKER),
                str(FIXTURE),
                str(LINKER / "incremental_space.c"),
                str(LINKER / "link_state.c"),
                "-o", str(binary),
            ]
            subprocess.run(cmd, check=True, cwd=ROOT)
            run = subprocess.run(
                [str(binary), str(state)], check=True, cwd=ROOT,
                text=True, capture_output=True,
                env={**os.environ, "ASAN_OPTIONS": "detect_leaks=1"},
            )
            self.assertIn("contracts: ok", run.stdout)

    def test_compiler_link_path_is_transactional_and_shadow_native(self):
        main = (ROOT / "src" / "main.c").read_text(encoding="utf-8")
        prepare = main.index("mld_link_plan_prepare")
        # The oracle may be skipped by the shadow-mode reuse shortcut
        # (reuse_link ? 0 : system(cmd)); the transaction boundary is that
        # every oracle execution happens strictly between prepare and commit.
        oracle = main.index("int rc = reuse_link ? 0 : system(cmd);", prepare)
        commit = main.index("mld_link_plan_commit", oracle)
        self.assertLess(prepare, oracle)
        self.assertLess(oracle, commit)
        # Commit must remain guarded by successful oracle linking.
        window = main[oracle:commit + 256]
        self.assertIn("if (rc == 0)", window)
        self.assertIn("mld_link_plan_commit", window)


    def test_real_compiler_retains_state_and_failed_oracle_does_not_commit(self):
        source_text = """\
define main :: Int -> Int
  _ -> 0

main 0
"""
        with tempfile.TemporaryDirectory(prefix="monadc-link-state-") as td:
            temp = Path(td)
            source = temp / "Main.mon"
            output = temp / "Main"
            source.write_text(source_text, encoding="utf-8")
            env = os.environ.copy()
            env["MONAD_CORE"] = str(ROOT / "core")
            env["MONAD_RUNTIME_LIB"] = str(RUNTIME)
            env["MONAD_LINK_TRACE"] = "1"

            def compile_with(environment):
                return subprocess.run(
                    [str(MONAD), str(source), "-o", str(output)],
                    cwd=ROOT, env=environment, text=True,
                    stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                    check=False,
                )

            first = compile_with(env)
            self.assertEqual(first.returncode, 0, first.stderr[-4000:])
            self.assertIn("generation=1", first.stderr)
            first_match = re.search(r"inputs=(\d+).*allocated=(\d+)", first.stderr)
            self.assertIsNotNone(first_match, first.stderr)
            self.assertGreater(int(first_match.group(1)), 0)
            self.assertEqual(first_match.group(1), first_match.group(2))
            state = Path(str(output) + ".mldstate")
            self.assertTrue(state.is_file())

            second = compile_with(env)
            self.assertEqual(second.returncode, 0, second.stderr[-4000:])
            self.assertIn("generation=2", second.stderr)
            match = re.search(r"inputs=(\d+).*retained=(\d+).*allocated=(\d+)", second.stderr)
            self.assertIsNotNone(match, second.stderr)
            self.assertEqual(match.group(1), match.group(2))
            self.assertEqual(match.group(3), "0")

            # A failing oracle must not commit. The shadow-mode reuse
            # shortcut legitimately skips the oracle when nothing changed,
            # so first CHANGE the source to force a real oracle attempt.
            source.write_text(source_text + "\n(define extra :: Int 1)\n",
                              encoding="utf-8")
            fake_bin = temp / "fake-bin"
            fake_bin.mkdir()
            fake_clang = fake_bin / "clang"
            fake_clang.write_text("#!/bin/sh\nexit 97\n", encoding="utf-8")
            fake_clang.chmod(0o755)
            failed_env = env.copy()
            failed_env["PATH"] = str(fake_bin) + os.pathsep + env.get("PATH", "")
            failed = compile_with(failed_env)
            self.assertNotEqual(failed.returncode, 0,
                                "a failed oracle link must fail the compile")

            third = compile_with(env)
            self.assertEqual(third.returncode, 0, third.stderr[-4000:])
            self.assertIn("generation=3", third.stderr)

            # Corrupt cache state is disposable and rebuilt rather than trusted.
            state.write_bytes(b"not-a-valid-link-state")
            recovered = compile_with(env)
            self.assertEqual(recovered.returncode, 0, recovered.stderr[-4000:])
            self.assertIn("generation=1", recovered.stderr)
            self.assertIn("state=recovered", recovered.stderr)

    def test_build_frontends_discover_linker_through_tooling_bridges(self):
        make = (ROOT / "make").read_text(encoding="utf-8")
        cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")

        # Keep the linker implementation under src/tooling/linker/ without
        # teaching either build frontend a linker-specific source rule.  The
        # existing tooling source discovery compiles these tiny bridge TUs.
        self.assertIn('("qtt", "concurrency", "effects", "tooling", "emit")', make)
        self.assertIn("src/tooling/*.c", cmake)

        bridges = {
            "linker_incremental_space.c": "linker/incremental_space.c",
            "linker_state.c": "linker/link_state.c",
            "linker_native.c": "linker/monad_linker.c",
        }
        for bridge_name, implementation in bridges.items():
            bridge = (ROOT / "src" / "tooling" / bridge_name).read_text(encoding="utf-8")
            self.assertIn(implementation, bridge)


if __name__ == "__main__":
    unittest.main()
