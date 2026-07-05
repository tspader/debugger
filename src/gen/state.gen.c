#include "state.gen.h"
#include "yyjson.h"

static sp_str_t state_json_read_str(yyjson_val* obj, const c8* key, sp_mem_t mem) {
  yyjson_val* v = yyjson_obj_get(obj, key);
  const c8* s = yyjson_get_str(v);
  if (!s) {
    return sp_str_lit("");
  }
  return sp_str_from_cstr_n(mem, s, (u32)yyjson_get_len(v));
}

static void state_json_str(sp_io_writer_t* out, sp_str_t value) {
  static const c8 hex[] = "0123456789abcdef";
  sp_io_write_c8(out, '"');
  sp_for(it, value.len) {
    c8 c = value.data[it];
    if (c == '"' || c == '\\') {
      sp_io_write_c8(out, '\\');
      sp_io_write_c8(out, c);
    } else if ((u8)c < 0x20) {
      sp_io_write_str(out, sp_str_lit("\\u00"), SP_NULLPTR);
      sp_io_write_c8(out, hex[((u8)c >> 4) & 0xf]);
      sp_io_write_c8(out, hex[(u8)c & 0xf]);
    } else {
      sp_io_write_c8(out, c);
    }
  }
  sp_io_write_c8(out, '"');
}

static void state_json_key(sp_io_writer_t* out, bool* first, sp_str_t key) {
  if (!*first) {
    sp_io_write_c8(out, ',');
  }
  *first = false;
  state_json_str(out, key);
  sp_io_write_c8(out, ':');
}

static void state_json_bool(sp_io_writer_t* out, bool value) {
  sp_io_write_str(out, value ? sp_str_lit("true") : sp_str_lit("false"), SP_NULLPTR);
}

static void state_json_u32(sp_io_writer_t* out, u32 value) {
  sp_fmt_write_s64(out, (s64)value);
}

static void state_file_read_json(yyjson_val* obj, state_file_t* out, sp_mem_t mem);
static void state_file_write_json(const state_file_t* in, sp_io_writer_t* out);
static void state_breakpoint_read_json(yyjson_val* obj, state_breakpoint_t* out, sp_mem_t mem);
static void state_breakpoint_write_json(const state_breakpoint_t* in, sp_io_writer_t* out);
static void state_view_read_json(yyjson_val* obj, state_view_t* out, sp_mem_t mem);
static void state_view_write_json(const state_view_t* in, sp_io_writer_t* out);
static void state_project_read_json(yyjson_val* obj, state_project_t* out, sp_mem_t mem);
static void state_project_write_json(const state_project_t* in, sp_io_writer_t* out);
static void state_read_json(yyjson_val* obj, state_t* out, sp_mem_t mem);
static void state_write_json(const state_t* in, sp_io_writer_t* out);

static void state_file_read_array(yyjson_val* obj, const c8* key, sp_da(state_file_t)* out, sp_mem_t mem) {
  yyjson_val* arr = yyjson_obj_get(obj, key);
  *out = sp_da_new(mem, state_file_t);
  size_t i, n;
  yyjson_val* v;
  yyjson_arr_foreach(arr, i, n, v) {
    if (yyjson_is_obj(v)) {
      state_file_t entry = sp_zero;
      state_file_read_json(v, &entry, mem);
      sp_da_push(*out, entry);
    }
  }
}

static void state_breakpoint_read_array(yyjson_val* obj, const c8* key, sp_da(state_breakpoint_t)* out, sp_mem_t mem) {
  yyjson_val* arr = yyjson_obj_get(obj, key);
  *out = sp_da_new(mem, state_breakpoint_t);
  size_t i, n;
  yyjson_val* v;
  yyjson_arr_foreach(arr, i, n, v) {
    if (yyjson_is_obj(v)) {
      state_breakpoint_t entry = sp_zero;
      state_breakpoint_read_json(v, &entry, mem);
      sp_da_push(*out, entry);
    }
  }
}

