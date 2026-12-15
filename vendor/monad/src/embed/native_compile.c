#include "native_compile.h"

#include "../codegen.h"
#include "../infer.h"
#include "../runtime.h"
#include "../types.h"

#include <llvm-c/Analysis.h>
#include <llvm-c/Core.h>
#include <llvm-c/LLJIT.h>
#include <llvm-c/Orc.h>
#include <llvm-c/Target.h>
#include <llvm-c/TargetMachine.h>

#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Native source loading is a certified compiler boundary, not an ABI guess.
 * Every published address carries a structural C ABI derived from the checked
 * TypeScheme plus the QTT resource certificate that authorized native
 * publication. Unsupported representations fail closed before codegen.
 */

typedef struct {
  char *name;
  char *docstring;
  /* Borrowed from the compilation unit during build only. Diagnostics use
   * this stable source-owned name instead of the image-owned LLVM symbol. */
  const char *source_name;
  monad_abi_signature_t signature;
  monad_abi_type_t *parameters;
  uint64_t qtt_fingerprint;
  void (*address)(void);
} MonadNativeEntry;

struct MonadNativeImage {
  LLVMOrcLLJITRef jit;
  LLVMOrcThreadSafeContextRef thread_context;
  MonadNativeEntry *entries;
  size_t count;
  monad_native_import_t **imports;
  size_t import_count;
};

/* The exported shared-library ABI intentionally hides runtime internals, so
 * ORC's process lookup cannot resolve these three symbols even though the
 * compiler and runtime live in the same shared object. Bind them directly
 * into each JIT dylib instead of widening the compiler's public ELF ABI. */
static bool native_define_profile_hooks(LLVMOrcLLJITRef jit,
                                        LLVMErrorRef *llvm_error) {
  LLVMOrcCSymbolMapPair symbols[3] = {0};
  const char *names[] = {
      "rt_profile_call_stack_enabled",
      "rt_profile_call_enter",
      "rt_profile_call_exit",
  };
  const LLVMOrcExecutorAddress addresses[] = {
      (LLVMOrcExecutorAddress)(uintptr_t)&rt_profile_call_stack_enabled,
      (LLVMOrcExecutorAddress)(uintptr_t)&rt_profile_call_enter,
      (LLVMOrcExecutorAddress)(uintptr_t)&rt_profile_call_exit,
  };
  for (size_t i = 0; i < 3; ++i) {
    symbols[i].Name = LLVMOrcLLJITMangleAndIntern(jit, names[i]);
    symbols[i].Sym.Address = addresses[i];
    symbols[i].Sym.Flags.GenericFlags =
        LLVMJITSymbolGenericFlagsExported |
        (i ? LLVMJITSymbolGenericFlagsCallable : 0);
    if (!symbols[i].Name) {
      for (size_t j = 0; j < i; ++j)
        LLVMOrcReleaseSymbolStringPoolEntry(symbols[j].Name);
      return false;
    }
  }
  LLVMOrcMaterializationUnitRef definitions =
      LLVMOrcAbsoluteSymbols(symbols, 3);
  if (!definitions) {
    for (size_t i = 0; i < 3; ++i)
      LLVMOrcReleaseSymbolStringPoolEntry(symbols[i].Name);
    return false;
  }
  *llvm_error =
      LLVMOrcJITDylibDefine(LLVMOrcLLJITGetMainJITDylib(jit), definitions);
  if (*llvm_error) {
    LLVMOrcDisposeMaterializationUnit(definitions);
    return false;
  }
  return true;
}

static char *native_copy(const char *text) {
  if (!text)
    return NULL;
  size_t size = strlen(text) + 1;
  if (!size)
    return NULL;
  char *copy = malloc(size);
  if (copy)
    memcpy(copy, text, size);
  return copy;
}

static void native_error_set(MonadNativeBuildError *error,
                             MonadNativeBuildStage stage,
                             const char *definition, const char *message) {
  if (!error)
    return;
  error->status = MONAD_ERROR_INTERNAL;
  error->stage = stage;
  error->diagnostic_id = MON_DIAG_NONE;
  error->definition = definition;
  error->line = 0;
  error->column = 0;
  error->end_column = 0;
  snprintf(error->message, sizeof(error->message), "%s",
           message && message[0] ? message : "native image build failed");
}

