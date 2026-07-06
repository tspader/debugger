#ifndef WID_H
#define WID_H

#include "sp.h"
#include "intern/intern.h"

typedef u32 wid_t;  // 0 is invalid

typedef enum {
  WID_LOCAL,
  WID_EXPR,
  WID_OBJECT,
  WID_MEMBER,
  WID_INDEX,
  WID_DEREF,
} wid_kind_t;

typedef struct wid_table_t wid_table_t;

wid_table_t* wid_table_new(sp_mem_t mem, sp_intern_t* intern);
wid_t        wid_local(wid_table_t* t, sp_str_t name);
wid_t        wid_expr(wid_table_t* t, sp_str_t expr);
wid_t        wid_object(wid_table_t* t, u64 addr, sp_str_t type);
wid_t        wid_child(wid_table_t* t, wid_t parent, wid_kind_t kind, u64 index, sp_str_t name);
wid_kind_t   wid_kind(wid_table_t* t, wid_t id);
wid_t        wid_parent(wid_table_t* t, wid_t id);
u64          wid_index(wid_table_t* t, wid_t id);
sp_str_t     wid_name(wid_table_t* t, wid_t id);
sp_str_t     wid_display(wid_table_t* t, wid_t id);

#endif
