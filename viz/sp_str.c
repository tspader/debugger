#define SP_IMPLEMENTATION
#include "viz.h"

// sp_str_t is a ptr + len string with no null terminator.

#define SP_STR_VIZ_PREVIEW 48

VIZ_EXPORT(viz_match)
s32 viz_match(viz_type_t type) {
  if (viz_type_is(type, "sp_str_t")) return 1;
  // The host never dereferences on our behalf; take one level of indirection
  // explicitly.
  return viz_type_kind(type) == VIZ_KIND_PTR && viz_type_is(viz_type_elem(type), "sp_str_t");
}

VIZ_EXPORT(viz_summary)
const c8* viz_summary(viz_val_t val) {
  viz_type_t type = viz_val_type(val);
  if (viz_type_kind(type) == VIZ_KIND_PTR) {
    u64 addr = viz_uint(val);
    if (!addr) return "null";
    val = viz_val_at(addr, viz_type_elem(type));
    if (!val) return SP_NULLPTR;
  }

  u64 data = viz_uint(viz_member(val, "data"));
  u32 len = (u32)viz_uint(viz_member(val, "len"));
  if (!data) return "null";

  sp_mem_t mem = viz_mem_begin();

  u32 take = sp_min(len, SP_STR_VIZ_PREVIEW);
  c8* bytes = sp_alloc_n(mem, c8, take + 1);
  if (viz_read(data, bytes, take) != take) return SP_NULLPTR;

  sp_io_dyn_mem_writer_t out;
  sp_io_dyn_mem_writer_init(mem, &out);
  sp_io_write_c8(&out.base, '"');
  sp_for(it, take) {
    c8 c = bytes[it];
    sp_io_write_c8(&out.base, (c >= 0x20 && c <= 0x7e) ? c : '.');
  }
  sp_io_write_c8(&out.base, '"');
  if (take < len) {
    sp_io_write_cstr(&out.base, "...", SP_NULLPTR);
  }
  return sp_io_dyn_mem_writer_as_cstr(&out);
}
