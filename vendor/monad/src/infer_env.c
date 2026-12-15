#include "infer_env.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "infer.h"
#include "reader.h"

#define INFER_ENV_INITIAL_BUCKETS 16

static size_t infer_env_hash(const char *name, size_t bucket_count) {
  size_t hash = 5381;
  for (; *name; name++)
    hash = hash * 33 ^ (unsigned char)*name;
  return hash % bucket_count;
}

static bool infer_env_grow(InferEnv *env) {
  if (env->size > SIZE_MAX / 2)
    return false;
  size_t new_size = env->size * 2;
  if (new_size > SIZE_MAX / sizeof(*env->buckets))
    return false;

  InferEnvEntry **buckets = calloc(new_size, sizeof(*buckets));
  if (!buckets)
    return false;
  for (size_t i = 0; i < env->size; i++) {
    InferEnvEntry *entry = env->buckets[i];
    while (entry) {
      InferEnvEntry *next = entry->next;
      size_t index = infer_env_hash(entry->name, new_size);
      entry->next = buckets[index];
      buckets[index] = entry;
      entry = next;
    }
  }
  free(env->buckets);
  env->buckets = buckets;
  env->size = new_size;
  return true;
}

InferEnv *infer_env_create(void) {
  InferEnv *env = calloc(1, sizeof(*env));
  if (!env)
    return NULL;
  env->buckets = calloc(INFER_ENV_INITIAL_BUCKETS, sizeof(*env->buckets));
  if (!env->buckets) {
    free(env);
    return NULL;
  }
  env->size = INFER_ENV_INITIAL_BUCKETS;
  return env;
}

InferEnv *infer_env_create_child(InferEnv *parent) {
  InferEnv *env = infer_env_create();
  if (!env)
    return NULL;
  env->parent = parent;
  env->tc_registry = parent ? parent->tc_registry : NULL;
  return env;
}

void infer_env_free(InferEnv *env) {
  if (!env)
    return;
  InferEnv *owner = env;
  while (owner->parent)
    owner = owner->parent;
  for (size_t i = 0; i < env->size; i++) {
    InferEnvEntry *entry = env->buckets[i];
    while (entry) {
      InferEnvEntry *next = entry->next;
      if (entry->owns_scheme && owner != env) {
        free(entry->name);
        entry->name = NULL;
        entry->next = owner->owned_schemes;
        owner->owned_schemes = entry;
      } else {
        if (entry->owns_scheme)
          scheme_free(entry->scheme);
        free(entry->name);
        free(entry);
      }
      entry = next;
    }
  }
  if (owner != env) {
    while (env->owned_schemes) {
      InferEnvEntry *entry = env->owned_schemes;
      env->owned_schemes = entry->next;
      entry->next = owner->owned_schemes;
      owner->owned_schemes = entry;
    }
  } else {
    InferEnvEntry *entry = env->owned_schemes;
    while (entry) {
      InferEnvEntry *next = entry->next;
      if (entry->owns_scheme)
        scheme_free(entry->scheme);
      free(entry->name);
      free(entry);
      entry = next;
    }
  }
  free(env->buckets);
  free(env);
}

static bool infer_env_record_owned_scheme(TypeScheme ***owned, size_t *count,
                                          size_t *capacity,
                                          TypeScheme *scheme) {
  if (!scheme)
    return true;
  for (size_t i = 0; i < *count; i++)
    if ((*owned)[i] == scheme)
      return true;
  if (*count == *capacity) {
    size_t next = *capacity ? *capacity * 2 : 32;
    TypeScheme **grown = realloc(*owned, next * sizeof(*grown));
    if (!grown)
      return false;
    *owned = grown;
    *capacity = next;
  }
  (*owned)[(*count)++] = scheme;
  return true;
}

void infer_env_free_owned_schemes(InferEnv *env) {
  if (!env)
    return;
  TypeScheme **owned = NULL;
  size_t count = 0;
  size_t capacity = 0;
  for (size_t i = 0; i < env->size; i++) {
    for (InferEnvEntry *entry = env->buckets[i]; entry; entry = entry->next) {
      /* If allocation fails, leaking this scheme is safer than double-free. */
      (void)infer_env_record_owned_scheme(&owned, &count, &capacity,
                                          entry->scheme);
    }
  }
  for (InferEnvEntry *entry = env->owned_schemes; entry; entry = entry->next)
    (void)infer_env_record_owned_scheme(&owned, &count, &capacity,
                                        entry->scheme);
  for (size_t i = 0; i < env->size; i++)
    for (InferEnvEntry *entry = env->buckets[i]; entry; entry = entry->next)
      entry->owns_scheme = false;
  InferEnvEntry *entry = env->owned_schemes;
  while (entry) {
    InferEnvEntry *next = entry->next;
    entry->owns_scheme = false;
    free(entry->name);
    free(entry);
    entry = next;
  }
  env->owned_schemes = NULL;
  for (size_t i = 0; i < count; i++)
    scheme_free(owned[i]);
  free(owned);
  infer_env_free(env);
}

