/// hir_c_monad_shared_caller.c — C ABI differential oracle for two HIR frontends
//// Defined-input execution of native O0 and O2 objects
#include <stdint.h>
#include <stdio.h>
extern int64_t c_pick(int64_t,int64_t);
extern int64_t mdfn_monad_pick(int64_t,int64_t);
extern int64_t mdfn_swap_iter(int64_t,int64_t,int64_t);
extern int64_t mdfn_safe_quotient(int64_t);
static int64_t reference_pick(int64_t x,int64_t y) {
  return x<y?x+y:x-y;
}
int main(void) {
  unsigned long long cases=0;
  for(int64_t x=-23;x<=23;x++)for(int64_t y=-17;y<=17;y++) {
    int64_t expected=reference_pick(x,y);
    if(mdfn_safe_quotient(x)!=(x==0?17:100/x))return 3;
    if(c_pick(x,y)!=expected||mdfn_monad_pick(x,y)!=expected) {
      fprintf(stderr,"C/Monad shared HIR mismatch: %lld %lld\n",
              (long long)x,(long long)y);
      return 1;
    }
    for(int64_t n=0;n<14;n++) {
      int64_t expected_swap=(n&1)?y-x:x-y;
      if(mdfn_swap_iter(x,y,n)!=expected_swap) {
        fprintf(stderr,"loop-carried PHI mismatch: %lld %lld %lld\n",
                (long long)x,(long long)y,(long long)n);
        return 2;
      }
      cases++;
    }
  }
  printf("C/Monad shared HIR O0/O2: %llu differential cases OK\n",cases);
  return 0;
}