static void native_error_set_id(MonadNativeBuildError *error,
                                MonadNativeBuildStage stage,
                                MonDiagnosticId diagnostic_id,
                                const char *definition, const char *message) {
  native_error_set(error, stage, definition, message);
  if (error)
    error->diagnostic_id = diagnostic_id;
}

static void native_reader_context_failure(MonadNativeBuildError *error,
                                          const char *detail) {
  if (error) {
    native_error_set_id(error, MONAD_NATIVE_BUILD_CODEGEN,
                        MON_DIAG_INTERNAL_READER_RECOVERY_STATE_INVALID, NULL,
                        detail);
    return;
  }
  reader_diagnostic_abort_invariant(detail);
}

static void native_reader_diagnostic(void *context,
                                     const ReaderDiagnostic *diagnostic) {
  native_error_set(context, MONAD_NATIVE_BUILD_CODEGEN, NULL,
                   diagnostic && diagnostic->message
                       ? diagnostic->message
                       : "native compiler reader operation failed");
  if (context) {
    MonadNativeBuildError *error = context;
    error->diagnostic_id = diagnostic && diagnostic->id != MON_DIAG_NONE
                               ? diagnostic->id
                               : MON_DIAG_FRONTEND_OUT_OF_MEMORY;
    error->line = diagnostic ? diagnostic->line : 0;
    error->column = diagnostic ? diagnostic->column : 0;
    error->end_column = diagnostic ? diagnostic->end_column : 0;
    const MonDiagnosticDescriptor *descriptor =
        mon_diag_lookup(error->diagnostic_id);
    if (descriptor && descriptor->default_severity == MON_DIAG_FATAL)
      error->status = MONAD_ERROR_OUT_OF_MEMORY;
  }
}

static void native_error_from_llvm(MonadNativeBuildError *error,
                                   MonadNativeBuildStage stage,
                                   const char *definition,
                                   LLVMErrorRef llvm_error,
                                   const char *fallback) {
  if (!llvm_error) {
    native_error_set(error, stage, definition, fallback);
    return;
  }
  char *message = LLVMGetErrorMessage(llvm_error);
  native_error_set(error, stage, definition,
                   message && message[0] ? message : fallback);
  LLVMDisposeErrorMessage(message);
}

static void native_oom_set(MonadNativeBuildError *error,
                           MonadNativeBuildStage stage, const char *definition,
                           const char *message) {
  native_error_set(error, stage, definition, message);
  if (error)
    error->status = MONAD_ERROR_OUT_OF_MEMORY;
}

static void dispose_llvm_error(LLVMErrorRef error) {
  if (!error)
    return;
  char *message = LLVMGetErrorMessage(error);
  LLVMDisposeErrorMessage(message);
}

static bool native_scalar_abi(const Type *type, monad_abi_type_t *abi) {
  if (!type || !abi)
    return false;
  switch (type->kind) {
  case TYPE_INT:
  case TYPE_HEX:
  case TYPE_BIN:
  case TYPE_OCT:
    *abi = MONAD_ABI_I64;
    return true;
  case TYPE_FLOAT:
    *abi = MONAD_ABI_F64;
    return true;
  case TYPE_F32:
    *abi = MONAD_ABI_F32;
    return true;
  case TYPE_I8:
    *abi = MONAD_ABI_I8;
    return true;
  case TYPE_U8:
    *abi = MONAD_ABI_U8;
    return true;
  case TYPE_I16:
    *abi = MONAD_ABI_I16;
    return true;
  case TYPE_U16:
    *abi = MONAD_ABI_U16;
    return true;
  case TYPE_I32:
    *abi = MONAD_ABI_I32;
    return true;
  case TYPE_U32:
    *abi = MONAD_ABI_U32;
    return true;
  case TYPE_I64:
    *abi = MONAD_ABI_I64;
    return true;
  case TYPE_U64:
    *abi = MONAD_ABI_U64;
    return true;
  default:
    return false;
  }
}

static const AST *native_definition_lambda(const AST *definition) {
  if (!definition || definition->type != AST_LIST)
    return NULL;
  for (size_t i = 0; i < definition->list.count; i++) {
    const AST *item = definition->list.items[i];
    if (item && item->type == AST_LAMBDA)
      return item;
  }
  return NULL;
}

