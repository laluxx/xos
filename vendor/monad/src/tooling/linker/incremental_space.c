#include "incremental_space.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

static bool is_power_of_two_u64(uint64_t value) {
    return value != 0 && (value & (value - 1)) == 0;
}

static bool add_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (UINT64_MAX - a < b) return false;
    *out = a + b;
    return true;
}

static bool align_up_u64(uint64_t value, uint64_t alignment, uint64_t *out) {
    if (!is_power_of_two_u64(alignment)) return false;
    uint64_t mask = alignment - 1;
    if (value > UINT64_MAX - mask) return false;
    *out = (value + mask) & ~mask;
    return true;
}

static uint64_t align_down_u64(uint64_t value, uint64_t alignment) {
    return value & ~(alignment - 1);
}

static char *dup_string(const char *text) {
    size_t length = strlen(text);
    char *copy = (char *)malloc(length + 1);
    if (!copy) return NULL;
    memcpy(copy, text, length + 1);
    return copy;
}

void mld_space_init(MldSpace *space) {
    if (!space) return;
    memset(space, 0, sizeof(*space));
}

void mld_space_dispose(MldSpace *space) {
    if (!space) return;
    for (size_t i = 0; i < space->atom_count; ++i)
        free(space->atoms[i].identity);
    free(space->atoms);
    free(space->free_list);
    memset(space, 0, sizeof(*space));
}

uint64_t mld_pad_to_ideal(uint64_t size) {
    uint64_t extra = size / MLD_IDEAL_FACTOR;
    return UINT64_MAX - size < extra ? UINT64_MAX : size + extra;
}

uint64_t mld_minimum_reusable_capacity(void) {
    return mld_pad_to_ideal(MLD_MINIMUM_ATOM_SIZE);
}

static int compare_atom_offset(const void *lhs, const void *rhs) {
    const MldAtom *a = (const MldAtom *)lhs;
    const MldAtom *b = (const MldAtom *)rhs;
    if (a->file_offset < b->file_offset) return -1;
    if (a->file_offset > b->file_offset) return 1;
    if (a->id < b->id) return -1;
    if (a->id > b->id) return 1;
    return strcmp(a->identity ? a->identity : "", b->identity ? b->identity : "");
}

static bool reserve_atoms(MldSpace *space, size_t needed) {
    if (space->atom_capacity >= needed) return true;
    size_t capacity = space->atom_capacity ? space->atom_capacity : 8;
    while (capacity < needed) {
        if (capacity > SIZE_MAX / 2) return false;
        capacity *= 2;
    }
    MldAtom *atoms = (MldAtom *)realloc(space->atoms, capacity * sizeof(*atoms));
    if (!atoms) return false;
    space->atoms = atoms;
    space->atom_capacity = capacity;
    return true;
}

static bool reserve_free_list(MldSpace *space, size_t needed) {
    if (space->free_capacity >= needed) return true;
    size_t capacity = space->free_capacity ? space->free_capacity : 8;
    while (capacity < needed) {
        if (capacity > SIZE_MAX / 2) return false;
        capacity *= 2;
    }
    size_t *items = (size_t *)realloc(space->free_list, capacity * sizeof(*items));
    if (!items) return false;
    space->free_list = items;
    space->free_capacity = capacity;
    return true;
}

uint64_t mld_atom_capacity(const MldSpace *space, size_t atom_index) {
    if (!space || atom_index >= space->atom_count) return 0;
    const MldAtom *atom = &space->atoms[atom_index];
    uint64_t end = atom_index + 1 < space->atom_count
        ? space->atoms[atom_index + 1].file_offset
        : space->extent;
    return end >= atom->file_offset ? end - atom->file_offset : 0;
}

bool mld_space_rebuild_free_list(MldSpace *space) {
    if (!space) return false;
    if (space->atom_count > 1)
        qsort(space->atoms, space->atom_count, sizeof(*space->atoms), compare_atom_offset);

    space->free_count = 0;
    if (space->atom_count < 2) return true;
    if (!reserve_free_list(space, space->atom_count - 1)) return false;

    const uint64_t minimum = mld_minimum_reusable_capacity();
    for (size_t i = 0; i + 1 < space->atom_count; ++i) {
        uint64_t capacity = mld_atom_capacity(space, i);
        uint64_t ideal = mld_pad_to_ideal(space->atoms[i].size);
        if (capacity > ideal && capacity - ideal >= minimum)
            space->free_list[space->free_count++] = i;
    }
    return true;
}