static void state_view_read_array(yyjson_val* obj, const c8* key, sp_da(state_view_t)* out, sp_mem_t mem) {
  yyjson_val* arr = yyjson_obj_get(obj, key);
  *out = sp_da_new(mem, state_view_t);
  size_t i, n;
  yyjson_val* v;
  yyjson_arr_foreach(arr, i, n, v) {
    if (yyjson_is_obj(v)) {
      state_view_t entry = sp_zero;
      state_view_read_json(v, &entry, mem);
      sp_da_push(*out, entry);
    }
  }
}

static void state_project_read_array(yyjson_val* obj, const c8* key, sp_da(state_project_t)* out, sp_mem_t mem) {
  yyjson_val* arr = yyjson_obj_get(obj, key);
  *out = sp_da_new(mem, state_project_t);
  size_t i, n;
  yyjson_val* v;
  yyjson_arr_foreach(arr, i, n, v) {
    if (yyjson_is_obj(v)) {
      state_project_t entry = sp_zero;
      state_project_read_json(v, &entry, mem);
      sp_da_push(*out, entry);
    }
  }
}

static void state_file_read_json(yyjson_val* obj, state_file_t* out, sp_mem_t mem) {
  out->path = state_json_read_str(obj, "path", mem);
  out->line = (u32)yyjson_get_uint(yyjson_obj_get(obj, "line"));
  out->col = (u32)yyjson_get_uint(yyjson_obj_get(obj, "col"));
  out->scroll = (u32)yyjson_get_uint(yyjson_obj_get(obj, "scroll"));
  out->active = yyjson_get_bool(yyjson_obj_get(obj, "active"));
}

static void state_file_write_json(const state_file_t* in, sp_io_writer_t* out) {
  sp_io_write_c8(out, '{');
  bool first = true;
  state_json_key(out, &first, sp_str_lit("path"));
  state_json_str(out, in->path);
  state_json_key(out, &first, sp_str_lit("line"));
  state_json_u32(out, in->line);
  state_json_key(out, &first, sp_str_lit("col"));
  state_json_u32(out, in->col);
  state_json_key(out, &first, sp_str_lit("scroll"));
  state_json_u32(out, in->scroll);
  state_json_key(out, &first, sp_str_lit("active"));
  state_json_bool(out, in->active);
  sp_io_write_c8(out, '}');
}

static void state_breakpoint_read_json(yyjson_val* obj, state_breakpoint_t* out, sp_mem_t mem) {
  out->path = state_json_read_str(obj, "path", mem);
  out->line = (u32)yyjson_get_uint(yyjson_obj_get(obj, "line"));
  out->enabled = yyjson_get_bool(yyjson_obj_get(obj, "enabled"));
  out->condition = state_json_read_str(obj, "condition", mem);
}

static void state_breakpoint_write_json(const state_breakpoint_t* in, sp_io_writer_t* out) {
  sp_io_write_c8(out, '{');
  bool first = true;
  state_json_key(out, &first, sp_str_lit("path"));
  state_json_str(out, in->path);
  state_json_key(out, &first, sp_str_lit("line"));
  state_json_u32(out, in->line);
  state_json_key(out, &first, sp_str_lit("enabled"));
  state_json_bool(out, in->enabled);
  state_json_key(out, &first, sp_str_lit("condition"));
  state_json_str(out, in->condition);
  sp_io_write_c8(out, '}');
}

static void state_view_read_json(yyjson_val* obj, state_view_t* out, sp_mem_t mem) {
  out->name = state_json_read_str(obj, "name", mem);
  out->viz = state_json_read_str(obj, "viz", mem);
}

static void state_view_write_json(const state_view_t* in, sp_io_writer_t* out) {
  sp_io_write_c8(out, '{');
  bool first = true;
  state_json_key(out, &first, sp_str_lit("name"));
  state_json_str(out, in->name);
  state_json_key(out, &first, sp_str_lit("viz"));
  state_json_str(out, in->viz);
  sp_io_write_c8(out, '}');
}