static void infer_env_insert_internal(InferEnv *env, const char *name,
                                      TypeScheme *scheme, bool owns_scheme) {
  if (!env || !name)
    return;
  size_t index = infer_env_hash(name, env->size);
  InferEnvEntry **link = &env->buckets[index];
  for (InferEnvEntry *entry = *link; entry; entry = entry->next) {
    if (strcmp(entry->name, name) != 0)
      link = &entry->next;
    else {
      if (entry->scheme != scheme && entry->owns_scheme) {
        InferEnvEntry *replacement = calloc(1, sizeof(*replacement));
        if (!replacement) {
          if (owns_scheme)
            scheme_free(scheme);
          READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                          "out of memory while replacing inference binding");
        }
        replacement->name = entry->name;
        replacement->scheme = scheme;
        replacement->owns_scheme = owns_scheme;
        replacement->next = entry->next;
        *link = replacement;
        entry->name = NULL;
        InferEnv *owner = env;
        while (owner->parent)
          owner = owner->parent;
        entry->next = owner->owned_schemes;
        owner->owned_schemes = entry;
        return;
      }
      entry->owns_scheme = entry->scheme == scheme
                               ? entry->owns_scheme || owns_scheme
                               : owns_scheme;
      entry->scheme = scheme;
      return;
    }
  }

  InferEnvEntry *entry = calloc(1, sizeof(*entry));
  if (!entry) {
    if (owns_scheme)
      scheme_free(scheme);
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory while extending inference environment");
  }
  entry->name = strdup(name);
  if (!entry->name) {
    free(entry);
    if (owns_scheme)
      scheme_free(scheme);
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory while copying inference environment name");
  }
  entry->scheme = scheme;
  entry->owns_scheme = owns_scheme;
  entry->next = env->buckets[index];
  env->buckets[index] = entry;
  env->count++;
  if (env->count > env->size - env->size / 4)
    (void)infer_env_grow(env);
}

void infer_env_insert(InferEnv *env, const char *name, TypeScheme *scheme) {
  infer_env_insert_internal(env, name, scheme, false);
}

static void infer_env_insert_owned(InferEnv *env, const char *name,
                                   TypeScheme *scheme) {
  infer_env_insert_internal(env, name, scheme, true);
}

InferEnvEntry *infer_env_find_local(InferEnv *env, const char *name) {
  if (!env || !name)
    return NULL;
  size_t index = infer_env_hash(name, env->size);
  for (InferEnvEntry *entry = env->buckets[index]; entry; entry = entry->next)
    if (strcmp(entry->name, name) == 0)
      return entry;
  return NULL;
}

TypeScheme *infer_env_lookup(InferCtx *ctx, const char *name) {
  if (!ctx || !name)
    return NULL;
  for (InferEnv *current = ctx->env; current; current = current->parent) {
    InferEnvEntry *entry = infer_env_find_local(current, name);
    if (entry)
      return entry->scheme;
    if (current->resolver) {
      TypeScheme *scheme =
          current->resolver(current->resolver_context, ctx, name);
      if (scheme) {
        infer_env_insert_owned(current, name, scheme);
        return scheme;
      }
    }
  }
  /* The TT global bridge is disabled: dependent elaboration pre-seeds the
   * inferred types needed by HM inference. */
  return NULL;
}

void infer_env_remove(InferEnv *env, const char *name) {
  if (!env || !name)
    return;
  size_t index = infer_env_hash(name, env->size);
  InferEnvEntry *previous = NULL;
  for (InferEnvEntry *entry = env->buckets[index]; entry; entry = entry->next) {
    if (strcmp(entry->name, name) != 0) {
      previous = entry;
      continue;
    }
    if (previous)
      previous->next = entry->next;
    else
      env->buckets[index] = entry->next;
    env->count--;
    if (entry->owns_scheme) {
      free(entry->name);
      entry->name = NULL;
      InferEnv *owner = env;
      while (owner->parent)
        owner = owner->parent;
      entry->next = owner->owned_schemes;
      owner->owned_schemes = entry;
    } else {
      scheme_free(entry->scheme);
      free(entry->name);
      free(entry);
    }
    return;
  }
}

void infer_env_set_resolver(InferEnv *env, InferEnvResolver resolver,
                            InferEnvFreeVarsResolver free_vars_resolver,
                            void *context) {
  if (!env)
    return;
  env->resolver = resolver;
  env->free_vars_resolver = free_vars_resolver;
  env->resolver_context = context;
}
