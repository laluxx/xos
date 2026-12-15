#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700
#endif

#include "monad_linker.h"
#include "../fast_hash64.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#if defined(_WIN32)
#include <direct.h>
#include <stdlib.h>
#define MLD_PATH_MAX 4096
#else
#include <limits.h>
#include <unistd.h>
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
#define MLD_PATH_MAX PATH_MAX
#endif

typedef struct {
  char *identity;
  uint64_t id;
  uint64_t fingerprint;
  uint64_t size;
  uint64_t alignment;
} PreparedInput;

static char *dup_string(const char *text) {
  size_t length = strlen(text);
  char *copy = (char *)malloc(length + 1);
  if (!copy)
    return NULL;
  memcpy(copy, text, length + 1);
  return copy;
}

static bool trace_enabled(void) {
  const char *value = getenv("MONAD_LINK_TRACE");
  return value && *value && strcmp(value, "0") != 0 &&
         strcmp(value, "false") != 0;
}

MldAtomId mld_identity_hash(const char *identity) {
  uint64_t hash = UINT64_C(1469598103934665603);
  if (!identity)
    return hash;
  for (const unsigned char *p = (const unsigned char *)identity; *p; ++p) {
    hash ^= *p;
    hash *= UINT64_C(1099511628211);
  }
  return hash ? hash : 1;
}

uint64_t mld_file_fingerprint(const char *path, uint64_t *size_out) {
  if (size_out)
    *size_out = 0;
  FILE *file = fopen(path, "rb");
  if (!file)
    return 0;
  FastHash64 hash;
  fast_hash64_init(&hash);
  uint64_t size = 0;
  unsigned char buffer[64 * 1024];
  while (true) {
    size_t count = fread(buffer, 1, sizeof(buffer), file);
    if (count == 0)
      break;
    size += (uint64_t)count;
    fast_hash64_update(&hash, buffer, count);
  }
  bool valid = !ferror(file);
  fclose(file);
  if (!valid)
    return 0;
  if (size_out)
    *size_out = size;
  uint64_t fingerprint = fast_hash64_digest(&hash);
  return fingerprint ? fingerprint : 1;
}

static char *canonical_identity(const char *path) {
  if (!path || !*path)
    return NULL;
  char resolved[MLD_PATH_MAX];
#if defined(_WIN32)
  if (_fullpath(resolved, path, sizeof(resolved)))
    return dup_string(resolved);
#else
  if (realpath(path, resolved))
    return dup_string(resolved);
#endif
  /* A missing path will later fail fingerprinting. Keeping the lexical path
   * here gives diagnostics/state recovery deterministic identity semantics. */
  return dup_string(path);
}

static int compare_input(const void *lhs, const void *rhs) {
  const PreparedInput *a = (const PreparedInput *)lhs;
  const PreparedInput *b = (const PreparedInput *)rhs;
  return strcmp(a->identity, b->identity);
}

static bool state_path_for_output(const char *output_path, char **out) {
  size_t length = strlen(output_path);
  static const char suffix[] = ".mldstate";
  if (length > SIZE_MAX - sizeof(suffix))
    return false;
  char *path = (char *)malloc(length + sizeof(suffix));
  if (!path)
    return false;
  memcpy(path, output_path, length);
  memcpy(path + length, suffix, sizeof(suffix));
  *out = path;
  return true;
}

void mld_link_plan_init(MldLinkPlan *plan) {
  if (!plan)
    return;
  memset(plan, 0, sizeof(*plan));
  mld_link_state_init(&plan->state);
}

void mld_link_plan_dispose(MldLinkPlan *plan) {
  if (!plan)
    return;
  free(plan->output_path);
  free(plan->state_path);
  mld_link_state_dispose(&plan->state);
  memset(plan, 0, sizeof(*plan));
}

static bool identity_in_inputs(const PreparedInput *inputs, size_t count,
                               MldAtomId id, const char *identity) {
  for (size_t i = 0; i < count; ++i)
    if (inputs[i].id == id && strcmp(inputs[i].identity, identity) == 0)
      return true;
  return false;
}

