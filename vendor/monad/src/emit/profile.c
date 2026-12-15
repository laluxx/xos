/// profile.c — profile data model and persistence
//// Implementation
/* PGO block/edge heat file read/write for the emit layer. */
/*
 * IR profile I/O: reads and writes block/edge heat data for
 * profile-guided optimization (PGO) tiering and layout decisions.
 */
#include "ir.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  char name[128];
  uint64_t steps;
  uint64_t total_edges;
  uint64_t *pc_counts;
  size_t pc_len;
  ir_profile_edge_t *edges;
  size_t edge_count;
  size_t edge_cap;
  bool loaded;
  bool active;
} loaded_profile_t;

/* Loaded heat is thread-owned until native_profile_clear(). */
static _Thread_local loaded_profile_t loaded_profile;
static _Thread_local uint64_t runtime_edges = 0;
static _Thread_local uint64_t runtime_steps = 0;

void native_profile_set_runtime(uint64_t edges, uint64_t steps) {
  runtime_edges = edges;
  runtime_steps = steps;
}

uint64_t native_profile_edges(void) { return runtime_edges; }

uint64_t native_profile_steps(void) { return runtime_steps; }

bool native_profile_should_inline(size_t callee_insts) {
  /*
   * Hot profiles allow larger inliners (up to 32 insts); otherwise allow
   * small bodies only so cold callers don't blow up.
   */
  size_t lim = 12;
  if (runtime_steps > 10000 && runtime_edges > 100)
    lim = 32;
  else if (runtime_steps > 1000)
    lim = 20;
  return callee_insts > 0 && callee_insts <= lim;
}

void native_profile_clear(void) {
  free(loaded_profile.pc_counts);
  free(loaded_profile.edges);
  memset(&loaded_profile, 0, sizeof(loaded_profile));
  native_profile_set_runtime(0, 0);
}

static bool profile_pc_reserve(size_t need) {
  if (need <= loaded_profile.pc_len)
    return true;
  uint64_t *p = realloc(loaded_profile.pc_counts, need * sizeof(*p));
  if (!p)
    return false;
  memset(p + loaded_profile.pc_len, 0,
         (need - loaded_profile.pc_len) * sizeof(*p));
  loaded_profile.pc_counts = p;
  loaded_profile.pc_len = need;
  return true;
}

static bool profile_edge_push(size_t from, size_t to, uint64_t count) {
  if (loaded_profile.edge_count == loaded_profile.edge_cap) {
    size_t cap = loaded_profile.edge_cap ? loaded_profile.edge_cap * 2 : 32;
    ir_profile_edge_t *p =
        realloc(loaded_profile.edges, cap * sizeof(*p));
    if (!p)
      return false;
    loaded_profile.edges = p;
    loaded_profile.edge_cap = cap;
  }
  loaded_profile.edges[loaded_profile.edge_count++] =
      (ir_profile_edge_t){from, to, count};
  loaded_profile.total_edges += count;
  return true;
}

bool native_profile_load_path(const char *path, char *err, size_t err_len) {
  native_profile_clear();
  if (!path || !*path)
    return true;
  FILE *in = fopen(path, "rb");
  if (!in) {
    if (err && err_len)
      snprintf(err, err_len, "cannot open profile '%s'", path);
    return false;
  }
  char line[512];
  bool header = false;
  while (fgets(line, sizeof(line), in)) {
    char name[128] = {0};
    uint64_t steps = 0;
    if (sscanf(line, "MEP2 function=%127s steps=%" SCNu64, name, &steps) == 2) {
      snprintf(loaded_profile.name, sizeof(loaded_profile.name), "%s", name);
      loaded_profile.steps = steps;
      header = true;
      continue;
    }
    size_t pc = 0;
    uint64_t count = 0;
    if (sscanf(line, "pc %zu count=%" SCNu64, &pc, &count) == 2) {
      if (!profile_pc_reserve(pc + 1))
        goto oom;
      loaded_profile.pc_counts[pc] = count;
      continue;
    }
    size_t from = 0, to = 0;
    if (sscanf(line, "edge %zu %zu count=%" SCNu64, &from, &to, &count) == 3) {
      if (!profile_edge_push(from, to, count))
        goto oom;
    }
  }
  fclose(in);
  if (!header) {
    if (err && err_len)
      snprintf(err, err_len, "profile '%s' is not MEP2", path);
    native_profile_clear();
    return false;
  }
  loaded_profile.loaded = true;
  if (err && err_len)
    err[0] = '\0';
  return true;
oom:
  fclose(in);
  if (err && err_len)
    snprintf(err, err_len, "out of memory loading profile '%s'", path);
  native_profile_clear();
  return false;
}

void native_profile_select(const char *name) {
  loaded_profile.active =
      loaded_profile.loaded && name && strcmp(loaded_profile.name, name) == 0;
  native_profile_set_runtime(loaded_profile.active
                                    ? loaded_profile.total_edges
                                    : 0,
                                loaded_profile.active ? loaded_profile.steps : 0);
}

uint64_t native_profile_block_hot(size_t pc) {
  if (!loaded_profile.active || pc >= loaded_profile.pc_len)
    return 0;
  return loaded_profile.pc_counts[pc];
}

uint64_t native_profile_edge_hot(size_t from_pc, size_t to_pc) {
  if (!loaded_profile.active)
    return 0;
  for (size_t i = 0; i < loaded_profile.edge_count; ++i)
    if (loaded_profile.edges[i].from_pc == from_pc &&
        loaded_profile.edges[i].to_pc == to_pc)
      return loaded_profile.edges[i].count;
  return 0;
}

uint64_t native_profile_loop_hot(size_t header_pc) {
  if (!loaded_profile.active)
    return 0;
  uint64_t n = 0;
  for (size_t i = 0; i < loaded_profile.edge_count; ++i)
    if (loaded_profile.edges[i].to_pc == header_pc &&
        loaded_profile.edges[i].from_pc >= header_pc)
      n += loaded_profile.edges[i].count;
  return n;
}

static _Thread_local bool fast_math_flag = false;

void native_set_fast_math(bool on) {
  fast_math_flag = on;
}

bool native_fast_math(void) {
  return fast_math_flag;
}

bool native_profile_write(FILE *out, uint64_t edge_count, uint64_t steps,
                             uint64_t hash) {
  return out && fprintf(out, "MEP2 edges=%" PRIu64 " steps=%" PRIu64
                             " hash=%" PRIu64 "\n",
                        edge_count, steps, hash) > 0;
}

bool native_profile_read(FILE *in, uint64_t *edge_count, uint64_t *steps,
                            uint64_t *hash) {
  if (!in || !edge_count || !steps || !hash)
    return false;
  return fscanf(in, "MEP2 edges=%" SCNu64 " steps=%" SCNu64
                    " hash=%" SCNu64,
                edge_count, steps, hash) == 3;
}