static bool native_signature_from_scheme(const TypeScheme *scheme,
                                         const AST *definition,
                                         monad_abi_signature_t *signature,
                                         monad_abi_type_t **parameters,
                                         char *why, size_t why_size) {
  if (signature)
    memset(signature, 0, sizeof(*signature));
  if (parameters)
    *parameters = NULL;
  if (!scheme || !scheme->type || !signature || !parameters) {
    snprintf(why, why_size, "definition has no checked principal type");
    return false;
  }
  if (scheme->quantified_count != 0) {
    snprintf(why, why_size,
             "polymorphic definitions do not yet have a closed native ABI");
    return false;
  }
  const AST *lambda = native_definition_lambda(definition);
  if (!lambda) {
    snprintf(why, why_size,
             "native exports must be callable top-level functions");
    return false;
  }

  size_t parameter_count = 0;
  for (const Type *walk = scheme->type; walk && walk->kind == TYPE_ARROW;
       walk = walk->arrow_ret) {
    if (parameter_count == SIZE_MAX)
      return false;
    parameter_count++;
  }
  if (parameter_count != (size_t)lambda->lambda.param_count) {
    snprintf(why, why_size,
             "checked function arity does not match the emitted lambda ABI");
    return false;
  }
  if (parameter_count > SIZE_MAX / sizeof(monad_abi_type_t)) {
    snprintf(why, why_size, "native function arity is too large");
    return false;
  }
  /* A nullary export is a valid C ABI entrypoint (void -> scalar); keep
   * one allocation slot so the certificate never stores a null array. */
  monad_abi_type_t *owned =
      calloc(parameter_count ? parameter_count : 1, sizeof(*owned));
  if (!owned) {
    snprintf(why, why_size, "could not allocate native ABI certificate");
    return false;
  }
  const Type *walk = scheme->type;
  for (size_t i = 0; i < parameter_count; i++) {
    if (!walk || walk->kind != TYPE_ARROW ||
        !native_scalar_abi(walk->arrow_param, &owned[i])) {
      free(owned);
      snprintf(why, why_size,
               "parameter representation is outside the certified scalar ABI");
      return false;
    }
    walk = walk->arrow_ret;
  }
  monad_abi_type_t result = MONAD_ABI_VOID;
  if (!native_scalar_abi(walk, &result)) {
    free(owned);
    snprintf(why, why_size,
             "result representation is outside the certified scalar ABI");
    return false;
  }
  *signature = (monad_abi_signature_t){
      .struct_size = sizeof(*signature),
      .abi_version = MONAD_NATIVE_ABI_VERSION,
      .calling_convention = MONAD_ABI_C,
      .result = result,
      .parameters = owned,
      .parameter_count = parameter_count,
  };
  *parameters = owned;
  return true;
}

static bool native_llvm_type_matches_abi(LLVMTypeRef type,
                                         monad_abi_type_t abi) {
  if (!type)
    return false;
  LLVMTypeKind kind = LLVMGetTypeKind(type);
  switch (abi) {
  case MONAD_ABI_I8:
  case MONAD_ABI_U8:
    return kind == LLVMIntegerTypeKind && LLVMGetIntTypeWidth(type) == 8;
  case MONAD_ABI_I16:
  case MONAD_ABI_U16:
    return kind == LLVMIntegerTypeKind && LLVMGetIntTypeWidth(type) == 16;
  case MONAD_ABI_I32:
  case MONAD_ABI_U32:
    return kind == LLVMIntegerTypeKind && LLVMGetIntTypeWidth(type) == 32;
  case MONAD_ABI_I64:
  case MONAD_ABI_U64:
    return kind == LLVMIntegerTypeKind && LLVMGetIntTypeWidth(type) == 64;
  case MONAD_ABI_F32:
    return kind == LLVMFloatTypeKind;
  case MONAD_ABI_F64:
    return kind == LLVMDoubleTypeKind;
  case MONAD_ABI_VOID:
    return kind == LLVMVoidTypeKind;
  default:
    return false;
  }
}

