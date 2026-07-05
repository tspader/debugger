#include "viz.h"

#include "wasm_export.h"

#define VIZ_STACK_SIZE (64 * 1024)
#define VIZ_HEAP_SIZE  (256 * 1024)
#define VIZ_ERROR_MAX  128

typedef struct {
  sp_str_t path;
  sp_str_t name;
  wasm_module_t module;
  wasm_module_inst_t instance;
  wasm_exec_env_t env;
  wasm_function_inst_t fn_match;
  wasm_function_inst_t fn_summary;
  wasm_function_inst_t fn_count;
  wasm_function_inst_t fn_rows;
  sp_str_ht(s32) matches;  // type name -> cached viz_match verdict
  bool busy;               // on the native call stack; dispatch skips busy
                           // modules so per-call arenas stay valid and
                           // recursion through viz_val_summary is bounded
  bool broken;
} viz_module_t;

struct viz_t {
  sp_mem_t mem;
  sp_da(viz_module_t) modules;
  bk_t* bk;  // debuggee access for the current call tree
};

// Guest-side layout of viz_row_t in viz/viz.h: wasm32 pointers are u32.
typedef struct {
  u32 val;
  u32 name;
} viz_guest_row_t;

static u32 viz_abi_member(wasm_exec_env_t env, u32 val, const c8* name) {
  viz_t* viz = wasm_runtime_get_user_data(env);
  return bk_val_member(viz->bk, val, name);
}

static u64 viz_abi_uint(wasm_exec_env_t env, u32 val) {
  viz_t* viz = wasm_runtime_get_user_data(env);
  return bk_val_uint(viz->bk, val);
}

static u32 viz_abi_read(wasm_exec_env_t env, u64 addr, void* buf, u32 len) {
  viz_t* viz = wasm_runtime_get_user_data(env);
  return bk_read_mem(viz->bk, addr, buf, len);
}

static void viz_abi_log(wasm_exec_env_t env, const c8* msg) {
  (void)env;
  if (msg) sp_log("viz: {}", sp_fmt_cstr(msg));
}

static u32 viz_abi_val_type(wasm_exec_env_t env, u32 val) {
  viz_t* viz = wasm_runtime_get_user_data(env);
  return bk_val_type(viz->bk, val);
}

static u32 viz_abi_type_kind(wasm_exec_env_t env, u32 type) {
  viz_t* viz = wasm_runtime_get_user_data(env);
  return (u32)bk_type_kind(viz->bk, type);
}

static u32 viz_abi_type_elem(wasm_exec_env_t env, u32 type) {
  viz_t* viz = wasm_runtime_get_user_data(env);
  return bk_type_elem(viz->bk, type);
}

static u32 viz_abi_type_size(wasm_exec_env_t env, u32 type) {
  viz_t* viz = wasm_runtime_get_user_data(env);
  return (u32)bk_type_size(viz->bk, type);
}

static u32 viz_abi_write_out(const c8* str, u32 len, c8* buf, u32 cap) {
  if (!len || !buf || !cap) return len;
  u32 take = sp_min(len, cap - 1);
  sp_mem_copy(buf, str, take);
  buf[take] = 0;
  return len;
}

static u32 viz_abi_type_name(wasm_exec_env_t env, u32 type, c8* buf, u32 cap) {
  viz_t* viz = wasm_runtime_get_user_data(env);
  const c8* name = bk_type_name(viz->bk, type);
  if (!name || !name[0]) return 0;
  return viz_abi_write_out(name, sp_cstr_len(name), buf, cap);
}

static u32 viz_abi_type_find(wasm_exec_env_t env, const c8* name) {
  viz_t* viz = wasm_runtime_get_user_data(env);
  return bk_type_find(viz->bk, name);
}

static u32 viz_abi_val_at(wasm_exec_env_t env, u64 addr, u32 type) {
  viz_t* viz = wasm_runtime_get_user_data(env);
  return bk_val_at(viz->bk, addr, type);
}

