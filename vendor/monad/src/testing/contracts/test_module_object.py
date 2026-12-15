"""A Monad .mo is linkable native code plus compiler-only sections."""

import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[3]


class ModuleObjectContracts(unittest.TestCase):
    def test_native_module_object_round_trip_and_link(self):
        clang = shutil.which("clang")
        llvm_config = shutil.which("llvm-config")
        if not clang or not llvm_config:
            self.skipTest("LLVM object tools are unavailable")
        if not sys.platform.startswith("linux"):
            self.skipTest("ELF module-object writer is not yet portable")

        with tempfile.TemporaryDirectory(prefix="monad-module-object-") as td:
            work = Path(td)
            (work / "provider.c").write_text("int answer(void) { return 42; }\n")
            (work / "consumer.c").write_text(
                "extern int answer(void); int main(void) { return answer() == 42 ? 0 : 1; }\n"
            )
            interface = work / "provider.mqti"
            semantic = work / "provider.msem"
            interface.write_bytes(b"MONAD-QTT-TEST-interface-sentinel")
            semantic.write_bytes(b"MONAD-SEMANTIC-TEST-semantic-sentinel")
            subprocess.run([clang, "-c", str(work / "provider.c"),
                            "-o", str(work / "provider.o")], check=True)

            harness = work / "harness.c"
            harness.write_text(r'''
#include "module_object.h"
#include <stdlib.h>
#include <string.h>
int main(int argc, char **argv) {
    if (argc != 5 || !monad_object_pack(argv[1], argv[2], argv[3], argv[4]))
        return 1;
    if (!monad_object_verify(argv[4])) return 4;
    unsigned char *data = NULL;
    size_t size = 0;
    if (!monad_object_read_section(argv[4], ".monad.mqti", &data, &size) ||
        size != strlen("MONAD-QTT-TEST-interface-sentinel") ||
        memcmp(data, "MONAD-QTT-TEST-interface-sentinel", size)) return 2;
    free(data); data = NULL;
    if (!monad_object_read_section(argv[4], ".monad.sema", &data, &size) ||
        size != strlen("MONAD-SEMANTIC-TEST-semantic-sentinel") ||
        memcmp(data, "MONAD-SEMANTIC-TEST-semantic-sentinel", size)) return 3;
    free(data);
    return 0;
}
''')
            flags = subprocess.check_output(
                [llvm_config, "--cflags", "--ldflags", "--libs", "object",
                 "--system-libs"], text=True,
            ).split()
            subprocess.run(
                [clang, str(harness), str(ROOT / "src" / "module_object.c"),
                 "-iquote", str(ROOT / "src"), *flags, "-o", str(work / "harness")],
                check=True, capture_output=True, text=True,
            )
            module = work / "provider.mo"
            subprocess.run(
                [str(work / "harness"), str(work / "provider.o"),
                 str(interface), str(semantic), str(module)],
                check=True, capture_output=True, text=True,
            )
            subprocess.run([clang, str(work / "consumer.c"), str(module),
                            "-o", str(work / "consumer")], check=True)
            subprocess.run([str(work / "consumer")], check=True)
            executable = (work / "consumer").read_bytes()
            self.assertNotIn(b"semantic-sentinel", executable)
            self.assertNotIn(b"interface-sentinel", executable)

            corrupted = work / "corrupted.mo"
            damaged = bytearray(module.read_bytes())
            marker = damaged.index(b"MONAD-QTT-TEST-interface-sentinel")
            damaged[marker + 5] ^= 1
            corrupted.write_bytes(damaged)
            verifier = work / "verify.c"
            verifier.write_text(r'''
#include "module_object.h"
int main(int argc, char **argv) {
    return argc == 2 && monad_object_verify(argv[1]) ? 0 : 1;
}
''')
            subprocess.run(
                [clang, str(verifier), str(ROOT / "src" / "module_object.c"),
                 "-iquote", str(ROOT / "src"), *flags,
                 "-o", str(work / "verify")],
                check=True, capture_output=True, text=True,
            )
            rejected = subprocess.run([str(work / "verify"), str(corrupted)])
            self.assertNotEqual(rejected.returncode, 0)

            original = module.read_bytes()
            broken_env = {**os.environ, "LLVM_OBJCOPY": str(work / "missing-objcopy")}
            native = subprocess.run(
                [str(work / "harness"), str(work / "provider.o"),
                 str(interface), str(semantic), str(module)],
                env=broken_env, capture_output=True, text=True,
            )
            self.assertEqual(native.returncode, 0, native.stderr)
            self.assertEqual(module.read_bytes(), original)

            malformed_object = work / "malformed.o"
            malformed_object.write_bytes(b"not-an-elf-object")
            failed = subprocess.run(
                [str(work / "harness"), str(malformed_object),
                 str(interface), str(semantic), str(module)],
                capture_output=True, text=True,
            )
            self.assertNotEqual(failed.returncode, 0)
            malformed_header = bytearray((work / "provider.o").read_bytes())
            malformed_header[40:48] = b"\xff" * 8  # ELF64 e_shoff
            malformed_object.write_bytes(malformed_header)
            failed = subprocess.run(
                [str(work / "harness"), str(malformed_object),
                 str(interface), str(semantic), str(module)],
                capture_output=True, text=True,
            )
            self.assertNotEqual(failed.returncode, 0)
            self.assertEqual(module.read_bytes(), original)
            self.assertEqual(list(work.glob("provider.mo.tmp.*")), [])


if __name__ == "__main__":
    unittest.main()
