#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700
#endif

#include "link_state.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <io.h>
#include <process.h>
#define MLD_FSYNC _commit
#define MLD_GETPID _getpid
#else
#include <unistd.h>
#define MLD_FSYNC fsync
#define MLD_GETPID getpid
#endif

static const unsigned char k_magic[8] = {'M','L','D','S','T','A','T','E'};

static uint64_t fnv1a64(const unsigned char *data, size_t length) {
    uint64_t hash = UINT64_C(1469598103934665603);
    for (size_t i = 0; i < length; ++i) {
        hash ^= data[i];
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

static void put_u32_le(unsigned char out[4], uint32_t value) {
    out[0] = (unsigned char)(value);
    out[1] = (unsigned char)(value >> 8);
    out[2] = (unsigned char)(value >> 16);
    out[3] = (unsigned char)(value >> 24);
}

static void put_u64_le(unsigned char out[8], uint64_t value) {
    for (unsigned i = 0; i < 8; ++i) out[i] = (unsigned char)(value >> (i * 8));
}

static uint32_t get_u32_le(const unsigned char in[4]) {
    return (uint32_t)in[0] | ((uint32_t)in[1] << 8) |
           ((uint32_t)in[2] << 16) | ((uint32_t)in[3] << 24);
}

static uint64_t get_u64_le(const unsigned char in[8]) {
    uint64_t value = 0;
    for (unsigned i = 0; i < 8; ++i) value |= (uint64_t)in[i] << (i * 8);
    return value;
}

typedef struct {
    unsigned char *data;
    size_t length;
    size_t capacity;
} ByteBuffer;

static bool buffer_reserve(ByteBuffer *buffer, size_t extra) {
    if (extra > SIZE_MAX - buffer->length) return false;
    size_t needed = buffer->length + extra;
    if (needed <= buffer->capacity) return true;
    size_t capacity = buffer->capacity ? buffer->capacity : 256;
    while (capacity < needed) {
        if (capacity > SIZE_MAX / 2) return false;
        capacity *= 2;
    }
    unsigned char *data = (unsigned char *)realloc(buffer->data, capacity);
    if (!data) return false;
    buffer->data = data;
    buffer->capacity = capacity;
    return true;
}

static bool buffer_write(ByteBuffer *buffer, const void *data, size_t length) {
    if (!buffer_reserve(buffer, length)) return false;
    memcpy(buffer->data + buffer->length, data, length);
    buffer->length += length;
    return true;
}

static bool buffer_u32(ByteBuffer *buffer, uint32_t value) {
    unsigned char bytes[4];
    put_u32_le(bytes, value);
    return buffer_write(buffer, bytes, sizeof(bytes));
}

static bool buffer_u64(ByteBuffer *buffer, uint64_t value) {
    unsigned char bytes[8];
    put_u64_le(bytes, value);
    return buffer_write(buffer, bytes, sizeof(bytes));
}

void mld_link_state_init(MldLinkState *state) {
    if (!state) return;
    memset(state, 0, sizeof(*state));
    mld_space_init(&state->space);
}

void mld_link_state_dispose(MldLinkState *state) {
    if (!state) return;
    mld_space_dispose(&state->space);
    memset(state, 0, sizeof(*state));
}

const char *mld_state_status_name(MldStateStatus status) {
    switch (status) {
        case MLD_STATE_OK: return "ok";
        case MLD_STATE_NOT_FOUND: return "not-found";
        case MLD_STATE_IO_ERROR: return "io-error";
        case MLD_STATE_CORRUPT: return "corrupt";
        case MLD_STATE_UNSUPPORTED: return "unsupported";
        case MLD_STATE_OOM: return "out-of-memory";
    }
    return "unknown";
}

static bool read_file(const char *path, unsigned char **data_out, size_t *length_out,
                      MldStateStatus *status_out) {
    FILE *file = fopen(path, "rb");
    if (!file) {
        *status_out = errno == ENOENT ? MLD_STATE_NOT_FOUND : MLD_STATE_IO_ERROR;
        return false;
    }
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); *status_out = MLD_STATE_IO_ERROR; return false; }
    long end = ftell(file);
    if (end < 0 || fseek(file, 0, SEEK_SET) != 0) { fclose(file); *status_out = MLD_STATE_IO_ERROR; return false; }
    size_t length = (size_t)end;
    unsigned char *data = (unsigned char *)malloc(length ? length : 1);
    if (!data) { fclose(file); *status_out = MLD_STATE_OOM; return false; }
    if (length && fread(data, 1, length, file) != length) {
        free(data); fclose(file); *status_out = MLD_STATE_IO_ERROR; return false;
    }
    if (fclose(file) != 0) { free(data); *status_out = MLD_STATE_IO_ERROR; return false; }
    *data_out = data;
    *length_out = length;
    *status_out = MLD_STATE_OK;
    return true;
}

