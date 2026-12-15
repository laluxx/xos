/// test_emit_hir_graph_artifact.c — verified QTT artifact through Emit
//// QTT authority and native integration
#include "HIR/emit.h"
#include "HIR/qtt_native.h"
#include "hir.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

bool hir_qtt_test_make_valid_let_artifact(HIRQttNativeArtifact **out_artifact);

static bool resolve_fixture_constant(void *ctx, HIRNodeId node, uint32_t port,
                                     HIRTypeId payload_type,
                                     int64_t *out_value) {
  (void)ctx;
  (void)node;
  (void)port;
  (void)payload_type;
  if (!out_value)
    return false;
  *out_value = 7;
  return true;
}

static bool lower_artifact_to_native(const char *build_dir) {
  HIRQttNativeArtifact *artifact = NULL;
  HIREmitFunction *emitted = NULL;
  hir_module_t module = {0};
  HIREmitError emit_error = {0};
  char error[512] = {0};
  char object_path[1024];
  char optimized_object_path[1024];
  native_target_request_t request = {
      .host_triple = "x86_64-unknown-linux-gnu",
      .native_backend = NATIVE_BACKEND_X86_64,
      .native_abi = NATIVE_ABI_SYSV,
  };
  native_target_info_t target = {0};
  bool ok = false;

  int object_path_len = snprintf(object_path, sizeof(object_path),
                                 "%s/hir_qtt_artifact_entry.o", build_dir);
  int optimized_path_len =
      snprintf(optimized_object_path, sizeof(optimized_object_path),
               "%s/hir_qtt_artifact_entry_o2.o", build_dir);
  if (object_path_len < 0 || (size_t)object_path_len >= sizeof(object_path) ||
      optimized_path_len < 0 ||
      (size_t)optimized_path_len >= sizeof(optimized_object_path)) {
    fprintf(stderr, "FAIL: native object path overflow\n");
    goto done;
  }
  if (!hir_qtt_test_make_valid_let_artifact(&artifact) || !artifact ||
      !hir_emit_lower_artifact(artifact, resolve_fixture_constant, NULL, NULL,
                               NULL, &emitted, &emit_error)) {
    fprintf(stderr, "FAIL: QTT artifact lowering: %s\n", emit_error.detail);
    goto done;
  }
  if (!hir_module_add(&module, "hir_qtt_artifact_entry",
                      (const hir_func_t *)emitted, error, sizeof(error)) ||
      !hir_module_set_entry(&module, "hir_qtt_artifact_entry", error,
                            sizeof(error)) ||
      !hir_module_verify(&module, error, sizeof(error)) ||
      !native_target_info_init(&target, &request) ||
      !hir_module_emit_object(&module, &target, object_path, error,
                              sizeof(error))) {
    fprintf(stderr, "FAIL: QTT artifact -> native object: %s\n", error);
    goto done;
  }
  ir_func_free((ir_func_t *)emitted);
  emitted = NULL;
  if (!hir_module_optimize(&module, 2, error, sizeof(error)) ||
      !hir_module_verify(&module, error, sizeof(error)) ||
      !hir_module_emit_object(&module, &target, optimized_object_path, error,
                              sizeof(error))) {
    fprintf(stderr, "FAIL: optimized QTT artifact -> native object: %s\n",
            error);
    goto done;
  }
  ok = true;

done:
  ir_func_free((ir_func_t *)emitted);
  hir_module_free(&module);
  hir_qtt_native_artifact_destroy(artifact);
  return ok;
}

int main(void) {
  const char *build_dir = getenv("MONAD_EMIT_BUILD_DIR");
  if (!build_dir || !build_dir[0])
    build_dir = "build";

  if (!lower_artifact_to_native(build_dir))
    return 1;

  /* Forged metadata is never a usable authorization token. The dialect
   * checker must reject it before the generic projection reads the graph. */
  HIRQttNativeArtifact forged = {0};
  forged.function_node = HIR_GRAPH_NODE_INVALID;
  HIREmitFunction *published = (HIREmitFunction *)(uintptr_t)1u;
  HIREmitError error = {0};
  if (hir_emit_lower_artifact(&forged, NULL, NULL, NULL, NULL, &published,
                              &error) ||
      published != NULL || error.code != HIR_GRAPH_EMIT_VERIFICATION_FAILED) {
    fprintf(stderr, "FAIL: unverified QTT artifact was published\n");
    return 1;
  }
  published = (HIREmitFunction *)(uintptr_t)1u;
  if (hir_emit_lower_artifact(NULL, NULL, NULL, NULL, NULL, &published,
                              &error) ||
      published != NULL || error.code != HIR_GRAPH_EMIT_INVALID_ARGUMENT) {
    fprintf(stderr, "FAIL: absent QTT artifact was published\n");
    return 1;
  }
  puts("HIR QTT artifact -> Emit native path: PASS");
  return 0;
}
