#ifndef VIZ_HOST_H
#define VIZ_HOST_H

#include "sp.h"
#include "bk.h"

// Runs user-authored visualizers as WASM modules. A module exports
// viz_match(type)/viz_summary(val), plus optionally viz_count/viz_rows for
// expansion; the host exposes typed value and type access as native imports
// backed by bk. Dispatch matches on a value's own type — a module that
// handles indirection says so in viz_match. A lens (per-watch module name)
// bypasses matching for type-erased containers like sp_da.

typedef struct viz_t viz_t;

// One expansion row: a child value plus an optional label. name is empty
// when the module left labeling to the host (render as "[index]").
typedef struct {
  bk_val_t val;
  sp_str_t name;
} viz_row_t;

viz_t*   viz_new(sp_mem_t mem);
bool     viz_load(viz_t* viz, sp_str_t path);
u32      viz_num_modules(viz_t* viz);
sp_str_t viz_module_name(viz_t* viz, u32 index);

// One-line summary. The lens module is tried first (skipping viz_match);
// empty lens falls through to match dispatch.
bool viz_summarize(viz_t* viz, bk_t* bk, bk_val_t val, sp_str_t lens, sp_mem_t mem, sp_str_t* out);

// Expansion; count once per stop, rows only for the visible window.
bool viz_expand(viz_t* viz, bk_t* bk, bk_val_t val, sp_str_t lens, u64* out_count);
u32  viz_expand_rows(viz_t* viz, bk_t* bk, bk_val_t val, sp_str_t lens, u64 first, u32 count, viz_row_t* out, sp_mem_t mem);

#endif
