// Guest-side API for dbg visualizers. Compile against wasm32 with no libc:
//   clang --target=wasm32 -nostdlib -O2 -Wl,--no-entry -o foo.wasm foo.c
//
// A visualizer module exports two symbols:
//   s32       viz_match(const c8* type)   — nonzero if this module handles the type
//   const c8* viz_summary(viz_val_t val)  — one-line summary, or 0 to decline
#ifndef VIZ_H
#define VIZ_H

typedef signed char s8;
typedef signed int s32;
typedef unsigned char u8;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef char c8;

// Handle to a value in the debuggee, owned by the host. Valid for the
// duration of the call that received it.
typedef u32 viz_val_t;

#define VIZ_IMPORT(name) __attribute__((import_module("env"), import_name(#name)))
#define VIZ_EXPORT(name) __attribute__((export_name(#name), visibility("default")))

// Child of a struct value by member name; 0 if no such member.
VIZ_IMPORT(viz_member) viz_val_t viz_member(viz_val_t val, const c8* name);
// Value as an unsigned integer; pointers yield the pointee address.
VIZ_IMPORT(viz_uint) u64 viz_uint(viz_val_t val);
// Read debuggee memory; returns bytes read.
VIZ_IMPORT(viz_read) u32 viz_read(u64 addr, void* buf, u32 len);
VIZ_IMPORT(viz_log) void viz_log(const c8* msg);

static s32 viz_streq(const c8* a, const c8* b) {
  while (*a && *a == *b) {
    a++;
    b++;
  }
  return *a == *b;
}

#endif
