/*
 * State-of-the-art linker test driver.
 *
 * Modes:
 *   model <seed> <ops> <state-file>   randomized place/remove/resize
 *                                     sequence validated after every op,
 *                                     persisted and reloaded at the end
 *   save <state-file> <atoms>         write one valid state for fuzzing
 *   load <state-file>                 load and print "status=<name>"
 *   elf-census <file>                 print "sections=N symbols=N rel=N text=N"
 *   fingerprint <file>                print content hash and byte size
 *
 * The Python contract drives every mode under ASan/UBSan.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "elf_census.h"
#include "incremental_space.h"
#include "link_state.h"
#include "monad_linker.h"

/* xoshiro**-style deterministic PRNG (fixed constants, no libc rand). */
static uint64_t rng_state = 0;

static uint64_t rng_next(void) {
  rng_state += UINT64_C(0x9E3779B97F4A7C15);
  uint64_t z = rng_state;
  z = (z ^ (z >> 30)) * UINT64_C(0xBF58476D1CE4E5B9);
  z = (z ^ (z >> 27)) * UINT64_C(0x94D049BB133111EB);
  return z ^ (z >> 31);
}

static uint64_t rng_below(uint64_t bound) { return rng_next() % bound; }

static uint64_t fingerprint_of(const char *text) {
  uint64_t h = UINT64_C(0xCBF29CE484222325);
  for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
    h ^= *p;
    h *= UINT64_C(0x100000001B3);
  }
  return h;
}

static int run_model(uint64_t seed, uint64_t ops, const char *state_path) {
  rng_state = seed;
  MldLinkState state;
  mld_link_state_init(&state);
  state.generation = 7;
  MldSpace *space = &state.space;

  uint64_t live = 0;
  char identity[64];
  for (uint64_t i = 0; i < ops; i++) {
    uint64_t pick = rng_below(100);
    if (live == 0 || pick < 55) {
      /* Place a new atom (or grow an existing one half the time). */
      uint64_t id = rng_below(4096);
      snprintf(identity, sizeof(identity), "atom-%llu", (unsigned long long)id);
      uint64_t size = MLD_MINIMUM_ATOM_SIZE + rng_below(2048);
      uint64_t alignment = (uint64_t[]){1, 16, 64, 256}[rng_below(4)];
      uint64_t fingerprint = rng_next();
      size_t index = 0;
      MldAtom *existing = mld_space_find(space, id, identity, &index);
      MldPlacement placement;
      if (!mld_space_place(space, id, identity, fingerprint, size, alignment,
                           &placement)) {
        fprintf(stderr, "model: place failed at op %llu\n",
                (unsigned long long)i);
        return 1;
      }
      if (existing != NULL && placement.result == MLD_PLACE_RETAINED &&
          placement.new_offset != placement.old_offset) {
        fprintf(stderr, "model: RETAINED atom moved at op %llu\n",
                (unsigned long long)i);
        return 1;
      }
      if (existing == NULL) {
        live++;
      }
    } else if (pick < 75) {
      /* Remove a random live atom by index. */
      uint64_t victim = rng_below(space->atom_count);
      MldAtomId id = space->atoms[victim].id;
      snprintf(identity, sizeof(identity), "atom-%llu", (unsigned long long)id);
      if (mld_space_remove(space, id, identity, NULL)) {
        live--;
      }
    } else {
      /* Re-place (resize) an existing atom. */
      uint64_t victim = rng_below(space->atom_count);
      MldAtomId id = space->atoms[victim].id;
      snprintf(identity, sizeof(identity), "atom-%llu", (unsigned long long)id);
      uint64_t size = MLD_MINIMUM_ATOM_SIZE + rng_below(4096);
      MldPlacement placement;
      if (!mld_space_place(space, id, identity, rng_next(), size,
                           space->atoms[victim].alignment, &placement)) {
        fprintf(stderr, "model: resize failed at op %llu\n",
                (unsigned long long)i);
        return 1;
      }
    }
    if (!mld_space_validate(space)) {
      fprintf(stderr, "model: validate failed at op %llu\n",
              (unsigned long long)i);
      return 1;
    }
  }

  MldStateStatus saved = mld_link_state_save_atomic(state_path, &state);
  if (saved != MLD_STATE_OK) {
    fprintf(stderr, "model: save failed: %s\n", mld_state_status_name(saved));
    return 1;
  }
  uint64_t saved_extent = state.space.extent;
  size_t saved_count = state.space.atom_count;
  mld_link_state_dispose(&state);

  MldLinkState reloaded;
  mld_link_state_init(&reloaded);
  MldStateStatus status = mld_link_state_load(state_path, &reloaded);
  if (status != MLD_STATE_OK) {
    fprintf(stderr, "model: reload failed: %s\n",
            mld_state_status_name(status));
    return 1;
  }
  if (reloaded.space.atom_count != saved_count ||
      reloaded.space.extent != saved_extent || reloaded.generation != 7) {
    fprintf(stderr, "model: reload mismatch\n");
    return 1;
  }
  if (!mld_space_validate(&reloaded.space)) {
    fprintf(stderr, "model: reloaded space invalid\n");
    return 1;
  }
  mld_link_state_dispose(&reloaded);
  printf("model: ok\n");
  return 0;
}

