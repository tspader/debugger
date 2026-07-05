#include "viz.h"

#include "wasm_export.h"

#define VIZ_STACK_SIZE (64 * 1024)
#define VIZ_HEAP_SIZE  (256 * 1024)
#define VIZ_ERROR_MAX  128

typedef struct {
  sp_str_t path;
  wasm_module_t module;
  wasm_module_inst_t instance;
  wasm_function_inst_t fn_match;
  wasm_function_inst_t fn_summary;
  bool broken;
} viz_module_t;

struct viz_t {
  sp_mem_t mem;
  sp_da(viz_module_t) modules;
};

typedef struct {
  bk_t* bk;
} viz_call_t;

static u32 viz_abi_member(wasm_exec_env_t env, u32 val, const c8* name) {
  viz_call_t* call = wasm_runtime_get_user_data(env);
  return bk_val_member(call->bk, val, name);
}

static u64 viz_abi_uint(wasm_exec_env_t env, u32 val) {
  viz_call_t* call = wasm_runtime_get_user_data(env);
  return bk_val_uint(call->bk, val);
}

static u32 viz_abi_read(wasm_exec_env_t env, u64 addr, void* buf, u32 len) {
  viz_call_t* call = wasm_runtime_get_user_data(env);
  return bk_read_mem(call->bk, addr, buf, len);
}

static void viz_abi_log(wasm_exec_env_t env, const c8* msg) {
  (void)env;
  if (msg) sp_log("viz: {}", sp_fmt_cstr(msg));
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
    .module = module,
    .instance = instance,
    .fn_match = wasm_runtime_lookup_function(instance, "viz_match"),
    .fn_summary = wasm_runtime_lookup_function(instance, "viz_summary"),
  };
  if (!entry.fn_match || !entry.fn_summary) {
    sp_log_err("viz: {}: missing viz_match/viz_summary", sp_fmt_str(path));
    wasm_runtime_deinstantiate(instance);
    wasm_runtime_unload(module);
    return false;
  }

  sp_da_push(viz->modules, entry);
  return true;
}

u32 viz_num_modules(viz_t* viz) {
  return (u32)sp_da_size(viz->modules);
}

static bool viz_call(wasm_exec_env_t env, viz_module_t* module, wasm_function_inst_t fn, u32 arg, u32* result) {
  wasm_val_t args [1] = {{ .kind = WASM_I32, .of.i32 = (s32)arg }};
  wasm_val_t results [1] = sp_zero;
  bool called = wasm_runtime_call_wasm_a(env, fn, 1, results, 1, args);
  if (!called) {
    sp_log_err("viz: {}: {}", sp_fmt_str(module->path), sp_fmt_cstr(wasm_runtime_get_exception(module->instance)));
    wasm_runtime_clear_exception(module->instance);
    module->broken = true;
    return false;
  }
  *result = (u32)results[0].of.i32;
  return true;
}

static bool viz_module_summarize(viz_module_t* module, bk_t* bk, bk_val_t val, const c8* type, sp_mem_t mem, sp_str_t* out) {
  wasm_exec_env_t env = wasm_runtime_create_exec_env(module->instance, VIZ_STACK_SIZE);
  if (!env) return false;

  viz_call_t call = { .bk = bk };
  wasm_runtime_set_user_data(env, &call);

  bool ok = false;
  u64 type_size = sp_cstr_len(type) + 1;
  void* type_native = SP_NULLPTR;
  u64 type_off = wasm_runtime_module_malloc(module->instance, type_size, &type_native);
  if (type_off) {
    sp_mem_copy(type_native, type, type_size);

    u32 matched = 0;
    if (viz_call(env, module, module->fn_match, (u32)type_off, &matched) && matched) {
      u32 summary_off = 0;
      if (viz_call(env, module, module->fn_summary, val, &summary_off) && summary_off) {
        if (wasm_runtime_validate_app_str_addr(module->instance, summary_off)) {
          const c8* summary = wasm_runtime_addr_app_to_native(module->instance, summary_off);
          *out = sp_str_copy(mem, sp_cstr_as_str(summary));
          ok = true;
        }
      }
    }
    wasm_runtime_module_free(module->instance, type_off);
  }

  wasm_runtime_destroy_exec_env(env);
  return ok;
}

bool viz_summarize(viz_t* viz, bk_t* bk, bk_val_t val, const c8* type, sp_mem_t mem, sp_str_t* out) {
  if (!viz || !bk) return false;

  // Modules match on the base type; reach it through any levels of
  // indirection by dereferencing until a module bites or the value is
  // no longer a pointer.
  while (val && type) {
    sp_da_for(viz->modules, it) {
      viz_module_t* module = &viz->modules[it];
      if (module->broken) continue;
      if (viz_module_summarize(module, bk, val, type, mem, out)) return true;
    }
    val = bk_val_deref(bk, val);
    type = bk_val_var(bk, val).type;
  }
  return false;
}
