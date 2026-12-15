/// test_emit_hir.c — HIR multi-function, SSA transport and atomic cache contracts
//// Implementation
#include "hir.h"
#include "hir_sha256.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define ENSURE(cond,msg) do { if(!(cond)){fprintf(stderr,"HIR: %s at %d (%s)\n",msg,__LINE__,err);goto fail;} }while(0)
static hir_inst_t inst(hir_op_t op) {
  hir_inst_t x={0};x.op=op;x.dst=x.a=x.b=x.c=x.d=x.e=x.f=-1;return x;
}
static bool build(hir_func_t *f,const char *callee,int64_t value) {
  hir_inst_t k=inst(HIR_CONST_I64);k.imm=value;
  int v=ir_emit(f,k);
  if(v<0)return false;
  if(callee){
    hir_inst_t call=inst(HIR_CALL);call.symbol=callee;call.imm=0;
    if(ir_emit(f,call)<0)return false;
  }
  hir_inst_t r=inst(HIR_RET);r.a=v;
  if(ir_emit(f,r)<-1)return false;
  char err[256]={0};
  return ir_verify(f,err,sizeof(err));
}
static bool get_bytes(const hir_module_t *m,unsigned char **data,size_t *length) {
  FILE *f=tmpfile();
  if(!f)return false;
  char err[256]={0};
  if(!hir_module_write(f,m,err,sizeof(err))){fclose(f);return false;}
  long len=ftell(f);
  if(len<0||fseek(f,0,SEEK_SET)!=0){fclose(f);return false;}
  unsigned char *p=malloc((size_t)len? (size_t)len:1);
  if(!p){fclose(f);return false;}
  bool ok=fread(p,1,(size_t)len,f)==(size_t)len;
  fclose(f);
  if(!ok){free(p);return false;}
  *data=p;*length=(size_t)len;return true;
}
static bool import(const unsigned char *data,size_t len,hir_module_t *result){
  FILE *f=tmpfile();
  if(!f)return false;
  bool ok=(fwrite(data,1,len,f)==len && fseek(f,0,SEEK_SET)==0);
  char err[256]={0};
  if(ok)ok=hir_module_read(f,result,err,sizeof(err));
  fclose(f);return ok;
}
static bool hex_matches(const unsigned char digest[32],const char *hex) {
  static const char table[]="0123456789abcdef";
  for(size_t i=0;i<32;i++)
    if(table[digest[i]>>4]!=hex[2*i]||table[digest[i]&15]!=hex[2*i+1])return false;
  return true;
}
int main(void) {
  char err[512]={0};
  hir_func_t a={0},b={0};
  hir_module_t m={0},reverse={0},loaded={0},clone={0};
  hir_callgraph_t graph={0};
  unsigned char digest[32];
  unsigned char *left=NULL,*right=NULL,*corrupt=NULL;
  size_t ll=0,rl=0;
  char cache_path[]="/tmp/monad-hir-XXXXXX";
  int cachefd=-1,rc=1;
  void *cached=NULL;
  size_t cached_len=0;
  FILE *cf=NULL;
  hir_sha256("abc",3,digest);
  ENSURE(hex_matches(digest,"ba7816bf8f01cfea414140de5dae2223"
                            "b00361a396177a9cb410ff61f20015ad"),"SHA256 abc vector");
  hir_sha256("",0,digest);
  ENSURE(hex_matches(digest,"e3b0c44298fc1c149afbf4c8996fb924"
                            "27ae41e4649b934ca495991b7852b855"),"SHA256 empty vector");
  ENSURE(build(&a,"worker",42)&&build(&b,"main",7),"build call fixtures");
  ENSURE(hir_module_add(&m,"main",&a,err,sizeof(err)),"add main");
  ENSURE(hir_module_add(&m,"worker",&b,err,sizeof(err)),"add worker");
  ENSURE(hir_module_set_entry(&m,"main",err,sizeof(err)),"set entry");
  ENSURE(!hir_module_add(&m,"main",&a,err,sizeof(err)),"reject duplicate");
  ENSURE(m.count==2,"failure atomic duplicate");
  ENSURE(hir_module_add(&reverse,"worker",&b,err,sizeof(err)),"reverse worker");
  ENSURE(hir_module_add(&reverse,"main",&a,err,sizeof(err)),"reverse main");
  ENSURE(hir_module_set_entry(&reverse,"main",err,sizeof(err)),"reverse entry");
  ENSURE(get_bytes(&m,&left,&ll)&&get_bytes(&reverse,&right,&rl),"serialize HIR");
  ENSURE(ll==rl&&!memcmp(left,right,ll),"canonical order independent of insertion");
  ENSURE(ll>56&&!memcmp(left,"MHIR",4),"MHIR v1 envelope");
  ENSURE(import(left,ll,&loaded),"verified multi-function import");
  ENSURE(loaded.count==2&&loaded.entry_name&&!strcmp(loaded.entry_name,"main"),"entry and count");
  ENSURE(hir_module_find(&loaded,"worker")&&hir_module_find(&loaded,"main"),"both functions imported");
  ENSURE(hir_module_clone(&loaded,&clone,err,sizeof(err)),"deep module clone");
  ENSURE(hir_callgraph_build(&m,&graph,err,sizeof(err)),"call graph build");
  ENSURE(graph.count==2&&graph.edges[1]&&graph.edges[2],"mutual recursion edges");
  size_t components[2]={SIZE_MAX,SIZE_MAX},groups=0;
  ENSURE(hir_callgraph_scc(&graph,components,&groups)&&groups==1,"recursive SCC");
  unsigned char reachable[2]={0};
  ENSURE(hir_callgraph_reachable(&graph,0,reachable)==2,"entry reachability");

  for(size_t cut=0;cut<ll;cut++){
    hir_module_t bad={0};
    bool accepted=import(left,cut,&bad);
    hir_module_free(&bad);
    ENSURE(!accepted,"reject every truncated stream");
  }
  corrupt=malloc(ll+1);
  ENSURE(corrupt,"corruption buffer");
  memcpy(corrupt,left,ll);corrupt[ll]=0xFF;
  hir_module_t bad={0};
  ENSURE(!import(corrupt,ll+1,&bad),"reject trailing bytes");
  hir_module_free(&bad);
  for(size_t byte=0;byte<ll;byte++){
    memcpy(corrupt,left,ll);corrupt[byte]^=0x80;
    ENSURE(!import(corrupt,ll,&bad),"reject every single byte tampering");
    hir_module_free(&bad);
  }
  free(corrupt);
  corrupt=NULL;

  hir_cache_policy_t policy={"compiler-cycle-03","x86_64-unknown-linux-gnu","O3;strict-fp;sysv"};
  unsigned char key[32],wrong_key[32];
  ENSURE(hir_cache_key(&m,&policy,key,err,sizeof(err)),"cache key");
  ENSURE(hir_cache_key(&reverse,&policy,wrong_key,err,sizeof(err))&&
         !memcmp(key,wrong_key,32),"cache key independent of input order");
  policy.target_triple="aarch64-unknown-linux-gnu";
  ENSURE(hir_cache_key(&m,&policy,wrong_key,err,sizeof(err))&&
         memcmp(key,wrong_key,32),"target segregates cache");
  cachefd=mkstemp(cache_path);ENSURE(cachefd>=0,"cache temp path");
  close(cachefd);cachefd=-1;
  ENSURE(hir_cache_store(cache_path,key,left,ll,err,sizeof(err)),"atomic cache store");
  ENSURE(hir_cache_load(cache_path,key,&cached,&cached_len,err,sizeof(err)),"validated cache hit");
  ENSURE(cached_len==ll&&!memcmp(cached,left,ll),"cache integrity");
  free(cached);cached=NULL;
  ENSURE(!hir_cache_load(cache_path,wrong_key,&cached,&cached_len,err,sizeof(err)),
         "target mismatch invalidates cache");
  cf=fopen(cache_path,"r+b");
  ENSURE(cf,"open cache tamper");
  ENSURE(fseek(cf,-1,SEEK_END)==0,"seek tamper");
  ENSURE(fputc(left[ll-1] ^ 0x80,cf)!=EOF,"tamper cache");
  fclose(cf);cf=NULL;
  ENSURE(!hir_cache_load(cache_path,key,&cached,&cached_len,err,sizeof(err)),
         "modified cache bytes rejected");

  printf("emit HIR: %zu-byte canonical MHIR, %zu truncations, %zu bit flips, call graph, SHA256, cache passed\n",ll,ll,ll);
  rc=0;
  goto done;
fail:
  /* All owned buffers and functions are torn down even on early failures. */
done:
  if(cachefd>=0)close(cachefd);
  if(cf)fclose(cf);
  unlink(cache_path);
  free(left);free(right);free(corrupt);free(cached);
  hir_module_free(&m);hir_module_free(&reverse);hir_module_free(&loaded);
  hir_module_free(&clone);ir_func_free(&a);ir_func_free(&b);
  hir_callgraph_free(&graph);
  return rc;
}