MldAtom *mld_space_find(MldSpace *space, MldAtomId id, const char *identity,
                        size_t *index_out) {
    if (!space || !identity) return NULL;
    for (size_t i = 0; i < space->atom_count; ++i) {
        if (space->atoms[i].id == id && strcmp(space->atoms[i].identity, identity) == 0) {
            if (index_out) *index_out = i;
            return &space->atoms[i];
        }
    }
    return NULL;
}

const MldAtom *mld_space_find_const(const MldSpace *space, MldAtomId id,
                                    const char *identity, size_t *index_out) {
    return mld_space_find((MldSpace *)space, id, identity, index_out);
}

static bool erase_index(MldSpace *space, size_t index, bool free_identity) {
    if (!space || index >= space->atom_count) return false;
    if (free_identity) free(space->atoms[index].identity);
    if (index + 1 < space->atom_count)
        memmove(&space->atoms[index], &space->atoms[index + 1],
                (space->atom_count - index - 1) * sizeof(*space->atoms));
    space->atom_count--;
    if (space->atom_count == 0) {
        space->extent = 0;
    } else {
        const MldAtom *last = &space->atoms[space->atom_count - 1];
        uint64_t minimum_end = 0;
        uint64_t ideal = mld_pad_to_ideal(last->size);
        if (!add_u64(last->file_offset, ideal, &minimum_end)) return false;
        if (space->extent < minimum_end) space->extent = minimum_end;
    }
    return true;
}

static bool append_atom(MldSpace *space, MldAtom atom) {
    if (!reserve_atoms(space, space->atom_count + 1)) return false;
    space->atoms[space->atom_count++] = atom;
    if (space->atom_count > 1)
        qsort(space->atoms, space->atom_count, sizeof(*space->atoms), compare_atom_offset);
    return true;
}

static bool find_gap_placement(MldSpace *space, uint64_t size, uint64_t alignment,
                               uint64_t *offset_out) {
    if (!mld_space_rebuild_free_list(space)) return false;
    const uint64_t ideal_new = mld_pad_to_ideal(size);
    if (ideal_new == UINT64_MAX) return false;

    for (size_t f = 0; f < space->free_count; ++f) {
        size_t owner_index = space->free_list[f];
        if (owner_index + 1 >= space->atom_count) continue;
        const MldAtom *owner = &space->atoms[owner_index];
        const MldAtom *next = &space->atoms[owner_index + 1];

        uint64_t owner_ideal_end = 0;
        if (!add_u64(owner->file_offset, mld_pad_to_ideal(owner->size), &owner_ideal_end))
            continue;
        if (next->file_offset < ideal_new) continue;

        /* Zig-style choice: consume from the high end of the gap so the
         * predecessor retains its ideal growth headroom. */
        uint64_t unaligned = next->file_offset - ideal_new;
        uint64_t candidate = align_down_u64(unaligned, alignment);
        if (candidate < owner_ideal_end) continue;
        *offset_out = candidate;
        return true;
    }
    return false;
}

static bool append_placement(MldSpace *space, uint64_t size, uint64_t alignment,
                             uint64_t *offset_out) {
    uint64_t start = 0;
    if (!align_up_u64(space->extent, alignment, &start)) return false;
    uint64_t end = 0;
    if (!add_u64(start, mld_pad_to_ideal(size), &end)) return false;
    space->extent = end;
    *offset_out = start;
    return true;
}

