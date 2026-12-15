/// hir_cache.c — host-independent keys and atomic validated artifact cache
//// Implementation
#include "hir.h"
#include "hir_sha256.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define HIR_CACHE_LIMIT (256u * 1024u * 1024u)
static const unsigned char magic[8]={'H','I','R','C','A','C','H',1};
static bool fail(char *e,size_t cap,const char *message) {
  if(e&&cap)snprintf(e,cap,"%s",message);
  return false;
}
static void put32(unsigned char *p,uint32_t v){
  for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(8*i));
}
static void put64(unsigned char *p,uint64_t v){
  for(unsigned i=0;i<8;i++)p[i]=(unsigned char)(v>>(8*i));
}
static uint32_t get32(const unsigned char *p){
  return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static uint64_t get64(const unsigned char *p){
  uint64_t v=0;for(unsigned i=0;i<8;i++)v|=(uint64_t)p[i]<<(8*i);return v;
}
static void hash_field(hir_sha256_state_t *s,const char *p) {
  size_t n=p?strlen(p):0;
  unsigned char len[8];put64(len,(uint64_t)n);
  hir_sha256_update(s,len,sizeof(len));
  if(n)hir_sha256_update(s,p,n);
}
bool hir_cache_key(const hir_module_t *m,const hir_cache_policy_t *policy,
                   unsigned char digest[32],char *err,size_t cap) {
  if(!policy||!digest)return fail(err,cap,"cache key requires policy and output");
  unsigned char module_hash[32];
  if(!hir_module_digest(m,module_hash,err,cap))return false;
  hir_sha256_state_t s;
  hir_sha256_init(&s);
  static const char domain[]="MONAD-HIR-ARTIFACT-KEY-v1";
  hir_sha256_update(&s,domain,sizeof(domain));
  hir_sha256_update(&s,module_hash,sizeof(module_hash));
  hash_field(&s,policy->compiler_revision);
  hash_field(&s,policy->target_triple);
  hash_field(&s,policy->compile_options);
  hir_sha256_finish(&s,digest);
  return true;
}
static bool exact_read(FILE *f,void *p,size_t n){return fread(p,1,n,f)==n;}
static bool exact_write(FILE *f,const void *p,size_t n){return fwrite(p,1,n,f)==n;}
/* POSIX atomic publication: never open the destination for direct writing,
 * and always unlink a failed transaction's private staging path. */
bool hir_cache_store(const char *path,const unsigned char key[32],
                     const void *artifact,size_t length,char *err,size_t cap) {
  if(!path||!*path||!key||(!artifact&&length)||length>HIR_CACHE_LIMIT)
    return fail(err,cap,"invalid HIR cache store request");
  size_t plen=strlen(path);
  if(plen>4096)return fail(err,cap,"HIR cache path too long");
  char *stage=malloc(plen+sizeof(".tmp.XXXXXX"));
  if(!stage)return fail(err,cap,"HIR cache path allocation failed");
  memcpy(stage,path,plen);
  memcpy(stage+plen,".tmp.XXXXXX",sizeof(".tmp.XXXXXX"));
  int fd=mkstemp(stage);
  if(fd<0){free(stage);return fail(err,cap,"cannot create private cache staging file");}
  bool ok=false;
  FILE *out=fdopen(fd,"wb");
  if(!out){close(fd);unlink(stage);free(stage);return fail(err,cap,"cannot open cache staging stream");}
  do {
    unsigned char header[84]={0};
    memcpy(header,magic,8);put32(header+8,1);
    put64(header+12,(uint64_t)length);
    memcpy(header+20,key,32);
    hir_sha256(artifact,length,header+52);
    if(!exact_write(out,header,sizeof(header))||
       (length&&!exact_write(out,artifact,length)))break;
    if(fflush(out)!=0||fsync(fd)!=0)break;
    if(fclose(out)!=0){out=NULL;break;}
    out=NULL;
    if(rename(stage,path)!=0)break;
    ok=true;
  }while(0);
  if(out)fclose(out);
  if(!ok)unlink(stage);
  free(stage);
  return ok?true:fail(err,cap,"HIR cache staging or publication failed");
}
bool hir_cache_load(const char *path,const unsigned char key[32],
                    void **artifact,size_t *length,char *err,size_t cap) {
  if(!path||!key||!artifact||!length||*artifact)
    return fail(err,cap,"invalid HIR cache load destination");
  int fd=open(path,O_RDONLY
#ifdef O_NOFOLLOW
       |O_NOFOLLOW
#endif
  );
  if(fd<0)return fail(err,cap,"HIR cache miss");
  struct stat st;
  if(fstat(fd,&st)!=0||!S_ISREG(st.st_mode)){
    close(fd);return fail(err,cap,"HIR cache is not a regular file");
  }
  FILE *in=fdopen(fd,"rb");
  if(!in){close(fd);return fail(err,cap,"HIR cache stream failed");}
  bool ok=false;
  void *payload=NULL;
  size_t size=0;
  do {
    unsigned char header[84];
    if(!exact_read(in,header,sizeof(header)))break;
    uint64_t n=get64(header+12);
    if(memcmp(header,magic,8)||get32(header+8)!=1||
       n>HIR_CACHE_LIMIT||memcmp(header+20,key,32))break;
    if(st.st_size<0||(uint64_t)st.st_size!=(uint64_t)sizeof(header)+n)break;
    size=(size_t)n;
    payload=malloc(size?size:1);
    if(!payload)break;
    if(size&&!exact_read(in,payload,size))break;
    unsigned char digest[32];
    hir_sha256(payload,size,digest);
    if(memcmp(header+52,digest,32))break;
    ok=true;
  }while(0);
  fclose(in);
  if(!ok){free(payload);return fail(err,cap,"HIR cache miss, stale key, or corrupted artifact");}
  *artifact=payload;*length=size;
  return true;
}