static void state_project_read_json(yyjson_val* obj, state_project_t* out, sp_mem_t mem) {
  out->binary = state_json_read_str(obj, "binary", mem);
  out->args = state_json_read_str(obj, "args", mem);
  state_file_read_array(obj, "files", &out->files, mem);
  state_breakpoint_read_array(obj, "breakpoints", &out->breakpoints, mem);
  {
    yyjson_val* arr = yyjson_obj_get(obj, "watches");
    out->watches = sp_da_new(mem, sp_str_t);
    size_t i, n;
    yyjson_val* v;
    yyjson_arr_foreach(arr, i, n, v) {
      const c8* s = yyjson_get_str(v);
      if (s) {
        sp_da_push(out->watches, sp_str_from_cstr_n(mem, s, (u32)yyjson_get_len(v)));
      }
    }
  }
  state_view_read_array(obj, "views", &out->views, mem);
}

static void state_project_write_json(const state_project_t* in, sp_io_writer_t* out) {
  sp_io_write_c8(out, '{');
  bool first = true;
  state_json_key(out, &first, sp_str_lit("binary"));
  state_json_str(out, in->binary);
  state_json_key(out, &first, sp_str_lit("args"));
  state_json_str(out, in->args);
  state_json_key(out, &first, sp_str_lit("files"));
  sp_io_write_c8(out, '[');
  sp_da_for(in->files, it) {
    if (it) {
      sp_io_write_c8(out, ',');
    }
    state_file_write_json(&in->files[it], out);
  }
  sp_io_write_c8(out, ']');
  state_json_key(out, &first, sp_str_lit("breakpoints"));
  sp_io_write_c8(out, '[');
  sp_da_for(in->breakpoints, it) {
    if (it) {
      sp_io_write_c8(out, ',');
    }
    state_breakpoint_write_json(&in->breakpoints[it], out);
  }
  sp_io_write_c8(out, ']');
  state_json_key(out, &first, sp_str_lit("watches"));
  sp_io_write_c8(out, '[');
  sp_da_for(in->watches, it) {
    if (it) {
      sp_io_write_c8(out, ',');
    }
    state_json_str(out, in->watches[it]);
  }
  sp_io_write_c8(out, ']');
  state_json_key(out, &first, sp_str_lit("views"));
  sp_io_write_c8(out, '[');
  sp_da_for(in->views, it) {
    if (it) {
      sp_io_write_c8(out, ',');
    }
    state_view_write_json(&in->views[it], out);
  }
  sp_io_write_c8(out, ']');
  sp_io_write_c8(out, '}');
}

static void state_read_json(yyjson_val* obj, state_t* out, sp_mem_t mem) {
  state_project_read_array(obj, "projects", &out->projects, mem);
}

static void state_write_json(const state_t* in, sp_io_writer_t* out) {
  sp_io_write_c8(out, '{');
  bool first = true;
  state_json_key(out, &first, sp_str_lit("projects"));
  sp_io_write_c8(out, '[');
  sp_da_for(in->projects, it) {
    if (it) {
      sp_io_write_c8(out, ',');
    }
    state_project_write_json(&in->projects[it], out);
  }
  sp_io_write_c8(out, ']');
  sp_io_write_c8(out, '}');
}

bool state_read(sp_mem_t mem, sp_str_t json, state_t* out) {
  yyjson_doc* doc = yyjson_read(json.data, json.len, 0);
  if (!doc) {
    return false;
  }
  state_read_json(yyjson_doc_get_root(doc), out, mem);
  yyjson_doc_free(doc);
  return true;
}

sp_str_t state_write(sp_mem_t mem, const state_t* in) {
  sp_io_dyn_mem_writer_t sink;
  sp_io_dyn_mem_writer_init(mem, &sink);
  state_write_json(in, &sink.base);
  return sp_io_dyn_mem_writer_as_str(&sink);
}
