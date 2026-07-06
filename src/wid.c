#include "wid.h"

typedef struct {
  u32 parent;
  u32 kind;
  u64 index;
  const c8* name;
} wid_key_t;

_Static_assert(sizeof(wid_key_t) == 24, "wid_key_t must be padding-free");

typedef struct {
  wid_key_t key;
  sp_str_t name;
  sp_str_t display;
} wid_entry_t;

struct wid_table_t {
  sp_mem_t mem;
  sp_intern_t* intern;
  sp_da(wid_entry_t) entries;
  sp_ht(wid_key_t, wid_t) ids;
};

wid_table_t* wid_table_new(sp_mem_t mem, sp_intern_t* intern) {
  wid_table_t* t = sp_alloc_type(mem, wid_table_t);
  t->mem = mem;
  t->intern = intern;
  t->entries = sp_da_new(mem, wid_entry_t);
  sp_ht_init(mem, t->ids);
  return t;
}

static wid_entry_t* wid_get(wid_table_t* t, wid_t id) {
  if (!id || id > sp_da_size(t->entries)) return SP_NULLPTR;
  return &t->entries[id - 1];
}

static sp_str_t wid_make_display(wid_table_t* t, wid_key_t key, sp_str_t name) {
  switch ((wid_kind_t)key.kind) {
    case WID_LOCAL:
    case WID_EXPR: {
      return name;
    }
    case WID_OBJECT: {
      return sp_fmt(t->mem, "{}@{}", sp_fmt_str(name), sp_fmt_ptr((void*)(uintptr_t)key.index)).value;
    }
    case WID_MEMBER: {
      return sp_fmt(t->mem, "{}.{}", sp_fmt_str(wid_display(t, key.parent)), sp_fmt_str(name)).value;
    }
    case WID_INDEX: {
      return sp_fmt(t->mem, "{}[{}]", sp_fmt_str(wid_display(t, key.parent)), sp_fmt_uint(key.index)).value;
    }
    case WID_DEREF: {
      return sp_fmt(t->mem, "(*{})", sp_fmt_str(wid_display(t, key.parent))).value;
    }
  }
  return sp_zero_s(sp_str_t);
}

static wid_t wid_intern(wid_table_t* t, wid_kind_t kind, wid_t parent, u64 index, sp_str_t name) {
  sp_str_t interned = sp_str_empty(name) ? sp_zero_s(sp_str_t) : sp_intern_get_or_insert_str(t->intern, name);
  wid_key_t key = {
    .parent = parent,
    .kind = (u32)kind,
    .index = index,
    .name = interned.data,
  };

  wid_t* found = sp_ht_getp(t->ids, key);
  if (found) return *found;

  wid_entry_t entry = {
    .key = key,
    .name = interned,
    .display = wid_make_display(t, key, interned),
  };
  sp_da_push(t->entries, entry);

  wid_t id = (wid_t)sp_da_size(t->entries);
  sp_ht_insert(t->ids, key, id);
  return id;
}

wid_t wid_local(wid_table_t* t, sp_str_t name) {
  if (sp_str_empty(name)) return 0;
  return wid_intern(t, WID_LOCAL, 0, 0, name);
}

wid_t wid_expr(wid_table_t* t, sp_str_t expr) {
  if (sp_str_empty(expr)) return 0;
  return wid_intern(t, WID_EXPR, 0, 0, expr);
}

wid_t wid_object(wid_table_t* t, u64 addr, sp_str_t type) {
  if (!addr) return 0;
  return wid_intern(t, WID_OBJECT, 0, addr, type);
}

wid_t wid_child(wid_table_t* t, wid_t parent, wid_kind_t kind, u64 index, sp_str_t name) {
  if (!parent) return 0;
  return wid_intern(t, kind, parent, index, name);
}

wid_kind_t wid_kind(wid_table_t* t, wid_t id) {
  wid_entry_t* entry = wid_get(t, id);
  return entry ? (wid_kind_t)entry->key.kind : WID_LOCAL;
}

wid_t wid_parent(wid_table_t* t, wid_t id) {
  wid_entry_t* entry = wid_get(t, id);
  return entry ? entry->key.parent : 0;
}

u64 wid_index(wid_table_t* t, wid_t id) {
  wid_entry_t* entry = wid_get(t, id);
  return entry ? entry->key.index : 0;
}

sp_str_t wid_name(wid_table_t* t, wid_t id) {
  wid_entry_t* entry = wid_get(t, id);
  return entry ? entry->name : sp_zero_s(sp_str_t);
}

sp_str_t wid_display(wid_table_t* t, wid_t id) {
  wid_entry_t* entry = wid_get(t, id);
  return entry ? entry->display : sp_zero_s(sp_str_t);
}
