/// test_emit_hir_native.c — verified HIR bundle -> native relocatable object
//// Implementation
#include "hir.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static hir_inst_t op(hir_op_t code) {
  hir_inst_t in={0};
  in.op=code;in.dst=in.a=in.b=in.c=in.d=in.e=in.f=-1;
  return in;
}
int main(void) {
  char err[512]={0};
  hir_func_t entry={0},worker={0};
  hir_module_t module={0};
  int exit_code=1;
  hir_inst_t constant=op(HIR_CONST_I64);constant.imm=42;
  int answer=ir_emit(&worker,constant);
  hir_inst_t ret=op(HIR_RET);ret.a=answer;
  if(answer<0||ir_emit(&worker,ret)<-1)goto done;
  hir_inst_t call=op(HIR_CALL);call.symbol="mdfn_worker";call.imm=0;
  int result=ir_emit(&entry,call);
  ret=op(HIR_RET);ret.a=result;
  if(result<0||ir_emit(&entry,ret)<-1)goto done;
  if(!hir_module_add(&module,"worker",&worker,err,sizeof(err))||
     !hir_module_add(&module,"hir_entry",&entry,err,sizeof(err))||
     !hir_module_set_entry(&module,"hir_entry",err,sizeof(err)))goto done;
  unsigned char before[32],after[32];
  if(!hir_module_digest(&module,before,err,sizeof(err)))goto done;
  native_target_request_t req={
    .host_triple="x86_64-unknown-linux-gnu",
    .native_backend=NATIVE_BACKEND_X86_64,
    .native_abi=NATIVE_ABI_SYSV
  };
  native_target_info_t target={0};
  if(!native_target_info_init(&target,&req))goto done;
  if(!hir_module_emit_object(&module,&target,"build/hir_entry.o",err,sizeof(err)))goto done;
  if(!hir_module_digest(&module,after,err,sizeof(err))||memcmp(before,after,32)){
    fprintf(stderr,"HIR object emission mutated source module\n");goto done;
  }
  FILE *f=fopen("build/hir_entry.o","rb");
  if(!f)goto done;
  unsigned char elf[4];
  bool object=fread(elf,1,4,f)==4&&memcmp(elf,"\177ELF",4)==0;
  fclose(f);
  if(!object){fprintf(stderr,"HIR object output is not ELF\n");goto done;}
  if(!hir_module_optimize(&module,2,err,sizeof(err)))goto done;
  if(!hir_module_verify(&module,err,sizeof(err)))goto done;
  if(!hir_module_emit_object(&module,&target,"build/hir_entry_optimized.o",err,sizeof(err)))goto done;
  printf("emit HIR native: multi-function HIR -> optimized HIR -> x86-64 ELF objects passed\n");
  exit_code=0;
done:
  if(exit_code)fprintf(stderr,"emit HIR native: failed: %s\n",err);
  hir_module_free(&module);
  ir_func_free(&entry);ir_func_free(&worker);
  return exit_code;
}
