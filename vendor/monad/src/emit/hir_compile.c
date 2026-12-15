/// hir_compile.c — module-wide optimized HIR to native object transaction
//// Implementation
#include "hir.h"
#include "objbuf.h"
#include "a64_object.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool fail(char *err,size_t cap,const char *s){
  if(err&&cap)snprintf(err,cap,"%s",s);
  return false;
}
bool hir_module_optimize_context(hir_module_t *m,int level,
                                 ir_opt_context_t *ctx,char *err,size_t cap) {
  if(!ctx)return fail(err,cap,"null HIR optimizer context");
  if(level<0||level>3)return fail(err,cap,"invalid HIR optimization level");
  if(!hir_module_verify(m,err,cap))return false;
  hir_module_t updated={0};
  if(!hir_module_clone(m,&updated,err,cap))return false;
  ir_inline_callee_t *registry=calloc(m->count?m->count:1,sizeof(*registry));
  if(!registry){hir_module_free(&updated);return fail(err,cap,"HIR inliner allocation failed");}
  for(size_t i=0;i<m->count;i++){
    registry[i].name=m->definitions[i].name;
    registry[i].func=&m->definitions[i].body;
  }
  const ir_inline_callee_t *old_callees=ctx->inline_callees;
  size_t old_count=ctx->inline_callee_count;
  ir_opt_context_set_inline_callees(ctx,registry,m->count);
  bool ok=true;
  for(size_t i=0;i<updated.count;i++) {
    if(!ir_optimize_in_context(ctx,&updated.definitions[i].body,NULL,level)){
      if(err&&cap)snprintf(err,cap,"HIR optimizer failed at '%s'",updated.definitions[i].name);
      ok=false;break;
    }
  }
  ir_opt_context_set_inline_callees(ctx,old_callees,old_count);
  free(registry);
  if(ok)ok=hir_module_verify(&updated,err,cap);
  if(ok){
    hir_module_t old=*m;*m=updated;
    hir_module_free(&old);
  } else hir_module_free(&updated);
  return ok;
}
bool hir_module_optimize(hir_module_t *m,int level,char *err,size_t cap) {
  ir_opt_context_t local;
  ir_opt_context_init(&local);
  return hir_module_optimize_context(m,level,&local,err,cap);
}
bool hir_module_emit_object(const hir_module_t *m,
                            const native_target_info_t *target,
                            const char *path,char *err,size_t cap) {
  if(!hir_module_verify(m,err,cap))return false;
  if(!m->entry_name||!path||!*path||!target)
    return fail(err,cap,"HIR native emission requires entry, target and path");
  if(target->target==NATIVE_TARGET_AARCH64) {
    if(strcmp(target->object_format,"elf")!=0||target->abi!=NATIVE_ABI_AAPCS)
      return fail(err,cap,"HIR AArch64 requires ELF and AAPCS64 ABI");
    return hir_a64_emit_elf(m,path,err,cap);
  }
  if(target->target!=NATIVE_TARGET_X86_64)
    return fail(err,cap,"HIR module object emission: target encoder not available");
  const hir_func_t *entry=hir_module_find(m,m->entry_name);
  if(!entry)return fail(err,cap,"HIR entry missing");
  /* Preserve the upstream call ABI: helpers are provided as one contiguous
   * array but their bodies are borrowed, never transferred to the emitter. */
  size_t helpers=m->count-1;
  ir_func_t *bodies=calloc(helpers?helpers:1,sizeof(*bodies));
  const char **names=calloc(helpers?helpers:1,sizeof(*names));
  if(!bodies||!names){free(bodies);free(names);return fail(err,cap,"HIR bundle allocation failed");}
  size_t out=0;
  for(size_t i=0;i<m->count;i++){
    if(strcmp(m->definitions[i].name,m->entry_name)==0)continue;
    bodies[out]=m->definitions[i].body;
    names[out++]=m->definitions[i].name;
  }
  bool ok=false;
  if(!strcmp(target->object_format,"elf"))
    ok=native_emit_elf64_object_from_ir_set(entry,bodies,names,helpers,target,
                                         path,m->entry_name,false,err,cap);
  else if(!strcmp(target->object_format,"coff"))
    ok=native_emit_coff_x64_object_from_ir_set(entry,bodies,names,helpers,target,
                                             path,m->entry_name,false,err,cap);
  else if(!strcmp(target->object_format,"macho"))
    ok=native_emit_macho_x64_object_from_ir_set(entry,bodies,names,helpers,target,
                                              path,m->entry_name,false,err,cap);
  else ok=fail(err,cap,"unsupported HIR native object format");
  free(bodies);free(names);
  return ok;
}
