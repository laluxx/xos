#include "module_object.h"

#include <llvm-c/Core.h>
#include <llvm-c/Object.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(_WIN32)
#include <elf.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

static bool metadata_name(const char *name) {
    return name && (!strcmp(name, ".monad.mqti") ||
                    !strcmp(name, ".monad.sema") ||
                    !strcmp(name, ".monad.info"));
}

bool monad_object_read_section(const char *module_path,
                               const char *section_name,
                               unsigned char **data, size_t *size) {
    if (!module_path || !metadata_name(section_name) || !data || !size)
        return false;
    *data = NULL;
    *size = 0;
    LLVMMemoryBufferRef buffer = NULL;
    char *error = NULL;
    if (LLVMCreateMemoryBufferWithContentsOfFile(module_path, &buffer,
                                                 &error)) {
        if (error) LLVMDisposeMessage(error);
        return false;
    }
    LLVMBinaryRef binary = LLVMCreateBinary(buffer, NULL, &error);
    if (error) LLVMDisposeMessage(error);
    bool ok = false;
    unsigned char *copy = NULL;
    size_t copied = 0;
    unsigned matches = 0;
    if (binary &&
        (LLVMBinaryGetType(binary) == LLVMBinaryTypeELF64L ||
         LLVMBinaryGetType(binary) == LLVMBinaryTypeELF64B ||
         LLVMBinaryGetType(binary) == LLVMBinaryTypeELF32L ||
         LLVMBinaryGetType(binary) == LLVMBinaryTypeELF32B)) {
        LLVMSectionIteratorRef section = LLVMObjectFileCopySectionIterator(binary);
        if (section) {
            while (!LLVMObjectFileIsSectionIteratorAtEnd(binary, section)) {
                const char *name = LLVMGetSectionName(section);
                if (name && strcmp(name, section_name) == 0) {
                    matches++;
                    uint64_t length = LLVMGetSectionSize(section);
                    const char *contents = LLVMGetSectionContents(section);
                    if (matches != 1 || length == 0 ||
                        length > 64u * 1024u * 1024u || !contents)
                        break;
                    copied = (size_t)length;
                    copy = malloc(copied);
                    if (!copy) break;
                    memcpy(copy, contents, copied);
                }
                LLVMMoveToNextSection(section);
            }
            ok = matches == 1 && copy &&
                LLVMObjectFileIsSectionIteratorAtEnd(binary, section);
            LLVMDisposeSectionIterator(section);
        }
    }
    if (binary) LLVMDisposeBinary(binary);
    LLVMDisposeMemoryBuffer(buffer);
    if (!ok) {
        free(copy);
        return false;
    }
    *data = copy;
    *size = copied;
    return true;
}

#if !defined(_WIN32)
static char *option_with_path(const char *option, const char *path) {
    size_t a = strlen(option), b = strlen(path);
    if (a > SIZE_MAX - b - 1) return NULL;
    char *value = malloc(a + b + 1);
    if (!value) return NULL;
    memcpy(value, option, a);
    memcpy(value + a, path, b + 1);
    return value;
}

static bool read_payload(const char *path, unsigned char **out, size_t *size) {
    *out = NULL;
    *size = 0;
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    struct stat info;
    bool ok = fstat(fileno(file), &info) == 0 && info.st_size > 0 &&
        (uint64_t)info.st_size <= 64u * 1024u * 1024u;
    unsigned char *bytes = ok ? malloc((size_t)info.st_size) : NULL;
    ok = ok && bytes &&
        fread(bytes, 1, (size_t)info.st_size, file) == (size_t)info.st_size;
    fclose(file);
    if (!ok) { free(bytes); return false; }
    *out = bytes;
    *size = (size_t)info.st_size;
    return ok;
}

static bool read_native_object(const char *path, unsigned char **out,
                               size_t *size, mode_t *mode) {
    *out = NULL;
    *size = 0;
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    struct stat info;
    bool ok = fstat(fileno(file), &info) == 0 && info.st_size >=
        (off_t)sizeof(Elf64_Ehdr) &&
        (uint64_t)info.st_size <= 512u * 1024u * 1024u;
    unsigned char *bytes = ok ? malloc((size_t)info.st_size) : NULL;
    ok = ok && bytes &&
        fread(bytes, 1, (size_t)info.st_size, file) == (size_t)info.st_size;
    fclose(file);
    if (!ok) { free(bytes); return false; }
    *out = bytes;
    *size = (size_t)info.st_size;
    *mode = info.st_mode;
    return ok;
}

static bool range_ok(uint64_t offset, uint64_t length, size_t total) {
    return offset <= total && length <= total - offset;
}

static bool size_add(size_t *value, size_t amount) {
    if (amount > SIZE_MAX - *value) return false;
    *value += amount;
    return true;
}