static u32 viz_abi_val_summary(wasm_exec_env_t env, u32 val, c8* buf, u32 cap) {
  viz_t* viz = wasm_runtime_get_user_data(env);

  sp_mem_arena_marker_t marker = sp_mem_begin_scratch();
  sp_str_t summary = sp_zero;
  if (!viz_summarize(viz, viz->bk, val, sp_str_lit(""), sp_mem_get_scratch(), &summary)) {
    bk_var_t var = bk_val_var(viz->bk, val);
    summary = var.value ? sp_cstr_as_str(var.value) : sp_zero_s(sp_str_t);
  }
  u32 len = viz_abi_write_out(summary.data, (u32)summary.len, buf, cap);
  sp_mem_end_scratch(marker);
  return len;
}

static bool viz_runtime_init(void) {
  static bool initialized = false;
  static bool ok = false;
  if (initialized) return ok;
  initialized = true;

  if (!wasm_runtime_init()) {
    sp_log_err("viz: could not init wasm runtime");
    return false;
  }

  static NativeSymbol natives [] = {
    { "viz_member", viz_abi_member, "(i$)i", SP_NULLPTR },
    { "viz_uint", viz_abi_uint, "(i)I", SP_NULLPTR },
    { "viz_read", viz_abi_read, "(I*~)i", SP_NULLPTR },
    { "viz_log", viz_abi_log, "($)", SP_NULLPTR },
    { "viz_val_type", viz_abi_val_type, "(i)i", SP_NULLPTR },
    { "viz_type_kind", viz_abi_type_kind, "(i)i", SP_NULLPTR },
    { "viz_type_elem", viz_abi_type_elem, "(i)i", SP_NULLPTR },
    { "viz_type_size", viz_abi_type_size, "(i)i", SP_NULLPTR },
    { "viz_type_name", viz_abi_type_name, "(i*~)i", SP_NULLPTR },
    { "viz_type_find", viz_abi_type_find, "($)i", SP_NULLPTR },
    { "viz_val_at", viz_abi_val_at, "(Ii)i", SP_NULLPTR },
    { "viz_val_summary", viz_abi_val_summary, "(i*~)i", SP_NULLPTR },
  };
  if (!wasm_runtime_register_natives("env", natives, sp_carr_len(natives))) {
    sp_log_err("viz: could not register natives");
    return false;
  }

  ok = true;
  return ok;
}

viz_t* viz_new(sp_mem_t mem) {
  if (!viz_runtime_init()) return SP_NULLPTR;

  viz_t* viz = sp_alloc_type(mem, viz_t);
  viz->mem = mem;
  viz->modules = sp_da_new(mem, viz_module_t);
  return viz;
}

bool viz_load(viz_t* viz, sp_str_t path) {
  sp_str_t blob = sp_zero;
  if (sp_io_read_file(viz->mem, path, &blob)) {
    sp_log_err("viz: could not read {}", sp_fmt_str(path));
    return false;
  }

  c8 error [VIZ_ERROR_MAX] = sp_zero;
  wasm_module_t module = wasm_runtime_load((u8*)blob.data, blob.len, error, sizeof(error));
  if (!module) {
    sp_log_err("viz: {}: {}", sp_fmt_str(path), sp_fmt_cstr(error));
    return false;
  }

  wasm_module_inst_t instance = wasm_runtime_instantiate(module, VIZ_STACK_SIZE, VIZ_HEAP_SIZE, error, sizeof(error));
  if (!instance) {
    sp_log_err("viz: {}: {}", sp_fmt_str(path), sp_fmt_cstr(error));
    wasm_runtime_unload(module);
    return false;
  }

  viz_module_t entry = {
    .path = sp_str_copy(viz->mem, path),
    .name = sp_str_copy(viz->mem, sp_fs_get_stem(path)),
    .module = module,
    .instance = instance,
    .env = wasm_runtime_create_exec_env(instance, VIZ_STACK_SIZE),
    .fn_match = wasm_runtime_lookup_function(instance, "viz_match"),
    .fn_summary = wasm_runtime_lookup_function(instance, "viz_summary"),
    .fn_count = wasm_runtime_lookup_function(instance, "viz_count"),
    .fn_rows = wasm_runtime_lookup_function(instance, "viz_rows"),
  };
  if (!entry.env || !entry.fn_match || !entry.fn_summary) {
    sp_log_err("viz: {}: missing viz_match/viz_summary", sp_fmt_str(path));
    if (entry.env) wasm_runtime_destroy_exec_env(entry.env);
    wasm_runtime_deinstantiate(instance);
    wasm_runtime_unload(module);
    return false;
  }

  wasm_runtime_set_user_data(entry.env, viz);
  sp_str_ht_init(viz->mem, entry.matches);
  sp_da_push(viz->modules, entry);
  return true;
}

