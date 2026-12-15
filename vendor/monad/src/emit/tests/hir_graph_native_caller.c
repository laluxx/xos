/// hir_graph_native_caller.c — execute HIR graph-lowered native objects
//// Native integration driver
#include <stdint.h>

extern int64_t hir_graph_entry(int64_t *scratch);
extern int64_t hir_qtt_artifact_entry(void);

int64_t mdfn_add(int64_t left, int64_t right) { return left + right; }

int64_t mdfn_ge(int64_t left, int64_t right) { return left >= right; }

int main(void) {
  int64_t scratch = 0;
  return hir_graph_entry(&scratch) == 7 && scratch == 7 &&
                 hir_qtt_artifact_entry() == 7
             ? 0
             : 1;
}