/* The first native writer intentionally accepts only ordinary little-endian
 * ELF64 relocatable objects. Unsupported variants are cache misses, never
 * candidates for a partially rewritten native object. */
static bool native_object_sections(const unsigned char *bytes, size_t size,
                                   bool allow_metadata,
                                   Elf64_Ehdr *header, Elf64_Shdr **out) {
    memcpy(header, bytes, sizeof(*header));
    if (memcmp(header->e_ident, ELFMAG, SELFMAG) ||
        header->e_ident[EI_CLASS] != ELFCLASS64 ||
        header->e_ident[EI_DATA] != ELFDATA2LSB ||
        header->e_ident[EI_VERSION] != EV_CURRENT ||
        header->e_type != ET_REL || header->e_ehsize != sizeof(*header) ||
        header->e_shentsize != sizeof(Elf64_Shdr) ||
        header->e_shnum == 0 || header->e_shnum >= SHN_LORESERVE - 2 ||
        header->e_shstrndx == SHN_XINDEX ||
        header->e_shstrndx >= header->e_shnum ||
        !range_ok(header->e_shoff,
                  (uint64_t)header->e_shnum * sizeof(Elf64_Shdr), size))
        return false;
    Elf64_Shdr *sections = malloc((size_t)header->e_shnum * sizeof(*sections));
    if (!sections) return false;
    memcpy(sections, bytes + header->e_shoff,
           (size_t)header->e_shnum * sizeof(*sections));
    Elf64_Shdr names = sections[header->e_shstrndx];
    if (names.sh_type != SHT_STRTAB || names.sh_size == 0 ||
        names.sh_size > UINT32_MAX - 32 ||
        !range_ok(names.sh_offset, names.sh_size, size) ||
        bytes[names.sh_offset] != '\0') {
        free(sections);
        return false;
    }
    const char *table = (const char *)bytes + names.sh_offset;
    for (size_t i = 0; i < header->e_shnum; i++) {
        if (sections[i].sh_name >= names.sh_size ||
            !memchr(table + sections[i].sh_name, '\0',
                    (size_t)names.sh_size - sections[i].sh_name)) {
            free(sections);
            return false;
        }
        const char *name = table + sections[i].sh_name;
        if (!allow_metadata && !strncmp(name, ".monad.", 7)) {
            free(sections);
            return false;
        }
    }
    *out = sections;
    return true;
}

typedef struct {
    unsigned char magic[8];
    uint32_t version;
    uint32_t flags;
    uint64_t native_digest;
    uint64_t mqti_digest;
    uint64_t sema_digest;
    uint32_t native_section_count;
    uint32_t reserved;
} MonadObjectInfo;

enum { MONAD_OBJECT_INFO_VERSION = 1, MONAD_OBJECT_HAS_SEMA = 1 };