static bool native_verify_emitted_abi(CodegenContext *production,
                                      const MonadNativeImage *image,
                                      MonadNativeBuildError *error) {
  if (!production || !image)
    return false;
  for (size_t i = 0; i < image->count; i++) {
    const MonadNativeEntry *entry = &image->entries[i];
    LLVMValueRef function =
        LLVMGetNamedFunction(production->module, entry->name);
    if (!function) {
      native_error_set_id(
          error, MONAD_NATIVE_BUILD_VERIFY,
          MON_DIAG_INTERNAL_NATIVE_EMISSION_FAILED, entry->source_name,
          "production codegen did not emit the certified export");
      return false;
    }
    if (LLVMGetFunctionCallConv(function) != LLVMCCallConv) {
      native_error_set_id(
          error, MONAD_NATIVE_BUILD_VERIFY,
          MON_DIAG_INTERNAL_NATIVE_EMISSION_FAILED, entry->source_name,
          "emitted function does not use the certified C calling convention");
      return false;
    }
    LLVMTypeRef function_type = LLVMGlobalGetValueType(function);
    if (!function_type ||
        LLVMGetTypeKind(function_type) != LLVMFunctionTypeKind) {
      native_error_set_id(error, MONAD_NATIVE_BUILD_VERIFY,
                          MON_DIAG_INTERNAL_NATIVE_EMISSION_FAILED,
                          entry->source_name,
                          "emitted native symbol is not an LLVM function");
      return false;
    }
    unsigned parameter_count = LLVMCountParamTypes(function_type);
    if ((size_t)parameter_count != entry->signature.parameter_count ||
        !native_llvm_type_matches_abi(LLVMGetReturnType(function_type),
                                      entry->signature.result)) {
      native_error_set_id(
          error, MONAD_NATIVE_BUILD_VERIFY,
          MON_DIAG_INTERNAL_NATIVE_EMISSION_FAILED, entry->source_name,
          "emitted LLVM function type diverges from its certified ABI");
      return false;
    }
    LLVMTypeRef *parameters =
        parameter_count ? calloc(parameter_count, sizeof(*parameters)) : NULL;
    if (parameter_count && !parameters) {
      native_oom_set(error, MONAD_NATIVE_BUILD_VERIFY, entry->source_name,
                     "could not verify emitted native ABI");
      return false;
    }
    if (parameter_count)
      LLVMGetParamTypes(function_type, parameters);
    bool matches = true;
    for (unsigned p = 0; p < parameter_count; p++)
      if (!native_llvm_type_matches_abi(parameters[p],
                                        entry->signature.parameters[p])) {
        matches = false;
        break;
      }
    free(parameters);
    if (!matches) {
      native_error_set_id(
          error, MONAD_NATIVE_BUILD_VERIFY,
          MON_DIAG_INTERNAL_NATIVE_EMISSION_FAILED, entry->source_name,
          "emitted LLVM parameter type diverges from its certified ABI");
      return false;
    }
  }
  return true;
}

static bool native_prepare_certificates(const MonadCompilationUnit *unit,
                                        MonadNativeImage *image,
                                        MonadNativeBuildError *error) {
  for (size_t i = 0; i < image->count; i++) {
    const char *name = NULL;
    const char *docstring = NULL;
    const TypeScheme *scheme = NULL;
    const AST *definition = NULL;
    if (!monad_compilation_unit_definition_at(unit, i, &name, &scheme,
                                              &definition, &docstring) ||
        !name || !definition) {
      native_error_set(error, MONAD_NATIVE_BUILD_ABI, name,
                       "could not recover checked definition metadata");
      return false;
    }
    image->entries[i].name = native_copy(name);
    image->entries[i].docstring = native_copy(docstring);
    image->entries[i].source_name = name;
    if (!image->entries[i].name ||
        (docstring && !image->entries[i].docstring)) {
      native_oom_set(error, MONAD_NATIVE_BUILD_ABI, name,
                     "could not copy native export metadata");
      return false;
    }
    char why[256] = {0};
    if (!native_signature_from_scheme(
            scheme, definition, &image->entries[i].signature,
            &image->entries[i].parameters, why, sizeof(why))) {
      if (strncmp(why, "could not allocate", 18) == 0)
        native_oom_set(error, MONAD_NATIVE_BUILD_ABI, name, why);
      else
        native_error_set(error, MONAD_NATIVE_BUILD_ABI, name, why);
      return false;
    }
    MonadQttResourceSummary resource = {0};
    if (!monad_compilation_unit_definition_resource(unit, i, &resource) ||
        !resource.verified || !resource.destructor_plan_available ||
        !resource.certificate_fingerprint) {
      native_error_set(
          error, MONAD_NATIVE_BUILD_QTT, name,
          "definition lacks a complete verified QTT resource certificate");
      return false;
    }
    image->entries[i].qtt_fingerprint = resource.certificate_fingerprint;
  }
  return true;
}