bool mld_link_plan_prepare(MldLinkPlan *plan, const char *output_path,
                           const MldInputSpec *inputs, size_t input_count) {
  if (!plan || !output_path || !*output_path || (input_count && !inputs))
    return false;

  mld_link_plan_dispose(plan);
  mld_link_plan_init(plan);
  plan->output_path = dup_string(output_path);
  if (!plan->output_path ||
      !state_path_for_output(output_path, &plan->state_path))
    goto fail;

  MldStateStatus load_status =
      mld_link_state_load(plan->state_path, &plan->state);
  if (load_status == MLD_STATE_OK) {
    plan->stats.previous_state_loaded = true;
  } else if (load_status == MLD_STATE_NOT_FOUND) {
    /* Fresh state is expected. */
  } else {
    /* Persistent linker state is a cache. Corruption/version mismatch must
     * never make a correct compilation fail; reject and rebuild it. */
    plan->stats.previous_state_rejected = true;
    mld_link_state_dispose(&plan->state);
    mld_link_state_init(&plan->state);
  }

  PreparedInput *prepared =
      input_count ? (PreparedInput *)calloc(input_count, sizeof(*prepared))
                  : NULL;
  if (input_count && !prepared)
    goto fail;

  for (size_t i = 0; i < input_count; ++i) {
    prepared[i].identity = canonical_identity(inputs[i].path);
    if (!prepared[i].identity)
      goto prepared_fail;
    prepared[i].id = mld_identity_hash(prepared[i].identity);
    prepared[i].alignment = inputs[i].alignment ? inputs[i].alignment : 16;
    prepared[i].fingerprint =
        mld_file_fingerprint(inputs[i].path, &prepared[i].size);
    if (prepared[i].fingerprint == 0)
      goto prepared_fail;
  }
  if (input_count > 1)
    qsort(prepared, input_count, sizeof(*prepared), compare_input);

  /* Exact duplicate paths are not meaningful linker inputs. Canonicalize
   * them before updating the state so layout is deterministic. */
  size_t unique = 0;
  for (size_t i = 0; i < input_count; ++i) {
    if (unique &&
        strcmp(prepared[unique - 1].identity, prepared[i].identity) == 0) {
      free(prepared[i].identity);
      prepared[i].identity = NULL;
      continue;
    }
    if (unique != i) {
      prepared[unique] = prepared[i];
      memset(&prepared[i], 0, sizeof(prepared[i]));
    }
    unique++;
  }

  plan->stats.inputs = unique;
  for (size_t i = 0; i < plan->state.space.atom_count; ++i)
    plan->state.space.atoms[i].seen = false;

  /* Remove vanished inputs first. Their holes are immediately available to
   * changed/new inputs in this same transaction. */
  size_t index = 0;
  while (index < plan->state.space.atom_count) {
    MldAtom *atom = &plan->state.space.atoms[index];
    if (identity_in_inputs(prepared, unique, atom->id, atom->identity)) {
      index++;
      continue;
    }
    MldAtomId id = atom->id;
    char *identity = dup_string(atom->identity);
    if (!identity)
      goto prepared_fail;
    if (!mld_space_remove(&plan->state.space, id, identity, NULL)) {
      free(identity);
      goto prepared_fail;
    }
    free(identity);
    plan->stats.removed++;
    /* removal compacts atoms[], so keep the same index */
  }

  for (size_t i = 0; i < unique; ++i) {
    PreparedInput *input = &prepared[i];
    const MldAtom *before = mld_space_find_const(&plan->state.space, input->id,
                                                 input->identity, NULL);
    uint64_t before_fingerprint = before ? before->fingerprint : 0;
    uint64_t before_offset = before ? before->file_offset : UINT64_MAX;

    MldPlacement placement;
    if (!mld_space_place(&plan->state.space, input->id, input->identity,
                         input->fingerprint, input->size, input->alignment,
                         &placement))
      goto prepared_fail;

    if (!before) {
      plan->stats.allocated++;
    } else {
      plan->stats.retained++;
      if (before_fingerprint != input->fingerprint)
        plan->stats.changed++;
      if (placement.new_offset != before_offset)
        plan->stats.moved++;
    }
    if (placement.reused_gap)
      plan->stats.reused_gaps++;
  }

  if (!mld_space_validate(&plan->state.space))
    goto prepared_fail;
  plan->state.generation++;
  plan->stats.generation = plan->state.generation;
  plan->stats.extent = plan->state.space.extent;
  plan->prepared = true;

  for (size_t i = 0; i < unique; ++i)
    free(prepared[i].identity);
  free(prepared);
  return true;

prepared_fail:
  if (prepared) {
    for (size_t i = 0; i < input_count; ++i)
      free(prepared[i].identity);
    free(prepared);
  }
fail:
  mld_link_plan_dispose(plan);
  mld_link_plan_init(plan);
  return false;
}

bool mld_link_plan_commit(MldLinkPlan *plan) {
  if (!plan || !plan->prepared || !plan->state_path)
    return false;
  MldStateStatus status =
      mld_link_state_save_atomic(plan->state_path, &plan->state);
  if (status != MLD_STATE_OK)
    return false;
  mld_link_plan_trace(plan);
  return true;
}

void mld_link_plan_trace(const MldLinkPlan *plan) {
  if (!plan || !plan->prepared || !trace_enabled())
    return;
  fprintf(
      stderr,
      "[link-state] generation=%llu inputs=%zu retained=%zu changed=%zu "
      "allocated=%zu moved=%zu removed=%zu reused-gaps=%zu extent=%llu%s%s\n",
      (unsigned long long)plan->stats.generation, plan->stats.inputs,
      plan->stats.retained, plan->stats.changed, plan->stats.allocated,
      plan->stats.moved, plan->stats.removed, plan->stats.reused_gaps,
      (unsigned long long)plan->stats.extent,
      plan->stats.previous_state_rejected ? " state=recovered" : "",
      plan->stats.previous_state_loaded ? " previous=loaded" : "");
}
