"""Contracts for the portable Monad live-image container and JIT cache."""

from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[3]


class MonadImageContracts(unittest.TestCase):
    def test_atomic_round_trip_and_fail_closed_verification(self):
        cc = shutil.which("clang") or shutil.which("cc")
        if not cc:
            self.skipTest("C compiler unavailable")
        with tempfile.TemporaryDirectory(prefix="monad-mimg-") as td:
            work = Path(td)
            harness = work / "mimg_contract.c"
            harness.write_text(r'''
#include "mimg/cache.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    static const unsigned char identity[] = "target=x86_64-linux;abi=1";
    static const unsigned char bindings[] = {1, 0, 0, 0, 42, 0, 0, 0};
    MonadImageSection sections[] = {
        {MONAD_IMAGE_IDENTITY, 1, MONAD_IMAGE_SECTION_REQUIRED,
         identity, sizeof(identity) - 1},
        {MONAD_IMAGE_BINDINGS, 1, MONAD_IMAGE_SECTION_REQUIRED,
         bindings, sizeof(bindings)},
    };
    MonadImageOptions options;
    monad_image_options_init(&options);
    options.epoch = 7;
    for (unsigned i = 0; i < 16; ++i) options.image_id[i] = (uint8_t)(i + 1);
    MonadImageError error = {0};
    if (argc != 2 || !monad_image_write(argv[1], &options, sections, 2, &error))
        return 1;
    MonadImageInfo info;
    if (!monad_image_verify(argv[1], NULL, &info, &error)) return 2;
    if (info.epoch != 7 || info.section_count != 2 || info.format_major != 1)
        return 3;
    unsigned char *data = NULL; uint64_t size = 0;
    if (!monad_image_read_section(argv[1], MONAD_IMAGE_BINDINGS,
                                  &data, &size, &error)) return 4;
    if (size != sizeof(bindings) || memcmp(data, bindings, sizeof(bindings)))
        return 5;
    free(data);

    unsigned char object[64] = {0x7f, 'E', 'L', 'F'};
    uint8_t fingerprint[32];
    for (unsigned i = 0; i < sizeof(fingerprint); ++i)
        fingerprint[i] = (uint8_t)(i * 3 + 1);
    if (!monad_mimg_write_jit_object(argv[1], fingerprint, object,
                                     sizeof(object), &error))
        return 6;
    data = NULL;
    size_t object_size = 0;
    if (!monad_mimg_read_jit_object(argv[1], fingerprint, &data, &object_size,
                                    &error))
        return 7;
    if (object_size != sizeof(object) ||
        memcmp(data, object, sizeof(object)))
        return 8;
    free(data);
    uint8_t wrong_fingerprint[32] = {0};
    data = NULL;
    object_size = 0;
    if (monad_mimg_read_jit_object(argv[1], wrong_fingerprint, &data,
                                   &object_size, &error))
        return 9;
    if (data || object_size)
        return 10;
    return 0;
}
''')
            binary = work / "mimg-contract"
            subprocess.run(
                [cc, "-std=c11", "-Wall", "-Wextra", "-Werror",
                 str(harness), str(ROOT / "src/mimg/mimg.c"),
                 str(ROOT / "src/mimg/cache.c"),
                 str(ROOT / "src/HIR/src/hir_sha256.c"),
                 "-iquote", str(ROOT / "src"),
                 "-iquote", str(ROOT / "src/HIR/src"),
                 "-o", str(binary)], check=True, capture_output=True, text=True,
            )
            image = work / "session.mimg"
            subprocess.run([str(binary), str(image)], check=True)
            original = image.read_bytes()
            self.assertEqual(original[:8], b"MONADIMG")
            self.assertFalse(list(work.glob("session.mimg.tmp.*")))

            verifier = work / "verify.c"
            verifier.write_text(r'''
#include "mimg/mimg.h"
int main(int argc, char **argv) {
    MonadImageError error = {0};
    return argc == 2 && monad_image_verify(argv[1], 0, 0, &error) ? 0 : 1;
}
''')
            verify_binary = work / "verify"
            subprocess.run(
                [cc, "-std=c11", "-Wall", "-Wextra", "-Werror",
                 str(verifier), str(ROOT / "src/mimg/mimg.c"),
                 str(ROOT / "src/HIR/src/hir_sha256.c"),
                 "-iquote", str(ROOT / "src"),
                 "-iquote", str(ROOT / "src/HIR/src"),
                 "-o", str(verify_binary)], check=True,
                 capture_output=True, text=True,
            )
            mutations = {
                "truncated": original[:-1],
                "trailing": original + b"x",
                "header": original[:20] + bytes([original[20] ^ 1]) + original[21:],
                "payload": original[:-1] + bytes([original[-1] ^ 1]),
            }
            for name, content in mutations.items():
                damaged = work / f"{name}.mimg"
                damaged.write_bytes(content)
                result = subprocess.run([str(verify_binary), str(damaged)])
                self.assertNotEqual(result.returncode, 0, name)


if __name__ == "__main__":
    unittest.main()
