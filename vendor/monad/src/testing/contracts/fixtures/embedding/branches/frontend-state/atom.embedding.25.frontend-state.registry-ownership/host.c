/*
:TEST-ID tests.embedding.frontend-state.registry-ownership
:TEST-CONTEXT dec.embedding.frontend-module-substates
:TEST-PURPOSE Prove registries stay state-owned while the nominal index grows.
:TEST-ATOM atom.embedding.25.frontend-state.registry-ownership
:TEST-EXPECT alternating states remain disjoint across diagnostic unwind
:TEST-MENU-PATH
embedding/branches/frontend-state/atom.embedding.25.frontend-state.registry-ownership
*/
#include "embed/frontend_transaction.h"

#include <assert.h>
#include <stdio.h>

int main(void) {
  MonadFrontendState *first = monad_frontend_state_create();
  MonadFrontendState *second = monad_frontend_state_create();
  assert(first && second);
  assert(monad_frontend_state_register_nominal(first, "Phoenix"));
  assert(monad_frontend_state_register_layout(first, "Point", "x"));
  assert(monad_frontend_state_add_feature(first, "VULKAN"));
  for (unsigned int i = 0; i < 257; i++) {
    char name[32];
    snprintf(name, sizeof(name), "GeneratedNominal%03u", i);
    assert(monad_frontend_state_register_nominal(first, name));
  }
  assert(monad_frontend_state_register_nominal(first, "GeneratedNominal128"));

  for (int i = 0; i < 32; i++) {
    assert(monad_frontend_state_has_nominal(first, "Phoenix"));
    assert(!monad_frontend_state_has_nominal(second, "Phoenix"));
    assert(monad_frontend_state_has_nominal(first, "GeneratedNominal000"));
    assert(monad_frontend_state_has_nominal(first, "GeneratedNominal128"));
    assert(monad_frontend_state_has_nominal(first, "GeneratedNominal256"));
    assert(!monad_frontend_state_has_nominal(second, "GeneratedNominal000"));
    assert(!monad_frontend_state_has_nominal(second, "GeneratedNominal128"));
    assert(!monad_frontend_state_has_nominal(second, "GeneratedNominal256"));
    assert(monad_frontend_state_has_layout_field(first, "Point", "x"));
    assert(!monad_frontend_state_has_layout_field(second, "Point", "x"));
    assert(monad_frontend_state_has_feature(first, "VULKAN"));
    assert(!monad_frontend_state_has_feature(second, "VULKAN"));
    MonadFrontendResult failed;
    assert(!monad_frontend_parse_in_state(
        first, "define bad :: Int -> Int\n  value -> [value\n", "bad.mon",
        &failed));
  }
  monad_frontend_state_destroy(first);
  monad_frontend_state_destroy(second);
  puts("frontend registries have deterministic owners");
  return 0;
}
