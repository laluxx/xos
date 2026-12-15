/// jit_wx.c — W^X JIT image construction and symbol resolution
//// Implementation
/* W^X in-memory executable image support: RW->RX allocation, cache
 * maintenance, external symbol resolution, and image lifetimes.
 * Deviation: the LLVM-ORC resolver hook is replaced by dlsym-only. */
/*
 * Native JIT: compiles IR to native code in-process, manages
 * writable-executable code pages, and provides a native call trampoline.
 */
#include "emit_internal.h"
#include "jit_wx.h"
#include "objbuf.h"
#include "machine.h"
/* Process symbol resolution is deliberately local: this subsystem has no
 * external JIT-session authority to consult. */
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#include <sys/mman.h>
#include <unistd.h>
#endif

#if defined(__APPLE__) && defined(__aarch64__)
#include <pthread.h>
#ifndef MAP_JIT
#define MAP_JIT 0x800
#endif
#endif

static size_t __attribute__((unused)) native_jit_align(size_t value, size_t align) {
  return align > 1 ? (value + align - 1) & ~(align - 1) : value;
}

void *native_jit_alloc(size_t size) {
#ifdef _WIN32
  return VirtualAlloc(NULL, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
#else
  int flags = MAP_PRIVATE | MAP_ANONYMOUS;
#if defined(__APPLE__) && defined(__aarch64__)
  flags |= MAP_JIT;
  pthread_jit_write_protect_np(0);
#endif
  void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, flags, -1, 0);
  return p == MAP_FAILED ? NULL : p;
#endif
}

void *native_jit_alloc_data(size_t size) {
#ifdef _WIN32
  return VirtualAlloc(NULL, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
#else
  void *p = mmap(NULL, size, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  return p == MAP_FAILED ? NULL : p;
#endif
}

/*
 * Native C imports must bind to the process ABI before consulting the LLVM
 * symbol table.  Unqualified names such as `div` can also exist as a runtime helper
 * functions in an LLVM module; resolving LLVM first silently selects the
 * wrong calling convention and corrupts aggregate returns.
 */
void *native_jit_resolve_external(const char *name) {
#ifndef _WIN32
  if (name && *name) {
    void *ptr = dlsym(RTLD_DEFAULT, name);
    if (ptr)
      return ptr;
  }
#endif
  return NULL;
}

/* Upstream compile orchestration uses this; kept for the integration.
   */
static bool __attribute__((unused)) native_jit_def_is_data(const char *name) {
  return name && (native_sym_has_prefix(name, NATIVE_SYM_ARRAY_PREFIX) ||
                  native_globaltab_has(name) ||
                  /*
                   * String literals are emitted by the native object
                   * builder into the same trailing data pool as arrays and
                   * globals.  Keep their relocations in that RW mapping;
                   * resolving them against the executable text mapping
                   * loses the literal's actual address (and commonly turns
                   * `"err"` into `"e"`).
                   */
                  native_strtab_get(name, NULL) != NULL);
}

//// W^X sealing and executable publication
bool native_jit_seal(void *memory, size_t size) {
#ifdef _WIN32
  DWORD old_protect = 0;
  return VirtualProtect(memory, size, PAGE_EXECUTE_READ, &old_protect) != 0;
#else
  __builtin___clear_cache((char *)memory, (char *)memory + size);
#if defined(__APPLE__) && defined(__aarch64__)
  pthread_jit_write_protect_np(1);
  return true;
#else
  return mprotect(memory, size, PROT_READ | PROT_EXEC) == 0;
#endif
#endif
}

void native_jit_image_free(native_jit_image_t *image) {
  if (!image)
    return;
  if (image->data_memory && image->data_size) {
#ifdef _WIN32
    VirtualFree(image->data_memory, 0, MEM_RELEASE);
#else
    munmap(image->data_memory, image->data_size);
#endif
  }
  if (!image->memory)
    return;
#ifdef _WIN32
  VirtualFree(image->memory, 0, MEM_RELEASE);
#else
  munmap(image->memory, image->size);
#endif
}

void *native_jit_symbol(
    unsigned char *base, const x64_obj_symbol_def_t *defs,
    size_t def_count, const char *name) {
  int index = x64_obj_def_index(defs, def_count, name);
  if (index >= 0) {
    return base + defs[index].off;
  }
  /*
   * Re-export alias resolution: a caller may reference a re-exported
   * function under its alias (std.core.set) while the definition is
   * registered under its canonical module name (std.core.set_mod.set).
   * When exactly one definition matches either exactly or with one
   * trailing `_mod` module segment dropped, link it.
   */
  if (name && native_sym_has_prefix(name, NATIVE_SYM_FN_PREFIX)) {
    const char *fully = name + NATIVE_SYM_PREFIX_LEN(NATIVE_SYM_FN_PREFIX);
    int match = -1;
    size_t matches = 0;
    for (size_t z = 0; z < def_count; ++z) {
      const char *cand = defs[z].name;
      if (!native_sym_has_prefix(cand, NATIVE_SYM_FN_PREFIX))
        continue;
      cand += NATIVE_SYM_PREFIX_LEN(NATIVE_SYM_FN_PREFIX);
      if (strcmp(cand, fully) == 0) {
        match = (int)z;
        matches++;
        continue;
      }
      const char *last_dot = strrchr(cand, '.');
      if (!last_dot || last_dot == cand)
        continue;
      const char *seg_start = last_dot;
      while (seg_start > cand && seg_start[-1] != '.')
        --seg_start;
      size_t seg_len = (size_t)(last_dot - seg_start);
      if (seg_len >= 4 &&
          strncmp(seg_start + seg_len - 4, "_mod", 4) == 0) {
        size_t prefix_len = (size_t)(seg_start - cand);
        if (prefix_len >= 1 && prefix_len < 256) {
          char munged[256];
          size_t k = 0;
          if (prefix_len > 1) {
            memcpy(munged, cand, prefix_len - 1);
            k = prefix_len - 1;
          }
          munged[k] = '\0';
          if (strcmp(munged, fully) == 0) {
            match = (int)z;
            matches++;
          }
        }
      }
    }
    if (matches == 1 && match >= 0)
      return base + defs[match].off;
  }
  return native_jit_resolve_external(name);
}

