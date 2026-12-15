#ifndef INFER_ENV_H
#define INFER_ENV_H

#include <stdbool.h>
#include <stddef.h>

struct InferCtx;
struct TypeScheme;
struct TypeClassRegistry;
struct InferEnv;

typedef struct TypeScheme *(*InferEnvResolver)(void *context,
                                               struct InferCtx *ctx,
                                               const char *name);
typedef void (*InferEnvFreeVarsResolver)(void *context, struct InferCtx *ctx,
                                         struct InferEnv *env,
                                         const char *excluded_name, int *out,
                                         int *count, int capacity);

typedef struct InferEnvEntry {
  char *name;
  struct TypeScheme *scheme;
  bool owns_scheme;
  struct InferEnvEntry *next;
} InferEnvEntry;

typedef struct InferEnv {
  InferEnvEntry **buckets;
  InferEnvEntry *owned_schemes;
  size_t size;
  size_t count;
  struct InferEnv *parent;
  struct TypeClassRegistry *tc_registry;
  InferEnvResolver resolver;
  InferEnvFreeVarsResolver free_vars_resolver;
  void *resolver_context;
} InferEnv;

InferEnv *infer_env_create(void);
InferEnv *infer_env_create_child(InferEnv *parent);
void infer_env_free(InferEnv *env);
void infer_env_free_owned_schemes(InferEnv *env);
void infer_env_insert(InferEnv *env, const char *name,
                      struct TypeScheme *scheme);
struct TypeScheme *infer_env_lookup(struct InferCtx *ctx, const char *name);
InferEnvEntry *infer_env_find_local(InferEnv *env, const char *name);
void infer_env_remove(InferEnv *env, const char *name);
void infer_env_set_resolver(InferEnv *env, InferEnvResolver resolver,
                            InferEnvFreeVarsResolver free_vars_resolver,
                            void *context);

#endif
