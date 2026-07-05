#ifndef VIZ_HOST_H
#define VIZ_HOST_H

#include "sp.h"
#include "bk.h"

// Runs user-authored visualizers as WASM modules. A module exports
// viz_match(type) and viz_summary(val); the host exposes value access
// (viz_member/viz_uint/viz_read/viz_log) as native imports backed by bk.

typedef struct viz_t viz_t;

viz_t* viz_new(sp_mem_t mem);
bool   viz_load(viz_t* viz, sp_str_t path);
u32    viz_num_modules(viz_t* viz);
bool   viz_summarize(viz_t* viz, bk_t* bk, bk_val_t val, const c8* type, sp_mem_t mem, sp_str_t* out);

#endif
