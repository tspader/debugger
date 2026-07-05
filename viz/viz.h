// Guest-side API for dbg visualizers. Modules are freestanding wasm32 sp
// programs; sp.h provides memory (linear-memory grow), strings, and fmt:
//   clang --target=wasm32 -nostdlib -fno-builtin -O2 -Wl,--no-entry -I $SP -o foo.wasm foo.c
//
// A visualizer module exports:
//   s32       viz_match(viz_type_t type)  — nonzero if this module handles the type
//   const c8* viz_summary(viz_val_t val)  — one-line summary, or 0 to decline
// and, optionally, to expand a value into rows:
//   s64 viz_count(viz_val_t val)                                — total rows; < 0 to decline
//   u32 viz_rows(viz_val_t val, u64 first, u32 count, viz_row_t* out)
//                                                               — fill rows [first, first + count)
// The host virtualizes expansion: viz_count runs once per stop, and viz_rows
// runs only for the index window scrolled into view. Rows are values, not
// strings; the host renders each row through its normal dispatch, so element
// summaries, nested expansion, and raw fallback all compose.
#ifndef VIZ_H
#define VIZ_H

#include "sp.h"

// Handles to debuggee values and types, owned by the host. Valid for the
// duration of the stop that produced them.
typedef u32 viz_val_t;
typedef u32 viz_type_t;

// Keep in sync with bk_type_kind_t in src/bk.h.
typedef enum {
  VIZ_KIND_OTHER,
  VIZ_KIND_INT,
  VIZ_KIND_FLOAT,
  VIZ_KIND_PTR,
  VIZ_KIND_ARRAY,
  VIZ_KIND_STRUCT,
  VIZ_KIND_ENUM,
} viz_kind_t;

// One expansion row: a child value plus an optional label. A zero name lets
// the host label the row "[index]".
typedef struct {
  viz_val_t val;
  const c8* name;
} viz_row_t;

#define VIZ_IMPORT(name) __attribute__((import_module("env"), import_name(#name)))
#define VIZ_EXPORT(name) __attribute__((export_name(#name), visibility("default")))

// Static type of a value; 0 if unknown.
VIZ_IMPORT(viz_val_type) viz_type_t viz_val_type(viz_val_t val);
VIZ_IMPORT(viz_type_kind) viz_kind_t viz_type_kind(viz_type_t type);
// Pointee or array element type; 0 for anything else.
VIZ_IMPORT(viz_type_elem) viz_type_t viz_type_elem(viz_type_t type);
// Size in bytes; 0 if unknown.
VIZ_IMPORT(viz_type_size) u32 viz_type_size(viz_type_t type);
// Display name; returns the full length, writes up to cap - 1 bytes plus NUL.
VIZ_IMPORT(viz_type_name) u32 viz_type_name(viz_type_t type, c8* buf, u32 cap);
// Debuggee type by name; 0 if not found. The one place a name is the key.
VIZ_IMPORT(viz_type_find) viz_type_t viz_type_find(const c8* name);
// Typed view of debuggee memory; the handle behaves like any other value.
VIZ_IMPORT(viz_val_at) viz_val_t viz_val_at(u64 addr, viz_type_t type);
// One-line summary of a value through the host's visualizer dispatch,
// falling back to the debugger's own rendering; returns the full length,
// writes up to cap - 1 bytes plus NUL, 0 on failure. Modules already on the
// call stack are skipped by dispatch, so recursion is bounded and per-call
// arenas stay valid.
VIZ_IMPORT(viz_val_summary) u32 viz_val_summary(viz_val_t val, c8* buf, u32 cap);
// Child of a struct value by member name; 0 if no such member.
VIZ_IMPORT(viz_member) viz_val_t viz_member(viz_val_t val, const c8* name);
// Value as an unsigned integer; pointers yield the pointee address.
VIZ_IMPORT(viz_uint) u64 viz_uint(viz_val_t val);
// Read debuggee memory; returns bytes read.
VIZ_IMPORT(viz_read) u32 viz_read(u64 addr, void* buf, u32 len);
VIZ_IMPORT(viz_log) void viz_log(const c8* msg);

// Per-call allocator; cleared on each top-level call, so allocations
// (including the returned summary) live until the module is next entered.
static sp_mem_t viz_mem_begin(void) {
  static sp_mem_arena_t* arena = SP_NULLPTR;
  if (!arena) {
    arena = sp_mem_arena_new(sp_mem_heap_as_allocator(sp_mem_heap_new()));
  }
  sp_mem_arena_clear(arena);
  return sp_mem_arena_as_allocator(arena);
}

static bool viz_type_is(viz_type_t type, const c8* name) {
  c8 buf [256];
  u32 len = viz_type_name(type, buf, sizeof(buf));
  if (!len || len + 1 > sizeof(buf)) return false;
  return sp_cstr_equal(buf, name);
}

static sp_str_t viz_type_name_str(viz_type_t type, sp_mem_t mem) {
  u32 cap = 64;
  while (cap <= 4096) {
    c8* buf = sp_alloc_n(mem, c8, cap);
    u32 len = viz_type_name(type, buf, cap);
    if (!len) return sp_zero_s(sp_str_t);
    if (len + 1 <= cap) return sp_str(buf, len);
    cap *= 2;
  }
  return sp_zero_s(sp_str_t);
}

static sp_str_t viz_summary_str(viz_val_t val, sp_mem_t mem) {
  u32 cap = 64;
  while (cap <= 4096) {
    c8* buf = sp_alloc_n(mem, c8, cap);
    u32 len = viz_val_summary(val, buf, cap);
    if (!len) return sp_zero_s(sp_str_t);
    if (len + 1 <= cap) return sp_str(buf, len);
    cap *= 2;
  }
  return sp_zero_s(sp_str_t);
}

#endif