static bool take_bytes(const unsigned char *data, size_t length, size_t *cursor,
                       size_t count, const unsigned char **out) {
    if (*cursor > length || count > length - *cursor) return false;
    *out = data + *cursor;
    *cursor += count;
    return true;
}

MldStateStatus mld_link_state_load(const char *path, MldLinkState *state) {
    if (!path || !state) return MLD_STATE_CORRUPT;
    unsigned char *data = NULL;
    size_t length = 0;
    MldStateStatus status = MLD_STATE_OK;
    if (!read_file(path, &data, &length, &status)) return status;

    /* magic + version + generation + extent + count + checksum */
    const size_t fixed = 8 + 4 + 8 + 8 + 8 + 8;
    if (length < fixed) { free(data); return MLD_STATE_CORRUPT; }
    if (memcmp(data, k_magic, sizeof(k_magic)) != 0) { free(data); return MLD_STATE_CORRUPT; }

    uint64_t expected_checksum = get_u64_le(data + length - 8);
    uint64_t actual_checksum = fnv1a64(data, length - 8);
    if (actual_checksum != expected_checksum) { free(data); return MLD_STATE_CORRUPT; }

    size_t cursor = 8;
    const unsigned char *bytes = NULL;
    if (!take_bytes(data, length - 8, &cursor, 4, &bytes)) { free(data); return MLD_STATE_CORRUPT; }
    uint32_t version = get_u32_le(bytes);
    if (version != MLD_STATE_VERSION) { free(data); return MLD_STATE_UNSUPPORTED; }
    if (!take_bytes(data, length - 8, &cursor, 8, &bytes)) { free(data); return MLD_STATE_CORRUPT; }
    uint64_t generation = get_u64_le(bytes);
    if (!take_bytes(data, length - 8, &cursor, 8, &bytes)) { free(data); return MLD_STATE_CORRUPT; }
    uint64_t extent = get_u64_le(bytes);
    if (!take_bytes(data, length - 8, &cursor, 8, &bytes)) { free(data); return MLD_STATE_CORRUPT; }
    uint64_t atom_count_u64 = get_u64_le(bytes);
    if (atom_count_u64 > SIZE_MAX / sizeof(MldAtom)) { free(data); return MLD_STATE_CORRUPT; }
    size_t atom_count = (size_t)atom_count_u64;

    MldLinkState loaded;
    mld_link_state_init(&loaded);
    loaded.generation = generation;
    loaded.space.extent = extent;
    if (atom_count) {
        loaded.space.atoms = (MldAtom *)calloc(atom_count, sizeof(MldAtom));
        if (!loaded.space.atoms) { free(data); return MLD_STATE_OOM; }
        loaded.space.atom_capacity = atom_count;
    }

    for (size_t i = 0; i < atom_count; ++i) {
        MldAtom *atom = &loaded.space.atoms[i];
        if (!take_bytes(data, length - 8, &cursor, 8, &bytes)) goto corrupt;
        atom->id = get_u64_le(bytes);
        if (!take_bytes(data, length - 8, &cursor, 8, &bytes)) goto corrupt;
        atom->fingerprint = get_u64_le(bytes);
        if (!take_bytes(data, length - 8, &cursor, 8, &bytes)) goto corrupt;
        atom->file_offset = get_u64_le(bytes);
        if (!take_bytes(data, length - 8, &cursor, 8, &bytes)) goto corrupt;
        atom->size = get_u64_le(bytes);
        if (!take_bytes(data, length - 8, &cursor, 8, &bytes)) goto corrupt;
        atom->alignment = get_u64_le(bytes);
        if (!take_bytes(data, length - 8, &cursor, 4, &bytes)) goto corrupt;
        uint32_t identity_length = get_u32_le(bytes);
        if (identity_length == 0 || identity_length > (1u << 20)) goto corrupt;
        if (!take_bytes(data, length - 8, &cursor, identity_length, &bytes)) goto corrupt;
        atom->identity = (char *)malloc((size_t)identity_length + 1);
        if (!atom->identity) { status = MLD_STATE_OOM; goto fail; }
        memcpy(atom->identity, bytes, identity_length);
        atom->identity[identity_length] = '\0';
        atom->seen = false;
        loaded.space.atom_count++;
    }
    if (cursor != length - 8 || !mld_space_validate(&loaded.space) ||
        !mld_space_rebuild_free_list(&loaded.space))
        goto corrupt;

    mld_link_state_dispose(state);
    *state = loaded;
    free(data);
    return MLD_STATE_OK;

corrupt:
    status = MLD_STATE_CORRUPT;
fail:
    mld_link_state_dispose(&loaded);
    free(data);
    return status;
}

