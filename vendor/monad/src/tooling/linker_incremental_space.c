/*
 * Build integration unit for the Monad linker.
 *
 * The linker implementation intentionally lives under src/tooling/linker/.
 * The canonical build plans already discover the existing src/tooling C-source glob, so this thin
 * translation-unit bridge keeps linker source discovery declarative without
 * teaching each build frontend about linker internals.
 */
#include "linker/incremental_space.c"