static int run_save(const char *state_path, uint64_t atoms) {
  MldLinkState state;
  mld_link_state_init(&state);
  state.generation = 1;
  for (uint64_t i = 0; i < atoms; i++) {
    char identity[64];
    snprintf(identity, sizeof(identity), "input-%llu.o", (unsigned long long)i);
    MldPlacement placement;
    if (!mld_space_place(&state.space, i + 1, identity,
                         fingerprint_of(identity), 256 + i * 64, 16,
                         &placement)) {
      fprintf(stderr, "save: place failed\n");
      return 1;
    }
  }
  MldStateStatus saved = mld_link_state_save_atomic(state_path, &state);
  if (saved != MLD_STATE_OK) {
    fprintf(stderr, "save: failed: %s\n", mld_state_status_name(saved));
    return 1;
  }
  mld_link_state_dispose(&state);
  printf("save: ok\n");
  return 0;
}

static int run_load(const char *state_path) {
  MldLinkState state;
  mld_link_state_init(&state);
  MldStateStatus status = mld_link_state_load(state_path, &state);
  printf("status=%s\n", mld_state_status_name(status));
  mld_link_state_dispose(&state);
  return 0;
}

static int run_elf_census(const char *path) {
  char err[256];
  MldElfCensus census;
  if (!mld_elf64_census(path, &census, err, sizeof(err))) {
    fprintf(stderr, "elf-census: %s\n", err);
    return 1;
  }
  printf("sections=%u symbols=%llu relocs=%llu text=%llu\n",
         (unsigned)census.section_count,
         (unsigned long long)census.symbol_count,
         (unsigned long long)census.relocation_count,
         (unsigned long long)census.text_bytes);
  return 0;
}

static int run_fingerprint(const char *path) {
  uint64_t size = 0;
  uint64_t fingerprint = mld_file_fingerprint(path, &size);
  if (!fingerprint) {
    fprintf(stderr, "fingerprint: failed to read %s\n", path);
    return 1;
  }
  printf("fingerprint=%llu size=%llu\n", (unsigned long long)fingerprint,
         (unsigned long long)size);
  return 0;
}

int main(int argc, char **argv) {
  if (argc >= 5 && strcmp(argv[1], "model") == 0) {
    return run_model(strtoull(argv[2], NULL, 10), strtoull(argv[3], NULL, 10),
                     argv[4]);
  }
  if (argc >= 4 && strcmp(argv[1], "save") == 0) {
    return run_save(argv[2], strtoull(argv[3], NULL, 10));
  }
  if (argc >= 3 && strcmp(argv[1], "load") == 0) {
    return run_load(argv[2]);
  }
  if (argc >= 3 && strcmp(argv[1], "elf-census") == 0) {
    return run_elf_census(argv[2]);
  }
  if (argc >= 3 && strcmp(argv[1], "fingerprint") == 0) {
    return run_fingerprint(argv[2]);
  }
  fprintf(stderr,
          "usage: %s model SEED OPS STATE | save STATE ATOMS | load STATE "
          "| elf-census FILE | fingerprint FILE\n",
          argv[0]);
  return 2;
}
