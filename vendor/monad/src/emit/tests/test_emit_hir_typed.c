/// test_emit_hir_typed.c — typed module persistence, ABI legality and
/// corruption contracts
//// Fixtures, assertions and stream utilities
#include "hir_sha256.h"
#include "hir_typed.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr)                                                            \
  do {                                                                         \
    if (!(expr)) {                                                             \
      fprintf(stderr, "typed HIR contract failed at %s:%d: %s (%s)\n",         \
              __FILE__, __LINE__, #expr, err);                                 \
      goto done;                                                               \
    }                                                                          \
  } while (0)

static hir_type_t type(uint8_t kind, uint8_t bits) {
  hir_type_t t = {kind, bits, 0};
  return t;
}
static ir_inst_t instruction(ir_op_t opcode) {
  ir_inst_t in = {0};
  in.op = opcode;
  in.dst = in.a = in.b = in.c = in.d = in.e = in.f = -1;
  return in;
}
static bool scalar_func(hir_func_t *dst, size_t params, int64_t addend) {
  dst->param_count = params;
  dst->param_types = calloc(params ? params : 1, sizeof(*dst->param_types));
  if (!dst->param_types)
    return false;
  ir_inst_t in = instruction(IR_LOAD_LOCAL);
  in.imm = 0;
  int arg = params ? ir_emit(dst, in) : -1;
  in = instruction(IR_CONST_I64);
  in.imm = addend;
  int value = ir_emit(dst, in);
  if (params) {
    in = instruction(IR_ADD_I64);
    in.a = arg;
    in.b = value;
    value = ir_emit(dst, in);
  }
  if (value < 0)
    return false;
  in = instruction(IR_RET);
  in.a = value;
  size_t before = dst->len;
  (void)ir_emit(dst, in);
  return dst->len == before + 1;
}
static bool fixture(hir_typed_module_t *out, bool reversed, hir_abi_t abi,
                    char *err, size_t cap) {
  hir_func_t a = {0}, b = {0};
  bool ok = false;
  hir_type_t i64 = type(HIR_T_SINT, 64);
  hir_type_t u16 = type(HIR_T_UINT, 16);
  out->abi = abi;
  if (!scalar_func(&a, 1, 42) || !scalar_func(&b, 0, 7))
    goto done;
  if (reversed) {
    if (!hir_module_add(&out->module, "beta", &b, err, cap) ||
        !hir_module_add(&out->module, "alpha", &a, err, cap))
      goto done;
    if (!hir_typed_bind(out, "beta", i64, NULL, 0, err, cap) ||
        !hir_typed_bind(out, "alpha", i64, &u16, 1, err, cap))
      goto done;
  } else {
    if (!hir_module_add(&out->module, "alpha", &a, err, cap) ||
        !hir_module_add(&out->module, "beta", &b, err, cap))
      goto done;
    if (!hir_typed_bind(out, "alpha", i64, &u16, 1, err, cap) ||
        !hir_typed_bind(out, "beta", i64, NULL, 0, err, cap))
      goto done;
  }
  if (!hir_module_set_entry(&out->module, "alpha", err, cap) ||
      !hir_typed_verify(out, err, cap))
    goto done;
  ok = true;
done:
  ir_func_free(&a);
  ir_func_free(&b);
  return ok;
}
static bool to_bytes(const hir_typed_module_t *typed, unsigned char **bytes,
                     size_t *size, char *err, size_t cap) {
  FILE *stream = tmpfile();
  if (!stream)
    return false;
  bool ok = false;
  if (hir_typed_write(stream, typed, err, cap)) {
    long len = ftell(stream);
    if (len > 0 && fseek(stream, 0, SEEK_SET) == 0) {
      unsigned char *data = malloc((size_t)len);
      if (data && fread(data, 1, (size_t)len, stream) == (size_t)len) {
        *bytes = data;
        *size = (size_t)len;
        ok = true;
      } else
        free(data);
    }
  }
  fclose(stream);
  return ok;
}
static bool from_bytes(const unsigned char *bytes, size_t length,
                       hir_typed_module_t *dst, char *err, size_t cap) {
  FILE *stream = tmpfile();
  if (!stream)
    return false;
  bool ok = fwrite(bytes, 1, length, stream) == length &&
            fseek(stream, 0, SEEK_SET) == 0 &&
            hir_typed_read(stream, dst, err, cap);
  fclose(stream);
  return ok;
}
static bool float_identity_func(hir_func_t *dst,
                                ir_param_type_t representation) {
  dst->param_count = 1;
  dst->param_types = malloc(sizeof(*dst->param_types));
  if (!dst->param_types)
    return false;
  dst->param_types[0] = representation;
  ir_inst_t in = instruction(IR_LOAD_LOCAL);
  in.imm = 0;
  int value = ir_emit(dst, in);
  if (value < 0)
    return false;
  in = instruction(IR_RET);
  in.a = value;
  size_t before = dst->len;
  (void)ir_emit(dst, in);
  return dst->len == before + 1;
}
static bool float_signature_contracts(char *err, size_t cap) {
  hir_typed_module_t typed = {0}, imported = {0};
  hir_func_t f32 = {0}, f64 = {0};
  unsigned char *bytes = NULL;
  size_t length = 0;
  bool ok = false;
  hir_type_t t32 = {HIR_T_F32, 32, 0};
  hir_type_t t64 = {HIR_T_F64, 64, 0};
  typed.abi = HIR_ABI_AAPCS64;
  if (!float_identity_func(&f32, IR_PARAM_F32) ||
      !float_identity_func(&f64, IR_PARAM_F64) ||
      !hir_module_add(&typed.module, "identity_f32", &f32, err, cap) ||
      !hir_module_add(&typed.module, "identity_f64", &f64, err, cap) ||
      !hir_module_set_entry(&typed.module, "identity_f32", err, cap) ||
      !hir_typed_bind(&typed, "identity_f32", t32, &t32, 1, err, cap) ||
      !hir_typed_bind(&typed, "identity_f64", t64, &t64, 1, err, cap) ||
      !hir_typed_verify(&typed, err, cap) ||
      !to_bytes(&typed, &bytes, &length, err, cap) ||
      !from_bytes(bytes, length, &imported, err, cap))
    goto done;
  const hir_signature_t *got32 = hir_typed_find(&imported, "identity_f32");
  const hir_signature_t *got64 = hir_typed_find(&imported, "identity_f64");
  ok = imported.abi == HIR_ABI_AAPCS64 && got32 && got64 &&
       got32->result.kind == HIR_T_F32 &&
       got32->parameters[0].kind == HIR_T_F32 &&
       got64->result.kind == HIR_T_F64 &&
       got64->parameters[0].kind == HIR_T_F64;
done:
  free(bytes);
  ir_func_free(&f32);
  ir_func_free(&f64);
  hir_typed_free(&typed);
  hir_typed_free(&imported);
  return ok;
}
static void put_digest(unsigned char *raw, size_t length) {
  hir_sha256_state_t hash;
  hir_sha256_init(&hash);
  hir_sha256_update(&hash, raw, 32);
  hir_sha256_update(&hash, raw + 80, length - 80);
  hir_sha256_finish(&hash, raw + 32);
}

//// Independent ABI classification and target isolation
static bool abi_contracts(char *err, size_t cap) {
  hir_type_t i64 = type(HIR_T_SINT, 64);
  hir_type_t f64 = type(HIR_T_F64, 64);
  hir_type_t arguments[12];
  for (size_t i = 0; i < 12; ++i)
    arguments[i] = i64;
  hir_signature_t signature = {
      .result = i64, .parameters = arguments, .parameter_count = 12};
  hir_abi_plan_t plan = {0};
  if (!hir_abi_classify(HIR_ABI_SYSV_X86_64, &signature, &plan, err, cap))
    return false;
  bool ok = plan.arguments[5].kind == HIR_ABI_GPR &&
            plan.arguments[6].kind == HIR_ABI_STACK &&
            plan.arguments[6].stack_offset == 0 &&
            plan.arguments[11].stack_offset == 40 &&
            plan.outgoing_stack_bytes == 48;
  hir_abi_plan_free(&plan);
  if (!ok || !hir_abi_classify(HIR_ABI_AAPCS64, &signature, &plan, err, cap))
    return false;
  ok = plan.arguments[7].kind == HIR_ABI_GPR &&
       plan.arguments[8].kind == HIR_ABI_STACK &&
       plan.arguments[8].stack_offset == 0 && plan.outgoing_stack_bytes == 32;
  hir_abi_plan_free(&plan);
  if (!ok ||
      !hir_abi_classify(HIR_ABI_WIN64_X86_64, &signature, &plan, err, cap))
    return false;
  ok = plan.arguments[3].kind == HIR_ABI_GPR &&
       plan.arguments[4].kind == HIR_ABI_STACK &&
       plan.arguments[4].stack_offset == 32 && plan.outgoing_stack_bytes == 96;
  hir_abi_plan_free(&plan);
  if (!ok)
    return false;
  for (size_t i = 0; i < 12; ++i)
    arguments[i] = i % 2 ? f64 : i64;
  signature.parameter_count = 6;
  if (!hir_abi_classify(HIR_ABI_SYSV_X86_64, &signature, &plan, err, cap))
    return false;
  ok = plan.arguments[0].kind == HIR_ABI_GPR && plan.arguments[0].index == 0 &&
       plan.arguments[1].kind == HIR_ABI_FPR && plan.arguments[1].index == 0 &&
       plan.arguments[4].kind == HIR_ABI_GPR && plan.arguments[4].index == 2 &&
       plan.arguments[5].kind == HIR_ABI_FPR && plan.arguments[5].index == 2;
  hir_abi_plan_free(&plan);
  if (!ok ||
      !hir_abi_classify(HIR_ABI_WIN64_X86_64, &signature, &plan, err, cap))
    return false;
  ok = plan.arguments[0].kind == HIR_ABI_GPR && plan.arguments[0].index == 0 &&
       plan.arguments[1].kind == HIR_ABI_FPR && plan.arguments[1].index == 1 &&
       plan.arguments[2].kind == HIR_ABI_GPR && plan.arguments[2].index == 2 &&
       plan.arguments[3].kind == HIR_ABI_FPR && plan.arguments[3].index == 3 &&
       plan.arguments[4].kind == HIR_ABI_STACK &&
       plan.arguments[4].stack_offset == 32;
  hir_abi_plan_free(&plan);
  if (!ok || !hir_abi_classify(HIR_ABI_AAPCS64, &signature, &plan, err, cap))
    return false;
  ok = plan.arguments[0].kind == HIR_ABI_GPR && plan.arguments[0].index == 0 &&
       plan.arguments[1].kind == HIR_ABI_FPR && plan.arguments[1].index == 0 &&
       plan.arguments[4].kind == HIR_ABI_GPR && plan.arguments[4].index == 2 &&
       plan.arguments[5].kind == HIR_ABI_FPR && plan.arguments[5].index == 2;
  hir_abi_plan_free(&plan);
  if (!ok)
    return false;
  signature.result = f64;
  if (!hir_abi_classify(HIR_ABI_AAPCS64, &signature, &plan, err, cap))
    return false;
  ok = plan.result.kind == HIR_ABI_FPR && plan.result.index == 0;
  hir_abi_plan_free(&plan);
  if (!ok)
    return false;
  for (size_t i = 0; i < 12; ++i)
    arguments[i] = f64;
  signature.result = i64;
  signature.parameter_count = 10;
  if (!hir_abi_classify(HIR_ABI_SYSV_X86_64, &signature, &plan, err, cap))
    return false;
  ok = plan.arguments[7].kind == HIR_ABI_FPR && plan.arguments[7].index == 7 &&
       plan.arguments[8].kind == HIR_ABI_STACK &&
       plan.arguments[8].stack_offset == 0 && plan.outgoing_stack_bytes == 16;
  hir_abi_plan_free(&plan);
  if (!ok || !hir_abi_classify(HIR_ABI_AAPCS64, &signature, &plan, err, cap))
    return false;
  ok = plan.arguments[7].kind == HIR_ABI_FPR && plan.arguments[7].index == 7 &&
       plan.arguments[8].kind == HIR_ABI_STACK &&
       plan.arguments[8].stack_offset == 0 && plan.outgoing_stack_bytes == 16;
  hir_abi_plan_free(&plan);
  return ok;
}

//// Full ownership, deterministic transport, hostile import and native IR
int main(void) {
  char err[512] = {0};
  hir_typed_module_t a = {0}, b = {0}, imported = {0}, win = {0};
  hir_typed_module_t mismatch = {0};
  ir_eval_result_t evaluation = {0};
  FILE *file = NULL;
  unsigned char *first = NULL, *second = NULL, *mutated = NULL;
  size_t a_size = 0, b_size = 0;
  int result = 1;
  CHECK(fixture(&a, false, HIR_ABI_SYSV_X86_64, err, sizeof(err)));
  CHECK(fixture(&b, true, HIR_ABI_SYSV_X86_64, err, sizeof(err)));
  CHECK(float_signature_contracts(err, sizeof(err)));
  CHECK(to_bytes(&a, &first, &a_size, err, sizeof(err)));
  CHECK(to_bytes(&b, &second, &b_size, err, sizeof(err)));
  CHECK(a_size == b_size && !memcmp(first, second, a_size));
  CHECK(a_size > 80 && !memcmp(first, "MHTY", 4));
  CHECK(from_bytes(first, a_size, &imported, err, sizeof(err)));
  CHECK(imported.abi == HIR_ABI_SYSV_X86_64 && imported.module.count == 2);
  CHECK(hir_typed_find(&imported, "alpha") &&
        hir_typed_find(&imported, "alpha")->parameters[0].bits == 16);
  CHECK(!from_bytes(first, a_size, &imported, err, sizeof(err)));
  const hir_func_t *fn = hir_module_find(&imported.module, "alpha");
  CHECK(fn != NULL);
  int64_t locals[8] = {11};
  CHECK(ir_eval(fn, locals, 8, 100, &evaluation, err, sizeof(err)));
  CHECK(evaluation.returned && evaluation.result == 53);
  ir_eval_result_free(&evaluation);
  CHECK(abi_contracts(err, sizeof(err)));
  CHECK(fixture(&win, false, HIR_ABI_WIN64_X86_64, err, sizeof(err)));
  unsigned char digest_sysv[32], digest_win[32];
  CHECK(hir_typed_digest(&a, digest_sysv, err, sizeof(err)));
  CHECK(hir_typed_digest(&win, digest_win, err, sizeof(err)));
  CHECK(memcmp(digest_sysv, digest_win, 32));
  CHECK(hir_type_storage_bits((hir_type_t){HIR_T_POINTER, 0, 0}, win.abi) ==
        64);
  CHECK(!hir_type_valid((hir_type_t){HIR_T_UINT, 65, 0}, false));
  CHECK(!hir_type_valid((hir_type_t){HIR_T_POINTER, 64, 0}, false));
  CHECK(hir_type_valid(type(HIR_T_F32, 32), false));
  CHECK(!hir_type_valid(type(HIR_T_F32, 64), false));
  CHECK(hir_type_valid(type(HIR_T_VOID, 0), true));
  CHECK(!hir_type_valid(type(HIR_T_VOID, 0), false));
  CHECK(!hir_typed_bind(&a, "alpha", type(HIR_T_SINT, 64), NULL, 0, err,
                        sizeof(err)));
  mismatch.abi = HIR_ABI_SYSV_X86_64;
  CHECK(hir_module_add(&mismatch.module, "alpha",
                       hir_module_find(&a.module, "alpha"), err, sizeof(err)));
  hir_type_t wrong_argument = type(HIR_T_UINT, 16);
  CHECK(!hir_typed_bind(&mismatch, "alpha", type(HIR_T_F64, 64),
                        &wrong_argument, 1, err, sizeof(err)));
  CHECK(!mismatch.signature_count);
  hir_typed_free(&mismatch);

  mutated = malloc(a_size + 1);
  CHECK(mutated != NULL);
  for (size_t n = 0; n < a_size; ++n) {
    hir_typed_module_t reject = {0};
    CHECK(!from_bytes(first, n, &reject, err, sizeof(err)));
    CHECK(reject.module.count == 0 && reject.signature_count == 0);
    hir_typed_free(&reject);
  }
  for (size_t i = 0; i < a_size; ++i) {
    hir_typed_module_t reject = {0};
    memcpy(mutated, first, a_size);
    mutated[i] ^= 0x80u;
    CHECK(!from_bytes(mutated, a_size, &reject, err, sizeof(err)));
    CHECK(reject.module.count == 0 && reject.signature_count == 0);
    hir_typed_free(&reject);
  }
  memcpy(mutated, first, a_size);
  mutated[a_size] = 99;
  hir_typed_module_t extra = {0};
  CHECK(!from_bytes(mutated, a_size + 1, &extra, err, sizeof(err)));
  hir_typed_free(&extra);
  /* Recompute a valid cryptographic digest: verifier must still reject
   * maliciously typed metadata that disagrees with the body parameter ABI. */
  memcpy(mutated, first, a_size);
  size_t metadata_start = 80;
  size_t first_name_len = (size_t)mutated[metadata_start];
  size_t argument_offset = metadata_start + 8 + first_name_len;
  CHECK(argument_offset + 4 <= a_size);
  mutated[argument_offset] = HIR_T_F64;
  mutated[argument_offset + 1] = 64;
  put_digest(mutated, a_size);
  hir_typed_module_t forged = {0};
  CHECK(!from_bytes(mutated, a_size, &forged, err, sizeof(err)));
  hir_typed_free(&forged);

  /* This is deliberately still the untyped *execution* ABI: function
   * signatures are transported, but narrow C ABI legalization requires its
   * own future proof and tests. Use canonical 64-bit inputs here. */
  native_target_request_t req = {.host_triple = "x86_64-unknown-linux-gnu",
                                 .native_backend = NATIVE_BACKEND_X86_64,
                                 .native_abi = NATIVE_ABI_SYSV};
  native_target_info_t target = {0};
  CHECK(native_target_info_init(&target, &req));
  CHECK(hir_module_emit_object(&imported.module, &target,
                               "build/hir_typed_native.o", err, sizeof(err)));
  CHECK(hir_module_optimize(&imported.module, 2, err, sizeof(err)));
  CHECK(hir_typed_verify(&imported, err, sizeof(err)));
  CHECK(hir_module_emit_object(&imported.module, &target,
                               "build/hir_typed_native_o2.o", err,
                               sizeof(err)));

  file = fopen("build/hir_typed_cycle10.mhty", "wb");
  CHECK(file != NULL);
  CHECK(fwrite(first, 1, a_size, file) == a_size);
  CHECK(fclose(file) == 0);
  file = NULL;
  printf("typed HIR: %zu bytes, %zu truncation + %zu corruption rejections, "
         "ABI policies and semantic verification OK\n",
         a_size, a_size, a_size);
  result = 0;
done:
  if (file)
    fclose(file);
  ir_eval_result_free(&evaluation);
  hir_typed_free(&mismatch);
  free(first);
  free(second);
  free(mutated);
  hir_typed_free(&a);
  hir_typed_free(&b);
  hir_typed_free(&imported);
  hir_typed_free(&win);
  return result;
}
