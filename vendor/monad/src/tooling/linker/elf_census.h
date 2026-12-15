#ifndef MONAD_TOOLING_LINKER_ELF_CENSUS_H
#define MONAD_TOOLING_LINKER_ELF_CENSUS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Stage 2 groundwork: a minimal, allocation-light ELF64 little-endian
 * object census. It reads only headers (ELF header, section header table,
 * section name string table) and derives the counts a future fine-grained
 * atom builder needs: how many sections, symbols, and relocation entries
 * an input carries, and how many bytes of executable code it holds.
 *
 * This is deliberately a *census*, not a parser: it validates nothing
 * beyond what it needs to answer safely, and never trusts file contents
 * for arithmetic that could overflow (all counts are computed from
 * section header sizes with entry-size guards).
 */

typedef struct {
    uint16_t section_count;
    uint64_t symbol_count;      /* .symtab entries, 0 if stripped */
    uint64_t relocation_count;  /* .rela.* + .rel.* entries */
    uint64_t text_bytes;        /* SHF_EXECINSTR | SHF_ALLOC section bytes */
    bool little_endian;
    bool is_64bit;
    bool is_relocatable;        /* ET_REL — what the compiler emits */
} MldElfCensus;

/* Returns false with a human-readable reason in err on malformed input. */
bool mld_elf64_census(const char *path, MldElfCensus *out, char *err, size_t err_len);

#ifdef __cplusplus
}
#endif

#endif
