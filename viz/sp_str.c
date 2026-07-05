#include "viz.h"

// sp_str_t is a ptr + len string with no null terminator.

#define SP_STR_VIZ_MAX 48

VIZ_EXPORT(viz_match)
s32 viz_match(const c8* type) {
  return viz_streq(type, "sp_str_t");
}

VIZ_EXPORT(viz_summary)
const c8* viz_summary(viz_val_t val) {
  u64 data = viz_uint(viz_member(val, "data"));
  u32 len = (u32)viz_uint(viz_member(val, "len"));
  if (!data) return "null";

  u32 take = len > SP_STR_VIZ_MAX ? SP_STR_VIZ_MAX : len;
  c8 bytes [SP_STR_VIZ_MAX];
  if (viz_read(data, bytes, take) != take) return 0;

  static c8 buf [SP_STR_VIZ_MAX + 8];
  u32 at = 0;
  buf[at++] = '"';
  for (u32 it = 0; it < take; it++) {
    c8 c = bytes[it];
    buf[at++] = (c >= 0x20 && c <= 0x7e) ? c : '.';
  }
  buf[at++] = '"';
  if (take < len) {
    buf[at++] = '.';
    buf[at++] = '.';
    buf[at++] = '.';
  }
  buf[at] = 0;
  return buf;
}
