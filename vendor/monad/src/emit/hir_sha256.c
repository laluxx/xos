/// hir_sha256.c — SHA-256 (FIPS 180-4) streaming implementation
//// Implementation
#include "hir_sha256.h"
#include <string.h>
static const uint32_t k[64] = {
  0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
  0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
  0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
  0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
  0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
  0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
  0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
  0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};
static uint32_t ror(uint32_t x, unsigned n) { return (x >> n) | (x << (32u - n)); }
static uint32_t be32(const unsigned char *p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static void put32(unsigned char *p, uint32_t x) {
  p[0]=(unsigned char)(x>>24); p[1]=(unsigned char)(x>>16);
  p[2]=(unsigned char)(x>>8); p[3]=(unsigned char)x;
}
static void compress(hir_sha256_state_t *s, const unsigned char *p) {
  uint32_t w[64];
  for (unsigned i=0;i<16;i++) w[i]=be32(p+4*i);
  for (unsigned i=16;i<64;i++) {
    uint32_t a=w[i-15], b=w[i-2];
    w[i]=w[i-16]+(ror(a,7)^ror(a,18)^(a>>3))+w[i-7]+(ror(b,17)^ror(b,19)^(b>>10));
  }
  uint32_t a=s->h[0],b=s->h[1],c=s->h[2],d=s->h[3],e=s->h[4],f=s->h[5],g=s->h[6],h=s->h[7];
  for (unsigned i=0;i<64;i++) {
    uint32_t s1=ror(e,6)^ror(e,11)^ror(e,25);
    uint32_t choice=(e&f)^(~e&g);
    uint32_t t1=h+s1+choice+k[i]+w[i];
    uint32_t s0=ror(a,2)^ror(a,13)^ror(a,22);
    uint32_t majority=(a&b)^(a&c)^(b&c);
    uint32_t t2=s0+majority;
    h=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;
  }
  s->h[0]+=a;s->h[1]+=b;s->h[2]+=c;s->h[3]+=d;
  s->h[4]+=e;s->h[5]+=f;s->h[6]+=g;s->h[7]+=h;
}
void hir_sha256_init(hir_sha256_state_t *s) {
  static const uint32_t iv[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
    0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
  memset(s,0,sizeof(*s)); memcpy(s->h,iv,sizeof(iv));
}
void hir_sha256_update(hir_sha256_state_t *s, const void *data, size_t len) {
  const unsigned char *p=data;
  if (!len)return;
  s->total+=(uint64_t)len;
  while(len){
    size_t n=64-s->used;
    if(n>len)n=len;
    memcpy(s->block+s->used,p,n);s->used+=n;p+=n;len-=n;
    if(s->used==64){compress(s,s->block);s->used=0;}
  }
}
void hir_sha256_finish(hir_sha256_state_t *s, unsigned char out[32]) {
  uint64_t bits=s->total*8u;
  s->block[s->used++]=0x80;
  if(s->used>56){memset(s->block+s->used,0,64-s->used);compress(s,s->block);s->used=0;}
  memset(s->block+s->used,0,56-s->used);
  for(unsigned i=0;i<8;i++)s->block[56+i]=(unsigned char)(bits>>(56u-8u*i));
  compress(s,s->block);
  for(unsigned i=0;i<8;i++)put32(out+4*i,s->h[i]);
  memset(s,0,sizeof(*s));
}
void hir_sha256(const void *data,size_t len,unsigned char out[32]) {
  hir_sha256_state_t s; hir_sha256_init(&s);hir_sha256_update(&s,data,len);hir_sha256_finish(&s,out);
}
