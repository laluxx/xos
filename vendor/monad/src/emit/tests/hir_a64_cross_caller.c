/// hir_a64_cross_caller.c — Linux AArch64 ABI and relocation acceptance caller
//// Executable when qemu-aarch64 or native AArch64 is available
#include <stdint.h>
extern int64_t arm_entry(int64_t, int64_t);
extern int64_t mdfn_external_bridge(int64_t, int64_t);
extern int64_t mdfn_eight_fold(int64_t, int64_t, int64_t, int64_t,
                                int64_t, int64_t, int64_t, int64_t);
extern int64_t mdfn_zero_local(void);
int64_t external_adjust(int64_t a,int64_t b) { return (a ^ b) + 5; }
static __attribute__((noreturn)) void end(int code) {
  register long x0 __asm__("x0")=code;
  register long x8 __asm__("x8")=93;
  __asm__ volatile("svc #0" : : "r"(x0),"r"(x8) : "memory");
  for(;;){}
}
__attribute__((noreturn)) void _start(void) {
  for(int64_t x=-12;x<=12;x++)for(int64_t y=-9;y<=9;y++) {
    int64_t wanted=(x+y)*3;
    if(wanted<0)wanted=-wanted;
    if(arm_entry(x,y)!=wanted)end(1);
    if(mdfn_external_bridge(x,y)!=(x^y)+5)end(2);
  }
  if(mdfn_eight_fold(1,2,3,4,5,6,7,8)!=36)end(3);
  if(mdfn_zero_local()!=0)end(4);
  end(0);
}
