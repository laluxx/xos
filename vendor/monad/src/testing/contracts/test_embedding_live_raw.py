"""Machine ABI and allocation proof for closed calls in the persistent image."""
import os
import json
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[3]
FIXTURE = ROOT / "src/testing/contracts/fixtures/embedding/branches/live-source/atom.embedding.44.live-source.closed-native-calls/host.c"


@unittest.skipIf(os.name == "nt", "GNU linker allocation wrapping is a Linux host contract")
class ClosedLiveNativeCalls(unittest.TestCase):
    def test_closed_native_calls_do_not_allocate_and_keep_generations(self):
        self.exercise_host([], verify_cache_reuse=True)

    def test_native_host_boundary_under_address_and_undefined_sanitizers(self):
        # Instrument the C host; the linked compiler archive and ORC-generated
        # machine code have their own production sanitizer gates.
        self.exercise_host(["-fsanitize=address,undefined", "-fno-omit-frame-pointer"])

    def exercise_host(self, instrumentation, verify_cache_reuse=False):
        llvm = shlex.split(subprocess.check_output(
            ["llvm-config", "--ldflags", "--libs", "core", "orcjit", "native", "passes", "--system-libs"],
            text=True))
        with tempfile.TemporaryDirectory(prefix="monadc-live-raw-") as temp:
            binary = Path(temp) / "host"
            build = subprocess.run([
                "cc", "-std=c11", "-O2", "-g", "-rdynamic", "-Wl,--undefined=monad_live_evaluator_run", "-iquote", str(ROOT / "src"),
                "-I", str(ROOT / "src/embed/include"), str(FIXTURE),
                str(ROOT / "build/obj/debug/compiler/src/dep.o"),
                "-Wl,--start-group", str(ROOT / "build/lib/libmonad-compiler.a"),
                str(ROOT / "build/lib/libmonad-embed.a"),
                str(ROOT / "build/lib/libmonad-live.a"), str(ROOT / "build/lib/libmonad.a"),
                "-Wl,--end-group", "-Wl,--wrap=malloc", "-Wl,--wrap=calloc", "-Wl,--wrap=realloc",
                "-pthread", "-lm", "-lreadline", "-lgmp", "-lclang", *llvm,
                *instrumentation, "-o", str(binary),
            ], cwd=ROOT, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.assertEqual(build.returncode, 0, build.stdout)
            # Both core-object and REPL caches must belong to this process's
            # temporary home; parallel contract runs must not invalidate the
            # shared user cache while the prelude loader links an object.
            environment = {
                **os.environ,
                "MONAD_CORE": str(ROOT / "core"),
                "MONAD_REPL_CACHE_DIR": str(Path(temp) / "repl-cache"),
                "XDG_CACHE_HOME": temp,
                "HOME": temp,
            }
            if instrumentation:
                # The existing compiler frontend leaks are tracked separately;
                # this gate checks the host/JIT ABI and invalid accesses.
                environment["ASAN_OPTIONS"] = "detect_leaks=0:halt_on_error=1"
                environment["UBSAN_OPTIONS"] = "halt_on_error=1"
            run = subprocess.run([str(binary)], cwd=ROOT, env=environment,
                                 text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30)
            self.assertEqual(run.returncode, 0, run.stdout)
            self.assertEqual(run.stdout, "closed live native calls: exact scalar ABI, zero heap, generations retained\n", run.stdout)
            if verify_cache_reuse:
                traced_environment = {
                    **environment,
                    "MONAD_JIT_CACHE_TRACE": "1",
                }
                cached = subprocess.run(
                    [str(binary)], cwd=ROOT, env=traced_environment,
                    text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                    timeout=30,
                )
                self.assertEqual(cached.returncode, 0, cached.stdout)
                self.assertIn(
                    "[monad-jit-cache] hit ",
                    cached.stdout,
                )
                self.assertRegex(
                    cached.stdout,
                    r"\[monad-jit-cache\] hit .*source=native-context\.mon",
                )
                self.assertIn(
                    "closed live native calls: exact scalar ABI, zero heap, generations retained",
                    cached.stdout,
                )
            report = os.environ.get("MONAD_LIVE_RAW_BENCHMARK_OUTPUT")
            if report and not instrumentation:
                benchmark = subprocess.run([str(binary), "--benchmark"], cwd=ROOT, env=environment,
                                           text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30)
                self.assertEqual(benchmark.returncode, 0, benchmark.stdout)
                measurements = json.loads(benchmark.stdout)
                self.assertEqual(measurements["checksum"], 500042500000)
                self.assertEqual(len(measurements["native_elapsed_ns"]), measurements["samples"])
                measurements["host_compile_flags"] = "cc -std=c11 -O2 -g -rdynamic; production debug compiler/runtime archives"
                Path(report).write_text(json.dumps(measurements, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    unittest.main()
