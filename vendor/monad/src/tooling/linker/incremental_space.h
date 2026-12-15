#ifndef MONAD_TOOLING_LINKER_INCREMENTAL_SPACE_H
#define MONAD_TOOLING_LINKER_INCREMENTAL_SPACE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The first Monad linker substrate deliberately models the part of an
 * incremental linker that is hardest to retrofit later: stable atom identity
 * and stable file-space allocation.
 *
 * Capacity is not stored on an atom.  It is the distance to the next atom,
 * with `extent` acting as a sentinel after the last atom.  This mirrors the
 * useful property of Zig's incremental atom layout: removing an atom naturally
 * donates its space to the predecessor, and inserting at the end of that space
 * preserves as much predecessor growth headroom as possible.
 */

typedef uint64_t MldAtomId;

typedef struct {
    MldAtomId id;
    char *identity;
    uint64_t fingerprint;
    uint64_t file_offset;
    uint64_t size;
    uint64_t alignment;
    bool seen;
} MldAtom;

typedef struct {
    MldAtom *atoms;
    size_t atom_count;
    size_t atom_capacity;

    /* Indexes into atoms[] whose post-ideal surplus can host another atom. */
    size_t *free_list;
    size_t free_count;
    size_t free_capacity;

    uint64_t extent;
} MldSpace;

typedef enum {
    MLD_PLACE_ERROR = -1,
    MLD_PLACE_RETAINED = 0,
    MLD_PLACE_ALLOCATED = 1,
    MLD_PLACE_MOVED = 2,
} MldPlaceResult;

typedef struct {
    MldPlaceResult result;
    bool reused_gap;
    uint64_t old_offset;
    uint64_t new_offset;
} MldPlacement;

#define MLD_IDEAL_FACTOR UINT64_C(3)
#define MLD_MINIMUM_ATOM_SIZE UINT64_C(64)

void mld_space_init(MldSpace *space);
void mld_space_dispose(MldSpace *space);

uint64_t mld_pad_to_ideal(uint64_t size);
uint64_t mld_minimum_reusable_capacity(void);
uint64_t mld_atom_capacity(const MldSpace *space, size_t atom_index);

/* Sort by file offset and rebuild the heuristic free list from first principles. */
bool mld_space_rebuild_free_list(MldSpace *space);

/* Lookup is by exact identity; IDs are accelerators and are collision-checked. */
MldAtom *mld_space_find(MldSpace *space, MldAtomId id, const char *identity,
                        size_t *index_out);
const MldAtom *mld_space_find_const(const MldSpace *space, MldAtomId id,
                                    const char *identity, size_t *index_out);

/*
 * Place or resize an atom. Existing atoms keep their file offset whenever
 * alignment and capacity permit. New/moved atoms first reuse a free-list gap,
 * placing from the gap's high end; otherwise they append at the file extent.
 */
bool mld_space_place(MldSpace *space, MldAtomId id, const char *identity,
                     uint64_t fingerprint, uint64_t size, uint64_t alignment,
                     MldPlacement *placement);

bool mld_space_remove(MldSpace *space, MldAtomId id, const char *identity,
                      uint64_t *old_offset);

bool mld_space_validate(const MldSpace *space);

#ifdef __cplusplus
}
#endif

#endif