u32 viz_num_modules(viz_t* viz) {
  return (u32)sp_da_size(viz->modules);
}

sp_str_t viz_module_name(viz_t* viz, u32 index) {
  if (index >= sp_da_size(viz->modules)) return sp_zero_s(sp_str_t);
  return viz->modules[index].name;
}

static bool viz_call(viz_module_t* module, wasm_function_inst_t fn, wasm_val_t* args, u32 num_args, wasm_val_t* result) {
  bool was_busy = module->busy;
  module->busy = true;
  bool called = wasm_runtime_call_wasm_a(module->env, fn, 1, result, num_args, args);
  module->busy = was_busy;

  if (!called) {
    sp_log_err("viz: {}: {}", sp_fmt_str(module->path), sp_fmt_cstr(wasm_runtime_get_exception(module->instance)));
    wasm_runtime_clear_exception(module->instance);
    module->broken = true;
    return false;
  }
  return true;
}

static bool viz_module_match(viz_t* viz, viz_module_t* module, bk_type_t type) {
  const c8* name_cstr = bk_type_name(viz->bk, type);
  sp_str_t name = sp_cstr_as_str(name_cstr ? name_cstr : "");
  if (!sp_str_empty(name)) {
    s32* cached = sp_str_ht_get(module->matches, name);
    if (cached) return *cached != 0;
  }

  wasm_val_t args [1] = {{ .kind = WASM_I32, .of.i32 = (s32)type }};
  wasm_val_t result = sp_zero;
  s32 matched = 0;
  if (viz_call(module, module->fn_match, args, 1, &result)) {
    matched = result.of.i32;
  }

  if (!sp_str_empty(name)) {
    sp_str_ht_insert(module->matches, sp_str_copy(viz->mem, name), matched);
  }
  return matched != 0;
}

static viz_module_t* viz_module_named(viz_t* viz, sp_str_t lens) {
  if (sp_str_empty(lens)) return SP_NULLPTR;
  sp_da_for(viz->modules, it) {
    viz_module_t* module = &viz->modules[it];
    if (module->broken || module->busy) continue;
    if (sp_str_equal(module->name, lens)) return module;
  }
  return SP_NULLPTR;
}

static bool viz_module_summary(viz_module_t* module, bk_val_t val, sp_mem_t mem, sp_str_t* out) {
  wasm_val_t args [1] = {{ .kind = WASM_I32, .of.i32 = (s32)val }};
  wasm_val_t result = sp_zero;
  if (!viz_call(module, module->fn_summary, args, 1, &result)) return false;

  u32 summary_off = (u32)result.of.i32;
  if (!summary_off) return false;
  if (!wasm_runtime_validate_app_str_addr(module->instance, summary_off)) return false;

  const c8* summary = wasm_runtime_addr_app_to_native(module->instance, summary_off);
  *out = sp_str_copy(mem, sp_cstr_as_str(summary));
  return true;
}

static bool viz_module_count(viz_module_t* module, bk_val_t val, u64* out_count) {
  if (!module->fn_count || !module->fn_rows) return false;

  wasm_val_t args [1] = {{ .kind = WASM_I32, .of.i32 = (s32)val }};
  wasm_val_t result = sp_zero;
  if (!viz_call(module, module->fn_count, args, 1, &result)) return false;
  if (result.of.i64 < 0) return false;

  *out_count = (u64)result.of.i64;
  return true;
}