MldStateStatus mld_link_state_save_atomic(const char *path,
                                          const MldLinkState *state) {
    if (!path || !state || !mld_space_validate(&state->space))
        return MLD_STATE_CORRUPT;

    ByteBuffer buffer = {0};
    bool ok = buffer_write(&buffer, k_magic, sizeof(k_magic)) &&
              buffer_u32(&buffer, MLD_STATE_VERSION) &&
              buffer_u64(&buffer, state->generation) &&
              buffer_u64(&buffer, state->space.extent) &&
              buffer_u64(&buffer, (uint64_t)state->space.atom_count);
    for (size_t i = 0; ok && i < state->space.atom_count; ++i) {
        const MldAtom *atom = &state->space.atoms[i];
        size_t identity_length = strlen(atom->identity);
        if (identity_length == 0 || identity_length > UINT32_MAX) { ok = false; break; }
        ok = buffer_u64(&buffer, atom->id) &&
             buffer_u64(&buffer, atom->fingerprint) &&
             buffer_u64(&buffer, atom->file_offset) &&
             buffer_u64(&buffer, atom->size) &&
             buffer_u64(&buffer, atom->alignment) &&
             buffer_u32(&buffer, (uint32_t)identity_length) &&
             buffer_write(&buffer, atom->identity, identity_length);
    }
    if (!ok) { free(buffer.data); return MLD_STATE_OOM; }
    uint64_t checksum = fnv1a64(buffer.data, buffer.length);
    if (!buffer_u64(&buffer, checksum)) { free(buffer.data); return MLD_STATE_OOM; }

    size_t path_length = strlen(path);
    char *temporary = (char *)malloc(path_length + 64);
    if (!temporary) { free(buffer.data); return MLD_STATE_OOM; }
    snprintf(temporary, path_length + 64, "%s.tmp.%lu", path, (unsigned long)MLD_GETPID());

    FILE *file = fopen(temporary, "wb");
    if (!file) { free(temporary); free(buffer.data); return MLD_STATE_IO_ERROR; }
    bool write_ok = fwrite(buffer.data, 1, buffer.length, file) == buffer.length;
    if (write_ok && fflush(file) != 0) write_ok = false;
    if (write_ok && MLD_FSYNC(fileno(file)) != 0) write_ok = false;
    if (fclose(file) != 0) write_ok = false;
    free(buffer.data);
    if (!write_ok) {
        remove(temporary);
        free(temporary);
        return MLD_STATE_IO_ERROR;
    }
    if (rename(temporary, path) != 0) {
        remove(temporary);
        free(temporary);
        return MLD_STATE_IO_ERROR;
    }
    free(temporary);
    return MLD_STATE_OK;
}