bool monad_native_image_build(MonadCompilationUnit *unit,
                              MonadNativeImage **output,
                              MonadNativeBuildError *error) {
  if (output)
    *output = NULL;
  if (error)
    memset(error, 0, sizeof(*error));
  if (!output || !unit)
    return false;
  size_t count = monad_compilation_unit_definition_count(unit);
  MonadNativeImage *image = calloc(1, sizeof(*image));
  if (!image) {
    native_oom_set(error, MONAD_NATIVE_BUILD_ABI, NULL,
                   "could not allocate native image");
    return false;
  }
  image->import_count = monad_compilation_unit_i64_import_count(unit);
  if (image->import_count) {
    image->imports = calloc(image->import_count, sizeof(*image->imports));
    if (!image->imports) {
      native_oom_set(error, MONAD_NATIVE_BUILD_ABI, NULL,
                     "could not allocate native import ownership");
      monad_native_image_destroy(image);
      return false;
    }
  }
  image->entries = count ? calloc(count, sizeof(*image->entries)) : NULL;
  image->count = count;
  if (count && !image->entries) {
    native_oom_set(error, MONAD_NATIVE_BUILD_ABI, NULL,
                   "could not allocate native export entries");
    monad_native_image_destroy(image);
    return false;
  }
  if (!native_prepare_certificates(unit, image, error)) {
    monad_native_image_destroy(image);
    return false;
  }

  AST **definitions = count ? calloc(count, sizeof(*definitions)) : NULL;
  if (count && !definitions) {
    native_oom_set(error, MONAD_NATIVE_BUILD_CODEGEN, NULL,
                   "could not stage production definition list");
    monad_native_image_destroy(image);
    return false;
  }
  for (size_t i = 0; i < count; i++) {
    const AST *definition = NULL;
    if (!monad_compilation_unit_definition_at(unit, i, NULL, NULL, &definition,
                                              NULL) ||
        !definition) {
      native_error_set_id(error, MONAD_NATIVE_BUILD_CODEGEN,
                          MON_DIAG_INTERNAL_NATIVE_EMISSION_FAILED,
                          image->entries[i].source_name,
                          "checked definition disappeared before codegen");
      free(definitions);
      monad_native_image_destroy(image);
      return false;
    }
    definitions[i] = (AST *)definition;
  }

  LLVMInitializeNativeTarget();
  LLVMInitializeNativeAsmPrinter();
  CodegenContext production;
  if (!codegen_init_checked(&production, "monad.embedded.source", NULL)) {
    native_oom_set(error, MONAD_NATIVE_BUILD_CODEGEN, NULL,
                   production.error_msg[0]
                       ? production.error_msg
                       : "could not initialize production codegen");
    free(definitions);
    monad_native_image_destroy(image);
    return false;
  }
  /* Evaluator control safe points are a CLI/REPL live-debug surface backed
   * by the control server in the executable.  Embedded native exports live
   * in SDK hosts that carry no control machinery, and redefinition
   * observation is provided by runtime registry cells instead, so certified
   * exports stay plain machine code with no per-call checkpoint. */
  production.live_debug = false;
  const char *volatile active_definition = NULL;
  ReaderDiagnosticContext builtin_diagnostic;
  reader_diagnostic_context_push(&builtin_diagnostic, native_reader_diagnostic,
                                 error);
  production.error_jmp_set = true;
  if (setjmp(production.error_jmp) != 0) {
    production.error_jmp_set = false;
    bool context_restored = reader_diagnostic_context_pop(&builtin_diagnostic);
    native_error_set(error, MONAD_NATIVE_BUILD_CODEGEN,
                     (const char *)active_definition,
                     production.error_msg[0] ? production.error_msg
                                             : "production codegen failed");
    if (error) {
      error->diagnostic_id = production.last_diagnostic_id != MON_DIAG_NONE
                                 ? production.last_diagnostic_id
                                 : MON_DIAG_INTERNAL_NATIVE_EMISSION_FAILED;
      const MonDiagnosticDescriptor *descriptor =
          mon_diag_lookup(error->diagnostic_id);
      if (descriptor && descriptor->default_severity == MON_DIAG_FATAL)
        error->status = MONAD_ERROR_OUT_OF_MEMORY;
      error->line = production.last_diagnostic_line;
      error->column = production.last_diagnostic_column;
      error->end_column = production.last_diagnostic_end_column;
    }
    if (!context_restored)
      native_reader_context_failure(
          error, "could not restore reader context after codegen failure");
    free(definitions);
    codegen_dispose(&production);
    monad_native_image_destroy(image);
    return false;
  }

  if (setjmp(builtin_diagnostic.escape) != 0) {
    production.error_jmp_set = false;
    codegen_dispose(&production);
    free(definitions);
    monad_native_image_destroy(image);
    return false;
  }
  reader_diagnostic_context_arm(&builtin_diagnostic);
  register_builtins(&production);
  declare_runtime_functions(&production);
  LLVMTypeRef init_type =
      LLVMFunctionType(LLVMVoidTypeInContext(production.context), NULL, 0, 0);
  production.init_fn =
      LLVMAddFunction(production.module, "__monad_embedded_init", init_type);
  production.top_level_fn = production.init_fn;
  LLVMBasicBlockRef init_entry = LLVMAppendBasicBlockInContext(
      production.context, production.init_fn, "entry");
  LLVMPositionBuilderAtEnd(production.builder, init_entry);
  codegen_predeclare_toplevel_functions(&production, definitions, count, 0);
  for (size_t i = 0; i < count; i++) {
    active_definition = image->entries[i].source_name;
    codegen_expr(&production, definitions[i]);
  }
  if (!native_verify_emitted_abi(&production, image, error)) {
    if (!reader_diagnostic_context_pop(&builtin_diagnostic))
      native_reader_context_failure(
          error, "could not restore reader context after ABI verification");
    production.error_jmp_set = false;
    free(definitions);
    codegen_dispose(&production);
    monad_native_image_destroy(image);
    return false;
  }
  if (!reader_diagnostic_context_pop(&builtin_diagnostic)) {
    native_reader_context_failure(
        error, "could not restore reader context after native code generation");
    production.error_jmp_set = false;
    free(definitions);
    codegen_dispose(&production);
    monad_native_image_destroy(image);
    return false;
  }
  production.error_jmp_set = false;
  free(definitions);
  if (!LLVMGetBasicBlockTerminator(LLVMGetInsertBlock(production.builder)))
    LLVMBuildRetVoid(production.builder);

  LLVMContextRef context = NULL;
  LLVMModuleRef module = codegen_take_module(&production, &context);
  if (!module || !context) {
    native_error_set_id(
        error, MONAD_NATIVE_BUILD_CODEGEN,
        MON_DIAG_INTERNAL_NATIVE_EMISSION_FAILED,
        (const char *)active_definition,
        "production codegen did not return an owned LLVM module");
    if (module)
      LLVMDisposeModule(module);
    if (context)
      LLVMContextDispose(context);
    monad_native_image_destroy(image);
    return false;
  }

  char *verification = NULL;
  if (LLVMVerifyModule(module, LLVMReturnStatusAction, &verification)) {
    native_error_set_id(
        error, MONAD_NATIVE_BUILD_VERIFY, MON_DIAG_INTERNAL_INVALID_LLVM_IR,
        (const char *)active_definition,
        verification && verification[0] ? verification
                                        : "LLVM module verification failed");
    LLVMDisposeMessage(verification);
    LLVMDisposeModule(module);
    LLVMContextDispose(context);
    monad_native_image_destroy(image);
    return false;
  }
  LLVMDisposeMessage(verification);

  LLVMOrcLLJITRef jit = NULL;
  LLVMErrorRef llvm_error = LLVMOrcCreateLLJIT(&jit, NULL);
  if (llvm_error) {
    native_error_from_llvm(error, MONAD_NATIVE_BUILD_ORC, NULL, llvm_error,
                           "could not create ORC LLJIT");
    LLVMDisposeModule(module);
    LLVMContextDispose(context);
    monad_native_image_destroy(image);
    return false;
  }
  /* Runtime helpers and control safe points are defined in the hosting
   * process (monad runtime archives).  Materialization resolves them
   * through the same process-symbol search the CLI JIT path uses; the
   * published export set itself stays exactly the certified definitions. */
  LLVMOrcDefinitionGeneratorRef process_generator = NULL;
  llvm_error = LLVMOrcCreateDynamicLibrarySearchGeneratorForProcess(
      &process_generator, LLVMOrcLLJITGetGlobalPrefix(jit), NULL, NULL);
  if (llvm_error) {
    native_error_from_llvm(error, MONAD_NATIVE_BUILD_ORC, NULL, llvm_error,
                           "could not create ORC process symbol generator");
    LLVMOrcDisposeLLJIT(jit);
    LLVMDisposeModule(module);
    LLVMContextDispose(context);
    monad_native_image_destroy(image);
    return false;
  }
  LLVMOrcJITDylibAddGenerator(LLVMOrcLLJITGetMainJITDylib(jit),
                              process_generator);
  if (!native_define_profile_hooks(jit, &llvm_error)) {
    if (llvm_error)
      native_error_from_llvm(error, MONAD_NATIVE_BUILD_ORC, NULL, llvm_error,
                             "could not define native profiling hooks");
    else
      native_error_set(error, MONAD_NATIVE_BUILD_ORC, NULL,
                       "could not define native profiling hooks");
    LLVMOrcDisposeLLJIT(jit);
    LLVMDisposeModule(module);
    LLVMContextDispose(context);
    monad_native_image_destroy(image);
    return false;
  }
  if (image->import_count) {
    LLVMOrcCSymbolMapPairs symbols =
        calloc(image->import_count, sizeof(*symbols));
    if (!symbols) {
      native_oom_set(error, MONAD_NATIVE_BUILD_ORC, NULL,
                     "could not allocate registered import symbols");
      LLVMOrcDisposeLLJIT(jit);
      LLVMDisposeModule(module);
      LLVMContextDispose(context);
      monad_native_image_destroy(image);
      return false;
    }
    bool valid = true;
    for (size_t i = 0; i < image->import_count; i++) {
      const char *name = NULL;
      monad_native_address_t address = NULL;
      monad_native_import_t *lifetime = NULL;
      valid = monad_compilation_unit_i64_import_at(unit, i, &name, &address,
                                                   &lifetime) &&
              name && address && lifetime;
      if (!valid)
        break;
      symbols[i].Name = LLVMOrcLLJITMangleAndIntern(jit, name);
      symbols[i].Sym.Address = (LLVMOrcExecutorAddress)(uintptr_t)address;
      symbols[i].Sym.Flags.GenericFlags =
          LLVMJITSymbolGenericFlagsExported | LLVMJITSymbolGenericFlagsCallable;
      symbols[i].Sym.Flags.TargetFlags = 0;
      valid = symbols[i].Name != NULL;
      if (!valid)
        break;
    }
    LLVMOrcMaterializationUnitRef definitions =
        valid ? LLVMOrcAbsoluteSymbols(symbols, image->import_count) : NULL;
    if (!definitions)
      valid = false;
    if (valid) {
      llvm_error =
          LLVMOrcJITDylibDefine(LLVMOrcLLJITGetMainJITDylib(jit), definitions);
      if (llvm_error) {
        LLVMOrcDisposeMaterializationUnit(definitions);
        valid = false;
      }
    }
    if (!valid) {
      if (llvm_error)
        native_error_from_llvm(error, MONAD_NATIVE_BUILD_ORC, NULL, llvm_error,
                               "could not define registered import symbols");
      else
        native_error_set(error, MONAD_NATIVE_BUILD_ORC, NULL,
                         "could not define registered import symbols");
      if (!definitions)
        for (size_t i = 0; i < image->import_count; i++)
          if (symbols[i].Name)
            LLVMOrcReleaseSymbolStringPoolEntry(symbols[i].Name);
      free(symbols);
      LLVMOrcDisposeLLJIT(jit);
      LLVMDisposeModule(module);
      LLVMContextDispose(context);
      monad_native_image_destroy(image);
      return false;
    }
    free(symbols);
  }
  LLVMOrcThreadSafeContextRef thread_context =
      LLVMOrcCreateNewThreadSafeContextFromLLVMContext(context);
  if (!thread_context) {
    native_error_set(error, MONAD_NATIVE_BUILD_ORC, NULL,
                     "could not create ORC thread-safe context");
    LLVMOrcDisposeLLJIT(jit);
    LLVMDisposeModule(module);
    LLVMContextDispose(context);
    monad_native_image_destroy(image);
    return false;
  }
  LLVMOrcThreadSafeModuleRef thread_module =
      LLVMOrcCreateNewThreadSafeModule(module, thread_context);
  if (!thread_module) {
    native_error_set(error, MONAD_NATIVE_BUILD_ORC, NULL,
                     "could not create ORC thread-safe module");
    LLVMOrcDisposeLLJIT(jit);
    LLVMOrcDisposeThreadSafeContext(thread_context);
    monad_native_image_destroy(image);
    return false;
  }
  llvm_error = LLVMOrcLLJITAddLLVMIRModule(
      jit, LLVMOrcLLJITGetMainJITDylib(jit), thread_module);
  if (llvm_error) {
    native_error_from_llvm(error, MONAD_NATIVE_BUILD_ORC, NULL, llvm_error,
                           "could not add LLVM module to ORC");
    LLVMOrcDisposeLLJIT(jit);
    LLVMOrcDisposeThreadSafeContext(thread_context);
    monad_native_image_destroy(image);
    return false;
  }

  for (size_t i = 0; i < count; i++) {
    LLVMOrcExecutorAddress address = 0;
    llvm_error = LLVMOrcLLJITLookup(jit, &address, image->entries[i].name);
    if (llvm_error || !address) {
      if (llvm_error)
        native_error_from_llvm(error, MONAD_NATIVE_BUILD_ORC,
                               image->entries[i].source_name, llvm_error,
                               "ORC symbol lookup failed");
      else
        native_error_set(error, MONAD_NATIVE_BUILD_ORC,
                         image->entries[i].source_name,
                         "ORC returned a null native address");
      LLVMOrcDisposeLLJIT(jit);
      LLVMOrcDisposeThreadSafeContext(thread_context);
      monad_native_image_destroy(image);
      return false;
    }
    image->entries[i].address = (void (*)(void))(uintptr_t)address;
  }
  for (size_t i = 0; i < image->import_count; i++)
    image->imports[i] = monad_compilation_unit_take_i64_import(unit, i);
  for (size_t i = 0; i < image->count; i++)
    image->entries[i].source_name = NULL;
  image->jit = jit;
  image->thread_context = thread_context;
  *output = image;
  return true;
}

