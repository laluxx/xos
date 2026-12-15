#ifndef MONAD_MODULE_OBJECT_H
#define MONAD_MODULE_OBJECT_H

#include <stdbool.h>
#include <stddef.h>

/* Little-endian ELF64 ET_REL .mo: a directly linkable native
 * object with excluded compiler-only QTT and semantic sections. Paths are
 * caller-owned. semantic_path may be NULL when no complete semantic snapshot
 * exists. A failed pack leaves an existing output unchanged. */
bool monad_object_pack(const char *native_object_path,
                       const char *interface_path,
                       const char *semantic_path,
                       const char *output_path);

/* Validates the container format and its integrity manifest.  This binds the
 * native ELF sections and every compiler metadata payload into one atomic
 * artifact; callers must verify before trusting an embedded interface. */
bool monad_object_verify(const char *module_path);

/* Copies one named metadata section. The caller owns *data. Duplicate or
 * malformed sections are rejected. Only compiler-owned .monad sections are
 * allowed. */
bool monad_object_read_section(const char *module_path,
                               const char *section_name,
                               unsigned char **data, size_t *size);

#endif
