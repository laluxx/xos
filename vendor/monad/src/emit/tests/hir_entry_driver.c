/// hir_entry_driver.c — external executable acceptance of an MHIR-generated object
//// Implementation
#include <stdint.h>
extern int64_t hir_entry(void);
int main(void) { return hir_entry() == 42 ? 0 : 1; }