bool mld_space_place(MldSpace *space, MldAtomId id, const char *identity,
                     uint64_t fingerprint, uint64_t size, uint64_t alignment,
                     MldPlacement *placement) {
    if (!space || !identity || !*identity || !is_power_of_two_u64(alignment))
        return false;

    MldPlacement local = {
        .result = MLD_PLACE_ERROR,
        .reused_gap = false,
        .old_offset = UINT64_MAX,
        .new_offset = UINT64_MAX,
    };

    if (!mld_space_rebuild_free_list(space)) return false;
    size_t existing_index = 0;
    MldAtom *existing = mld_space_find(space, id, identity, &existing_index);
    if (existing) {
        uint64_t old_offset = existing->file_offset;
        uint64_t capacity = mld_atom_capacity(space, existing_index);
        bool alignment_ok = (old_offset & (alignment - 1)) == 0;

        /* The last atom can grow its sentinel extent without moving. */
        if (existing_index + 1 == space->atom_count && alignment_ok && size > capacity) {
            uint64_t end = 0;
            if (!add_u64(old_offset, mld_pad_to_ideal(size), &end)) return false;
            space->extent = end;
            capacity = space->extent - old_offset;
        }

        if (alignment_ok && size <= capacity) {
            existing->size = size;
            existing->alignment = alignment;
            existing->fingerprint = fingerprint;
            existing->seen = true;
            local.result = MLD_PLACE_RETAINED;
            local.old_offset = old_offset;
            local.new_offset = old_offset;
            if (!mld_space_rebuild_free_list(space)) return false;
            if (placement) *placement = local;
            return true;
        }

        /* Keep identity ownership while temporarily removing the atom. */
        MldAtom moved = *existing;
        if (!erase_index(space, existing_index, false)) return false;
        moved.size = size;
        moved.alignment = alignment;
        moved.fingerprint = fingerprint;
        moved.seen = true;

        uint64_t new_offset = 0;
        bool reused = find_gap_placement(space, size, alignment, &new_offset);
        if (!reused && !append_placement(space, size, alignment, &new_offset)) {
            free(moved.identity);
            return false;
        }
        moved.file_offset = new_offset;
        if (!append_atom(space, moved)) {
            free(moved.identity);
            return false;
        }
        if (!mld_space_rebuild_free_list(space)) return false;
        local.result = MLD_PLACE_MOVED;
        local.reused_gap = reused;
        local.old_offset = old_offset;
        local.new_offset = new_offset;
        if (placement) *placement = local;
        return true;
    }

    char *identity_copy = dup_string(identity);
    if (!identity_copy) return false;
    uint64_t offset = 0;
    bool reused = find_gap_placement(space, size, alignment, &offset);
    if (!reused && !append_placement(space, size, alignment, &offset)) {
        free(identity_copy);
        return false;
    }
    MldAtom atom = {
        .id = id,
        .identity = identity_copy,
        .fingerprint = fingerprint,
        .file_offset = offset,
        .size = size,
        .alignment = alignment,
        .seen = true,
    };
    if (!append_atom(space, atom)) {
        free(identity_copy);
        return false;
    }
    if (!mld_space_rebuild_free_list(space)) return false;
    local.result = MLD_PLACE_ALLOCATED;
    local.reused_gap = reused;
    local.new_offset = offset;
    if (placement) *placement = local;
    return true;
}

bool mld_space_remove(MldSpace *space, MldAtomId id, const char *identity,
                      uint64_t *old_offset) {
    if (!space || !identity) return false;
    size_t index = 0;
    MldAtom *atom = mld_space_find(space, id, identity, &index);
    if (!atom) return false;
    if (old_offset) *old_offset = atom->file_offset;

    bool was_last = index + 1 == space->atom_count;
    if (!erase_index(space, index, true)) return false;
    if (was_last && space->atom_count > 0) {
        const MldAtom *last = &space->atoms[space->atom_count - 1];
        uint64_t end = 0;
        if (!add_u64(last->file_offset, mld_pad_to_ideal(last->size), &end)) return false;
        space->extent = end;
    }
    return mld_space_rebuild_free_list(space);
}

bool mld_space_validate(const MldSpace *space) {
    if (!space) return false;
    uint64_t previous_end = 0;
    for (size_t i = 0; i < space->atom_count; ++i) {
        const MldAtom *atom = &space->atoms[i];
        if (!atom->identity || !*atom->identity || !is_power_of_two_u64(atom->alignment))
            return false;
        if ((atom->file_offset & (atom->alignment - 1)) != 0) return false;
        if (i > 0 && atom->file_offset < previous_end) return false;
        uint64_t tight_end = 0;
        if (!add_u64(atom->file_offset, atom->size, &tight_end)) return false;
        previous_end = tight_end;
        if (mld_atom_capacity(space, i) < atom->size) return false;
        for (size_t j = i + 1; j < space->atom_count; ++j) {
            if (atom->id == space->atoms[j].id &&
                strcmp(atom->identity, space->atoms[j].identity) == 0)
                return false;
        }
    }
    if (space->atom_count == 0) return space->extent == 0;
    const MldAtom *last = &space->atoms[space->atom_count - 1];
    uint64_t tight_end = 0;
    return add_u64(last->file_offset, last->size, &tight_end) && space->extent >= tight_end;
}
