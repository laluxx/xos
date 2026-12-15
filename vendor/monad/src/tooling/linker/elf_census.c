/* See elf_census.h for the contract.  Bounds-checked, contents-agnostic:
 * the census derives everything from the ELF and section header tables and
 * never reads section payloads, so hostile sizes can only fail closed. */
#include "elf_census.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ELF_EHDR64_SIZE 64
#define ELF_SHDR64_SIZE 64
#define ELF_SYM64_SIZE 24
#define ELF_RELA64_SIZE 24
#define ELF_REL64_SIZE 16

#define SHT_SYMTAB 2
#define SHT_RELA 4
#define SHT_REL 9
#define SHF_ALLOC UINT64_C(0x2)
#define SHF_EXECINSTR UINT64_C(0x4)
#define SHN_XINDEX 0xffff

static void census_err(char *err, size_t err_len, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

static void census_err(char *err, size_t err_len, const char *fmt, ...)
{
    if (err == NULL || err_len == 0) {
        return;
    }
    va_list args;
    va_start(args, fmt);
    vsnprintf(err, err_len, fmt, args);
    va_end(args);
}

static uint16_t read_u16_le(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint64_t read_u64_le(const uint8_t *p)
{
    return (uint64_t)read_u32_le(p) | ((uint64_t)read_u32_le(p + 4) << 32);
}

static bool read_exact(FILE *file, void *buf, size_t len)
{
    return fread(buf, 1, len, file) == len;
}

static bool add_u64(uint64_t a, uint64_t b, uint64_t *out)
{
    if (UINT64_MAX - a < b) {
        return false;
    }
    *out = a + b;
    return true;
}

bool mld_elf64_census(const char *path, MldElfCensus *out, char *err, size_t err_len)
{
    if (err_len > 0 && err != NULL) {
        err[0] = '\0';
    }
    if (path == NULL || out == NULL) {
        census_err(err, err_len, "census: null argument");
        return false;
    }
    memset(out, 0, sizeof(*out));

    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        census_err(err, err_len, "census: cannot open %s", path);
        return false;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        census_err(err, err_len, "census: seek failed");
        fclose(file);
        return false;
    }
    long size_long = ftell(file);
    if (size_long < 0 || fseek(file, 0, SEEK_SET) != 0) {
        census_err(err, err_len, "census: size probe failed");
        fclose(file);
        return false;
    }
    uint64_t file_size = (uint64_t)size_long;

    uint8_t ehdr[ELF_EHDR64_SIZE];
    if (!read_exact(file, ehdr, sizeof(ehdr))) {
        census_err(err, err_len, "census: truncated ELF header");
        fclose(file);
        return false;
    }
    if (ehdr[0] != 0x7f || ehdr[1] != 'E' || ehdr[2] != 'L' || ehdr[3] != 'F') {
        census_err(err, err_len, "census: %s is not ELF", path);
        fclose(file);
        return false;
    }
    out->is_64bit = ehdr[4] == 2;
    out->little_endian = ehdr[5] == 1;
    if (!out->is_64bit || !out->little_endian) {
        census_err(err, err_len, "census: only ELF64 little-endian is modeled");
        fclose(file);
        return false;
    }
    uint16_t e_type = read_u16_le(ehdr + 16);
    out->is_relocatable = e_type == 1; /* ET_REL */

    uint64_t e_shoff = read_u64_le(ehdr + 40);
    uint16_t e_shentsize = read_u16_le(ehdr + 58);
    uint16_t e_shnum = read_u16_le(ehdr + 60);

    if (e_shoff == 0) {
        out->section_count = 0;
        fclose(file);
        return true;
    }
    if (e_shentsize != ELF_SHDR64_SIZE) {
        census_err(err, err_len, "census: unexpected section header size %u",
                   (unsigned)e_shentsize);
        fclose(file);
        return false;
    }
    if (e_shnum == 0) {
        /* Extended section numbering: the real count lives in sh_size of
         * section header 0. */
        uint8_t shdr0[ELF_SHDR64_SIZE];
        uint64_t end = 0;
        if (!add_u64(e_shoff, ELF_SHDR64_SIZE, &end) || end > file_size ||
            fseek(file, (long)e_shoff, SEEK_SET) != 0 ||
            !read_exact(file, shdr0, sizeof(shdr0))) {
            census_err(err, err_len, "census: cannot read extended section count");
            fclose(file);
            return false;
        }
        uint64_t real = read_u64_le(shdr0 + 32);
        if (real == 0 || real > UINT16_MAX + UINT64_C(1) * 1024) {
            census_err(err, err_len, "census: implausible extended section count");
            fclose(file);
            return false;
        }
        e_shnum = (uint16_t)real;
    }

    uint64_t table_end = 0;
    if (!add_u64(e_shoff, (uint64_t)e_shnum * ELF_SHDR64_SIZE, &table_end) ||
        table_end > file_size) {
        census_err(err, err_len, "census: section table past end of file");
        fclose(file);
        return false;
    }
    uint8_t *table = malloc((size_t)e_shnum * ELF_SHDR64_SIZE);
    if (table == NULL) {
        census_err(err, err_len, "census: out of memory");
        fclose(file);
        return false;
    }
    if (fseek(file, (long)e_shoff, SEEK_SET) != 0 ||
        !read_exact(file, table, (size_t)e_shnum * ELF_SHDR64_SIZE)) {
        census_err(err, err_len, "census: truncated section header table");
        free(table);
        fclose(file);
        return false;
    }

    out->section_count = e_shnum;
    for (uint16_t i = 0; i < e_shnum; i++) {
        const uint8_t *sh = table + (size_t)i * ELF_SHDR64_SIZE;
        uint32_t sh_type = read_u32_le(sh + 4);
        uint64_t sh_flags = read_u64_le(sh + 8);
        uint64_t sh_size = read_u64_le(sh + 32);
        uint64_t sh_entsize = read_u64_le(sh + 56);
        uint64_t entry = 0;
        switch (sh_type) {
        case SHT_SYMTAB:
            entry = sh_entsize != 0 ? sh_entsize : ELF_SYM64_SIZE;
            if (entry != 0 && sh_size % entry == 0) {
                out->symbol_count += sh_size / entry;
            }
            break;
        case SHT_RELA:
            entry = sh_entsize != 0 ? sh_entsize : ELF_RELA64_SIZE;
            if (entry != 0 && sh_size % entry == 0) {
                out->relocation_count += sh_size / entry;
            }
            break;
        case SHT_REL:
            entry = sh_entsize != 0 ? sh_entsize : ELF_REL64_SIZE;
            if (entry != 0 && sh_size % entry == 0) {
                out->relocation_count += sh_size / entry;
            }
            break;
        default:
            if ((sh_flags & SHF_ALLOC) != 0 && (sh_flags & SHF_EXECINSTR) != 0) {
                out->text_bytes += sh_size;
            }
            break;
        }
    }
    free(table);
    fclose(file);
    return true;
}
