/* Cycle 01: native Linux/POSIX reference-model checks.
 *
 * IMPORTANT: exercises the syscall ABI and algorithms mirrored by Monad
 * Core; it is NOT a monadc-generated executable or an end-to-end Monad test.
 * Build on Linux x86-64: cc -std=c11 -Wall -Wextra -Werror -pedantic -O1
 *   -fsanitize=address,undefined cycle01_native_boundary_model.c -lm -o model
 */
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <unistd.h>

#if !defined(__linux__) || !defined(__x86_64__)
#error "This regression model targets Monad's Linux x86-64 syscall backend"
#endif

/* Mirrors PosixStatBuffer's packed 64-bit groups. */
_Static_assert(sizeof(struct stat) == 144, "Unexpected Linux struct stat size");
_Static_assert(offsetof(struct stat, st_dev) == 0, "stat device ABI mismatch");
_Static_assert(offsetof(struct stat, st_ino) == 8, "stat inode ABI mismatch");
_Static_assert(offsetof(struct stat, st_nlink) == 16, "stat nlink ABI mismatch");
_Static_assert(offsetof(struct stat, st_size) == 48, "stat size ABI mismatch");

static int same_open_file(const struct stat *a, const struct stat *b) {
    return a->st_dev == b->st_dev && a->st_ino == b->st_ino;
}

/* Return -2 for same-file, -1 for syscall failure, copied count otherwise. */
static ssize_t guarded_copy(const char *src, const char *dst) {
    int a = open(src, O_RDONLY);
    if (a < 0) return -1;
    int b = open(dst, O_WRONLY | O_CREAT, 0644); /* never O_TRUNC */
    if (b < 0) { close(a); return -1; }
    struct stat sa, sb;
    ssize_t result = -1;
    if (syscall(SYS_fstat, a, &sa) < 0 || syscall(SYS_fstat, b, &sb) < 0)
        goto done;
    if (same_open_file(&sa, &sb)) { result = -2; goto done; }
    if (ftruncate(b, 0) < 0) goto done;
    result = 0;
    for (;;) {
        unsigned char byte;
        ssize_t read_count = read(a, &byte, 1);
        if (read_count == 0) break;
        if (read_count != 1) { result = -1; break; }
        ssize_t write_count = write(b, &byte, 1);
        if (write_count != 1) { result = -1; break; }
        ++result;
    }
done:
    if (close(b) != 0 || close(a) != 0) result = -1;
    return result;
}

static void put_bytes(const char *path, const char *bytes, size_t n) {
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    assert(fd >= 0);
    assert(write(fd, bytes, n) == (ssize_t)n);
    assert(close(fd) == 0);
}

static void verify_bytes(const char *path, const char *bytes, size_t n) {
    int fd = open(path, O_RDONLY);
    assert(fd >= 0);
    char got[128] = {0};
    assert(n <= sizeof(got));
    assert(read(fd, got, sizeof(got)) == (ssize_t)n);
    assert(memcmp(bytes, got, n) == 0);
    assert(close(fd) == 0);
}

static void file_tests(void) {
    char temp[] = "/tmp/monad-cycle01-XXXXXX";
    char *dir = mkdtemp(temp);
    assert(dir != NULL);
    char original[256], hard[256], symbolic[256], other[256];
    assert(snprintf(original, sizeof original, "%s/original", dir) > 0);
    assert(snprintf(hard, sizeof hard, "%s/hard", dir) > 0);
    assert(snprintf(symbolic, sizeof symbolic, "%s/symlink", dir) > 0);
    assert(snprintf(other, sizeof other, "%s/other", dir) > 0);
    const char content[] = {'a','b','\0','z','\n'};
    put_bytes(original, content, sizeof content);
    assert(link(original, hard) == 0);
    assert(symlink(original, symbolic) == 0);
    assert(guarded_copy(original, original) == -2);
    verify_bytes(original, content, sizeof content);
    assert(guarded_copy(original, hard) == -2);
    verify_bytes(original, content, sizeof content);
    assert(guarded_copy(original, symbolic) == -2);
    verify_bytes(original, content, sizeof content);
    put_bytes(other, "old data longer than input", 26);
    assert(guarded_copy(original, other) == (ssize_t)sizeof content);
    verify_bytes(other, content, sizeof content);
    assert(unlink(other) == 0);
    assert(guarded_copy(original, other) == (ssize_t)sizeof content);
    verify_bytes(other, content, sizeof content);
    assert(unlink(other) == 0);
    assert(unlink(symbolic) == 0);
    assert(unlink(hard) == 0);
    assert(unlink(original) == 0);
    assert(rmdir(dir) == 0);
}

static int eq_total(double a, double b) {
    return a == b || (isnan(a) && isnan(b));
}
static int lt_total(double a, double b) {
    if (isnan(a)) return 0;
    if (isnan(b)) return 1;
    return a < b;
}
static int le_total(double a, double b) {
    if (isnan(a)) return isnan(b);
    if (isnan(b)) return 1;
    return a <= b;
}
static int cmp_total(double a, double b) {
    if (lt_total(a,b)) return -1;
    if (lt_total(b,a)) return 1;
    return 0;
}
static void float_tests(void) {
    double x[] = {-INFINITY, -42.5, -0.0, 0.0, 1.0, INFINITY, NAN, nan("17")};
    const size_t n = sizeof x / sizeof x[0];
    for (size_t i = 0; i < n; ++i) {
        assert(eq_total(x[i], x[i]));
        assert(le_total(x[i], x[i]));
        for (size_t j = 0; j < n; ++j) {
            assert(eq_total(x[i], x[j]) == eq_total(x[j], x[i]));
            assert(le_total(x[i], x[j]) || le_total(x[j], x[i]));
            assert(!(lt_total(x[i], x[j]) && lt_total(x[j], x[i])));
            assert((cmp_total(x[i], x[j]) == 0) == eq_total(x[i], x[j]));
            assert((lt_total(x[i], x[j]) != 0) == (cmp_total(x[i], x[j]) < 0));
            assert((le_total(x[i], x[j]) != 0) == (cmp_total(x[i], x[j]) <= 0));
            for (size_t k = 0; k < n; ++k) {
                if (eq_total(x[i], x[j]) && eq_total(x[j], x[k]))
                    assert(eq_total(x[i], x[k]));
                if (le_total(x[i], x[j]) && le_total(x[j], x[k]))
                    assert(le_total(x[i], x[k]));
            }
        }
    }
}

static int valid_device_count(uint32_t count) { return count >= 1 && count <= 8; }
static void capacity_tests(void) {
    assert(!valid_device_count(0));
    assert(valid_device_count(1));
    assert(valid_device_count(8));
    assert(!valid_device_count(9));
    assert(!valid_device_count(UINT32_MAX));
}

int main(void) {
    file_tests();
    float_tests();
    capacity_tests();
    puts("cycle01 native reference model: PASS (not a Monad execution test)");
    return 0;
}
