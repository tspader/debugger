#define SP_IMPLEMENTATION
#include "viz.h"

// sp_da(T) erases to T*, so there is no type to match on; this module never
// auto-matches and only runs on values explicitly marked with it. The
// stb-style header sits before the data pointer; its size and the element
// stride come from the debuggee's own debug info.

#define SP_DA_VIZ_MAX_ELEMS 4

typedef struct {
  u64 data;
  u64 size;
  viz_type_t elem;
  u32 stride;
} sp_da_viz_t;

static bool sp_da_viz_open(viz_val_t val, sp_da_viz_t* da) {
  viz_type_t type = viz_val_type(val);
  if (viz_type_kind(type) != VIZ_KIND_PTR) return false;

  da->elem = viz_type_elem(type);
  da->stride = viz_type_size(da->elem);
  if (!da->elem || !da->stride) return false;

  u32 header = viz_type_size(viz_type_find("sp_da_header_t"));
  if (!header) return false;

  da->data = viz_uint(val);
  if (!da->data) return false;

  u64 counts [2] = sp_zero;
  if (viz_read(da->data - header, counts, sizeof(counts)) != sizeof(counts)) return false;
  da->size = counts[0];
  u64 capacity = counts[1];
  return da->size <= capacity;
}

VIZ_EXPORT(viz_match)
s32 viz_match(viz_type_t type) {
  sp_unused(type);
  return 0;
}

VIZ_EXPORT(viz_summary)
const c8* viz_summary(viz_val_t val) {
  if (viz_type_kind(viz_val_type(val)) != VIZ_KIND_PTR) return SP_NULLPTR;
  if (!viz_uint(val)) return "null";

  sp_da_viz_t da;
  if (!sp_da_viz_open(val, &da)) return SP_NULLPTR;

  sp_mem_t mem = viz_mem_begin();
  sp_io_dyn_mem_writer_t out;
  sp_io_dyn_mem_writer_init(mem, &out);
  sp_fmt_io(&out.base, "[{}] {{", sp_fmt_uint(da.size));

  u64 take = sp_min(da.size, SP_DA_VIZ_MAX_ELEMS);
  sp_for(it, take) {
    if (it) {
      sp_io_write_cstr(&out.base, ", ", SP_NULLPTR);
    }
    sp_str_t summary = viz_summary_str(viz_val_at(da.data + it * da.stride, da.elem), mem);
    sp_io_write_str(&out.base, sp_str_empty(summary) ? sp_str_lit("?") : summary, SP_NULLPTR);
  }
  if (take < da.size) {
    sp_io_write_cstr(&out.base, ", ...", SP_NULLPTR);
  }
  sp_io_write_c8(&out.base, '}');
  return sp_io_dyn_mem_writer_as_cstr(&out);
}

VIZ_EXPORT(viz_count)
s64 viz_count(viz_val_t val) {
  sp_da_viz_t da;
  if (!sp_da_viz_open(val, &da)) return -1;
  return (s64)da.size;
}

VIZ_EXPORT(viz_rows)
u32 viz_rows(viz_val_t val, u64 first, u32 count, viz_row_t* out) {
  sp_da_viz_t da;
  if (!sp_da_viz_open(val, &da)) return 0;

  u32 filled = 0;
  sp_for(it, count) {
    u64 index = first + it;
    if (index >= da.size) break;
    out[filled++] = (viz_row_t){ .val = viz_val_at(da.data + index * da.stride, da.elem) };
  }
  return filled;
}