size_t monad_native_image_count(const MonadNativeImage *image) {
  return image ? image->count : 0;
}

const char *monad_native_image_name(const MonadNativeImage *image, size_t i) {
  return image && i < image->count ? image->entries[i].name : NULL;
}

const char *monad_native_image_docstring(const MonadNativeImage *image,
                                         size_t i) {
  return image && i < image->count ? image->entries[i].docstring : NULL;
}

const monad_abi_signature_t *
monad_native_image_signature(const MonadNativeImage *image, size_t i) {
  return image && i < image->count ? &image->entries[i].signature : NULL;
}

uint64_t monad_native_image_qtt_fingerprint(const MonadNativeImage *image,
                                            size_t i) {
  return image && i < image->count ? image->entries[i].qtt_fingerprint : 0;
}

void (*monad_native_image_address(const MonadNativeImage *image,
                                  size_t i))(void) {
  return image && i < image->count ? image->entries[i].address : NULL;
}

void monad_native_image_destroy(void *opaque) {
  MonadNativeImage *image = opaque;
  if (!image)
    return;
  if (image->jit)
    dispose_llvm_error(LLVMOrcDisposeLLJIT(image->jit));
  if (image->thread_context)
    LLVMOrcDisposeThreadSafeContext(image->thread_context);
  if (image->entries)
    for (size_t i = 0; i < image->count; i++) {
      free(image->entries[i].name);
      free(image->entries[i].docstring);
      free(image->entries[i].parameters);
    }
  free(image->entries);
  if (image->imports)
    for (size_t i = 0; i < image->import_count; i++)
      monad_native_import_release(image->imports[i]);
  free(image->imports);
  free(image);
}
