#include "../../../tooling/linker/incremental_space.h"
#include "../../../tooling/linker/link_state.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const MldAtom *find_atom(const MldSpace *space, MldAtomId id, const char *name) {
    const MldAtom *atom = mld_space_find_const(space, id, name, NULL);
    assert(atom != NULL);
    return atom;
}

static void test_incremental_space(void) {
    MldSpace space;
    mld_space_init(&space);
    MldPlacement p;

    assert(mld_pad_to_ideal(300) == 400);
    assert(mld_minimum_reusable_capacity() == 85);

    assert(mld_space_place(&space, 1, "A", 11, 300, 16, &p));
    assert(p.result == MLD_PLACE_ALLOCATED && p.new_offset == 0);
    assert(mld_space_place(&space, 2, "B", 22, 300, 16, &p));
    assert(p.new_offset == 400);
    assert(mld_space_place(&space, 3, "C", 33, 300, 16, &p));
    assert(p.new_offset == 800);
    assert(space.extent == 1200);

    /* Small growth stays at the stable address while capacity permits. */
    assert(mld_space_place(&space, 1, "A", 12, 380, 16, &p));
    assert(p.result == MLD_PLACE_RETAINED);
    assert(p.old_offset == 0 && p.new_offset == 0);

    /* Removing B donates its file space to predecessor A. */
    uint64_t old = UINT64_MAX;
    assert(mld_space_remove(&space, 2, "B", &old));
    assert(old == 400);
    assert(mld_atom_capacity(&space, 0) == 800);

    /* Put A back at 300 so it has ideal headroom [0,400). */
    assert(mld_space_place(&space, 1, "A", 13, 300, 16, &p));
    assert(p.result == MLD_PLACE_RETAINED && p.new_offset == 0);

    /* Zig-style high-end allocation preserves A's growth headroom. */
    assert(mld_space_place(&space, 4, "D", 44, 150, 16, &p));
    assert(p.result == MLD_PLACE_ALLOCATED);
    assert(p.reused_gap);
    assert(p.new_offset == 592); /* align_down(800 - ideal(150=200), 16) */
    assert(find_atom(&space, 1, "A")->file_offset == 0);
    assert(find_atom(&space, 3, "C")->file_offset == 800);

    /* Growth past capacity moves the atom but preserves stable identity. */
    assert(mld_space_place(&space, 1, "A", 14, 700, 16, &p));
    assert(p.result == MLD_PLACE_MOVED);
    assert(p.old_offset == 0);
    assert(p.new_offset != 0);
    assert(find_atom(&space, 1, "A")->id == 1);
    assert(strcmp(find_atom(&space, 1, "A")->identity, "A") == 0);
    assert(mld_space_validate(&space));

    mld_space_dispose(&space);
}

static void test_state_round_trip(const char *path) {
    MldLinkState state;
    mld_link_state_init(&state);
    state.generation = 17;
    MldPlacement p;
    assert(mld_space_place(&state.space, 10, "alpha.o", 101, 128, 16, &p));
    assert(mld_space_place(&state.space, 20, "beta.o", 202, 256, 32, &p));
    assert(mld_link_state_save_atomic(path, &state) == MLD_STATE_OK);

    MldLinkState loaded;
    mld_link_state_init(&loaded);
    assert(mld_link_state_load(path, &loaded) == MLD_STATE_OK);
    assert(loaded.generation == 17);
    assert(loaded.space.atom_count == 2);
    assert(loaded.space.extent == state.space.extent);
    const MldAtom *alpha = find_atom(&loaded.space, 10, "alpha.o");
    const MldAtom *beta = find_atom(&loaded.space, 20, "beta.o");
    assert(alpha->fingerprint == 101 && alpha->size == 128 && alpha->alignment == 16);
    assert(beta->fingerprint == 202 && beta->size == 256 && beta->alignment == 32);
    assert(mld_space_validate(&loaded.space));

    mld_link_state_dispose(&loaded);
    mld_link_state_dispose(&state);
    remove(path);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    test_incremental_space();
    test_state_round_trip(argv[1]);
    puts("linker incremental-space contracts: ok");
    return 0;
}