static u32 viz_module_rows(viz_module_t* module, bk_val_t val, u64 first, u32 count, viz_row_t* out, sp_mem_t mem) {
  if (!module->fn_rows || !count) return 0;

  void* rows_native = SP_NULLPTR;
  u64 rows_off = wasm_runtime_module_malloc(module->instance, count * sizeof(viz_guest_row_t), &rows_native);
  if (!rows_off) return 0;
  sp_mem_zero(rows_native, count * sizeof(viz_guest_row_t));

  wasm_val_t args [4] = {
    { .kind = WASM_I32, .of.i32 = (s32)val },
    { .kind = WASM_I64, .of.i64 = (s64)first },
    { .kind = WASM_I32, .of.i32 = (s32)count },
    { .kind = WASM_I32, .of.i32 = (s32)rows_off },
  };
  wasm_val_t result = sp_zero;
  u32 filled = 0;
  if (viz_call(module, module->fn_rows, args, 4, &result)) {
    filled = sp_min((u32)result.of.i32, count);
    viz_guest_row_t* rows = rows_native;
    sp_for(it, filled) {
      out[it].val = rows[it].val;
      out[it].name = sp_zero_s(sp_str_t);
      if (rows[it].name && wasm_runtime_validate_app_str_addr(module->instance, rows[it].name)) {
        const c8* name = wasm_runtime_addr_app_to_native(module->instance, rows[it].name);
        out[it].name = sp_str_copy(mem, sp_cstr_as_str(name));
      }
    }
  }

  wasm_runtime_module_free(module->instance, rows_off);
  return filled;
}

bool viz_summarize(viz_t* viz, bk_t* bk, bk_val_t val, sp_str_t lens, sp_mem_t mem, sp_str_t* out) {
  if (!viz || !bk || !val) return false;
  viz->bk = bk;

  viz_module_t* named = viz_module_named(viz, lens);
  if (named && viz_module_summary(named, val, mem, out)) return true;

  bk_type_t type = bk_val_type(bk, val);
  if (!type) return false;
  sp_da_for(viz->modules, it) {
    viz_module_t* module = &viz->modules[it];
    if (module == named || module->broken || module->busy) continue;
    if (!viz_module_match(viz, module, type)) continue;
    if (viz_module_summary(module, val, mem, out)) return true;
  }
  return false;
}

bool viz_expand(viz_t* viz, bk_t* bk, bk_val_t val, sp_str_t lens, u64* out_count) {
  if (!viz || !bk || !val) return false;
  viz->bk = bk;

  viz_module_t* named = viz_module_named(viz, lens);
  if (named && viz_module_count(named, val, out_count)) return true;

  bk_type_t type = bk_val_type(bk, val);
  if (!type) return false;
  sp_da_for(viz->modules, it) {
    viz_module_t* module = &viz->modules[it];
    if (module == named || module->broken || module->busy) continue;
    if (!viz_module_match(viz, module, type)) continue;
    if (viz_module_count(module, val, out_count)) return true;
  }
  return false;
}

u32 viz_expand_rows(viz_t* viz, bk_t* bk, bk_val_t val, sp_str_t lens, u64 first, u32 count, viz_row_t* out, sp_mem_t mem) {
  if (!viz || !bk || !val) return 0;
  viz->bk = bk;

  viz_module_t* named = viz_module_named(viz, lens);
  if (named) {
    u32 filled = viz_module_rows(named, val, first, count, out, mem);
    if (filled) return filled;
  }

  bk_type_t type = bk_val_type(bk, val);
  if (!type) return 0;
  sp_da_for(viz->modules, it) {
    viz_module_t* module = &viz->modules[it];
    if (module == named || module->broken || module->busy) continue;
    if (!module->fn_rows) continue;
    if (!viz_module_match(viz, module, type)) continue;
    u32 filled = viz_module_rows(module, val, first, count, out, mem);
    if (filled) return filled;
  }
  return 0;
}