static uint64_t digest_bytes(uint64_t hash, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; i++) {
        hash ^= bytes[i];
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

static uint64_t payload_digest(const void *data, size_t size) {
    return digest_bytes(UINT64_C(1469598103934665603), data, size);
}

static uint64_t native_sections_digest(const unsigned char *bytes, size_t size,
                                       const Elf64_Ehdr *header,
                                       const Elf64_Shdr *sections,
                                       size_t section_count) {
    uint64_t hash = UINT64_C(1469598103934665603);
    if (!bytes || !header || !sections || section_count > header->e_shnum)
        return 0;
    for (size_t i = 0; i < section_count; i++) {
        if (i == header->e_shstrndx) continue;
        const Elf64_Shdr *section = &sections[i];
        hash = digest_bytes(hash, &i, sizeof(i));
        hash = digest_bytes(hash, &section->sh_type, sizeof(section->sh_type));
        hash = digest_bytes(hash, &section->sh_flags, sizeof(section->sh_flags));
        hash = digest_bytes(hash, &section->sh_size, sizeof(section->sh_size));
        hash = digest_bytes(hash, &section->sh_link, sizeof(section->sh_link));
        hash = digest_bytes(hash, &section->sh_info, sizeof(section->sh_info));
        hash = digest_bytes(hash, &section->sh_addralign,
                            sizeof(section->sh_addralign));
        hash = digest_bytes(hash, &section->sh_entsize,
                            sizeof(section->sh_entsize));
        if (section->sh_type != SHT_NOBITS && section->sh_size) {
            if (!range_ok(section->sh_offset, section->sh_size, size)) return 0;
            hash = digest_bytes(hash, bytes + section->sh_offset,
                                (size_t)section->sh_size);
        }
    }
    return hash;
}
#endif

bool monad_object_pack(const char *native_object_path,
                       const char *interface_path,
                       const char *semantic_path,
                       const char *output_path) {
#if defined(_WIN32)
    (void)native_object_path; (void)interface_path;
    (void)semantic_path; (void)output_path;
    return false;
#else
    if (!native_object_path || !interface_path ||
        !output_path || !*output_path)
        return false;
    unsigned char *native = NULL, *mqti = NULL, *sema = NULL;
    size_t native_size = 0, mqti_size = 0, sema_size = 0;
    mode_t native_mode = 0;
    Elf64_Ehdr header;
    Elf64_Shdr *sections = NULL;
    bool good = read_native_object(native_object_path, &native, &native_size,
                                   &native_mode) &&
        read_payload(interface_path, &mqti, &mqti_size) &&
        (!semantic_path || read_payload(semantic_path, &sema, &sema_size)) &&
        native_object_sections(native, native_size, false, &header, &sections);
    if (!good) {
        free(native); free(mqti); free(sema); free(sections);
        return false;
    }
    const Elf64_Shdr old_names = sections[header.e_shstrndx];
    static const char mqti_name[] = ".monad.mqti";
    static const char sema_name[] = ".monad.sema";
    static const char info_name[] = ".monad.info";
    MonadObjectInfo info = {0};
    memcpy(info.magic, "MONADMO", 7);
    info.version = MONAD_OBJECT_INFO_VERSION;
    info.flags = semantic_path ? MONAD_OBJECT_HAS_SEMA : 0;
    info.native_digest = native_sections_digest(
        native, native_size, &header, sections, header.e_shnum);
    info.mqti_digest = payload_digest(mqti, mqti_size);
    info.sema_digest = semantic_path ? payload_digest(sema, sema_size) : 0;
    info.native_section_count = header.e_shnum;
    good = info.native_digest != 0 && info.mqti_digest != 0 &&
        (!semantic_path || info.sema_digest != 0);
    size_t names_size = (size_t)old_names.sh_size +
        sizeof(mqti_name) + (semantic_path ? sizeof(sema_name) : 0) +
        sizeof(info_name);
    size_t new_count = (size_t)header.e_shnum + 2 + (semantic_path != NULL);
    size_t total_size = native_size;
    good = good && size_add(&total_size, mqti_size) &&
        size_add(&total_size, sema_size) &&
        size_add(&total_size, sizeof(info)) &&
        size_add(&total_size, names_size) &&
        size_add(&total_size, 7) &&
        size_add(&total_size,
                 new_count * sizeof(Elf64_Shdr));
    if (!good) {
        free(native); free(mqti); free(sema); free(sections);
        return false;
    }
    size_t mqti_offset = native_size;
    size_t sema_offset = mqti_offset + mqti_size;
    size_t info_offset = sema_offset + sema_size;
    size_t names_offset = info_offset + sizeof(info);
    size_t headers_offset = (names_offset + names_size + 7) & ~(size_t)7;
    Elf64_Shdr *new_sections = good
        ? calloc(new_count, sizeof(*new_sections)) : NULL;
    char *new_names = good ? malloc(names_size) : NULL;
    good = good && new_sections && new_names;
    if (good) {
        memcpy(new_sections, sections,
               (size_t)header.e_shnum * sizeof(*sections));
        memcpy(new_names, native + old_names.sh_offset,
               (size_t)old_names.sh_size);
        memcpy(new_names + old_names.sh_size, mqti_name, sizeof(mqti_name));
        if (semantic_path)
            memcpy(new_names + old_names.sh_size + sizeof(mqti_name),
                   sema_name, sizeof(sema_name));
        size_t info_name_offset = (size_t)old_names.sh_size +
            sizeof(mqti_name) + (semantic_path ? sizeof(sema_name) : 0);
        memcpy(new_names + info_name_offset, info_name, sizeof(info_name));
        new_sections[header.e_shstrndx].sh_offset = names_offset;
        new_sections[header.e_shstrndx].sh_size = names_size;
        new_sections[header.e_shnum] = (Elf64_Shdr){
            .sh_name = (uint32_t)old_names.sh_size,
            .sh_type = SHT_PROGBITS, .sh_flags = SHF_EXCLUDE,
            .sh_offset = mqti_offset, .sh_size = mqti_size, .sh_addralign = 1
        };
        if (semantic_path)
            new_sections[header.e_shnum + 1] = (Elf64_Shdr){
                .sh_name = (uint32_t)(old_names.sh_size + sizeof(mqti_name)),
                .sh_type = SHT_PROGBITS, .sh_flags = SHF_EXCLUDE,
                .sh_offset = sema_offset, .sh_size = sema_size,
                .sh_addralign = 1
            };
        new_sections[header.e_shnum + 1 + (semantic_path != NULL)] =
            (Elf64_Shdr){
                .sh_name = (uint32_t)info_name_offset,
                .sh_type = SHT_PROGBITS, .sh_flags = SHF_EXCLUDE,
                .sh_offset = info_offset, .sh_size = sizeof(info),
                .sh_addralign = 8
            };
        header.e_shoff = headers_offset;
        header.e_shnum = (Elf64_Half)new_count;
        memcpy(native, &header, sizeof(header));
    }
    char *temporary = option_with_path(output_path, ".tmp.XXXXXX");
    good = good && temporary;
    int fd = good ? mkstemp(temporary) : -1;
    good = good && fd >= 0;
    if (good) {
        (void)fchmod(fd, native_mode & 0777);
        FILE *out = fdopen(fd, "wb");
        if (!out) { good = false; close(fd); }
        else {
            static const unsigned char zeros[8] = {0};
            good = fwrite(native, 1, native_size, out) == native_size &&
                fwrite(mqti, 1, mqti_size, out) == mqti_size &&
                (!semantic_path ||
                 fwrite(sema, 1, sema_size, out) == sema_size) &&
                fwrite(&info, 1, sizeof(info), out) == sizeof(info) &&
                fwrite(new_names, 1, names_size, out) == names_size &&
                fwrite(zeros, 1, headers_offset - names_offset - names_size,
                       out) == headers_offset - names_offset - names_size &&
                fwrite(new_sections, sizeof(*new_sections), new_count, out) ==
                    new_count && fflush(out) == 0 && fsync(fd) == 0;
            if (fclose(out) != 0) good = false;
        }
    }
    if (good) good = monad_object_verify(temporary);
    if (good) good = rename(temporary, output_path) == 0;
    if (!good && temporary && fd >= 0) unlink(temporary);
    free(native); free(mqti); free(sema); free(sections);
    free(new_sections); free(new_names); free(temporary);
    return good;
#endif
}

bool monad_object_verify(const char *module_path) {
#if defined(_WIN32)
    (void)module_path;
    return false;
#else
    if (!module_path) return false;
    unsigned char *bytes = NULL;
    size_t size = 0;
    mode_t mode = 0;
    Elf64_Ehdr header;
    Elf64_Shdr *sections = NULL;
    bool good = read_native_object(module_path, &bytes, &size, &mode) &&
        native_object_sections(bytes, size, true, &header, &sections);
    good = good && header.e_shoff <= size &&
        (uint64_t)header.e_shnum * sizeof(Elf64_Shdr) <=
            size - header.e_shoff &&
        header.e_shoff + (uint64_t)header.e_shnum * sizeof(Elf64_Shdr) == size;
    const unsigned char *mqti = NULL, *sema = NULL, *info_bytes = NULL;
    size_t mqti_size = 0, sema_size = 0, info_size = 0;
    unsigned mqti_count = 0, sema_count = 0, info_count = 0;
    if (good) {
        const Elf64_Shdr *names = &sections[header.e_shstrndx];
        const char *table = (const char *)bytes + names->sh_offset;
        for (size_t i = 0; i < header.e_shnum; i++) {
            const char *name = table + sections[i].sh_name;
            const unsigned char *payload = bytes + sections[i].sh_offset;
            if (!range_ok(sections[i].sh_offset, sections[i].sh_size, size)) {
                good = false; break;
            }
            if (!strcmp(name, ".monad.mqti")) {
                mqti_count++; mqti = payload; mqti_size = sections[i].sh_size;
            } else if (!strcmp(name, ".monad.sema")) {
                sema_count++; sema = payload; sema_size = sections[i].sh_size;
            } else if (!strcmp(name, ".monad.info")) {
                info_count++; info_bytes = payload; info_size = sections[i].sh_size;
            }
        }
    }
    MonadObjectInfo info = {0};
    good = good && mqti_count == 1 && sema_count <= 1 && info_count == 1 &&
        mqti && info_bytes && info_size == sizeof(info);
    if (good) memcpy(&info, info_bytes, sizeof(info));
    good = good && !memcmp(info.magic, "MONADMO", 7) &&
        info.magic[7] == 0 && info.version == MONAD_OBJECT_INFO_VERSION &&
        info.reserved == 0 &&
        (info.flags & ~MONAD_OBJECT_HAS_SEMA) == 0 &&
        ((info.flags & MONAD_OBJECT_HAS_SEMA) != 0) == (sema_count == 1) &&
        info.native_section_count > 0 &&
        info.native_section_count < header.e_shnum &&
        info.mqti_digest == payload_digest(mqti, mqti_size) &&
        info.sema_digest == (sema ? payload_digest(sema, sema_size) : 0) &&
        info.native_digest == native_sections_digest(
            bytes, size, &header, sections, info.native_section_count);
    free(bytes);
    free(sections);
    return good;
#endif
}
