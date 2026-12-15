/// jit_wx.h — W^X JIT image construction and symbol resolution
//// Public contract
/* Public W^X executable-image core; implementation lives in jit_wx.c. */
#ifndef MONADC_EMIT_JIT_WX_H
#define MONADC_EMIT_JIT_WX_H

#include "objbuf.h"
#include "native.h"
#include "objbuf.h"

#include <stdbool.h>
#include <stddef.h>

/* Allocate RW memory suitable for later RX promotion (W^X discipline). */
void *native_jit_alloc(size_t size);
void *native_jit_alloc_data(size_t size);

/* Seal an image: code becomes RX, data pool stays RW. */
bool native_jit_seal(void *memory, size_t size);

/* Release a jit image (both mappings). */
void native_jit_image_free(native_jit_image_t *image);

/* Resolve a symbol: defined by the image's defs, else dlsym. */
void *native_jit_symbol(unsigned char *base, const x64_obj_symbol_def_t *defs,
                        size_t def_count, const char *name);

/* External resolution (dlsym; the ORC hook is a monadc deviation). */
void *native_jit_resolve_external(const char *name);

#endif
