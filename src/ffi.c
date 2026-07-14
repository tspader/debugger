#define SP_IMPLEMENTATION
#include "sp.h"
#include "sp/sp_glob.h"

#include "dbg.h"
#include "input.h"
#include "script.h"
#include "ffi.h"

struct ffi_t {
  sp_mem_t mem;
  dbg_t dbg;
  in_t in;
  sp_mem_arena_t* out;
};

static const c8* ffi_cstr(ffi_t* ffi, sp_str_t str) {
  return sp_str_to_cstr(sp_mem_arena_as_allocator(ffi->out), str);
}

static dbg_file_t* ffi_file(ffi_t* ffi, u32 file) {
  if (file >= sp_da_size(ffi->dbg.files)) return SP_NULLPTR;
  return &ffi->dbg.files[file];
}

ffi_t* ffi_new(const c8* root, const c8* state) {
  sp_mem_heap_t* heap = sp_mem_heap_new();
  sp_mem_t mem = sp_mem_heap_as_allocator(heap);

  ffi_t* ffi = sp_alloc_type(mem, ffi_t);
  ffi->mem = mem;
  ffi->out = sp_mem_arena_new(mem);

  sp_intern_t* intern = sp_intern_new(mem);
  dbg_init(&ffi->dbg, mem, intern);
  in_init(&ffi->in);

  if (root && root[0]) {
    ffi->dbg.root = sp_str_copy(mem, sp_cstr_as_str(root));
  }

  sp_mem_arena_marker_t marker = sp_mem_begin_scratch();
  sp_str_t config_path = sp_fs_get_config_path(sp_mem_get_scratch());
  if (!sp_str_empty(config_path)) {
    dbg_viz_load(&ffi->dbg, sp_fs_join_path(sp_mem_get_scratch(), config_path, sp_str_lit("debugger/visualizers")));
  }
  sp_mem_end_scratch(marker);

  sp_str_t state_path = (state && state[0])
    ? sp_str_copy(mem, sp_cstr_as_str(state))
    : proj_default_path(mem);
  proj_attach(&ffi->dbg, state_path);
  proj_scan(&ffi->dbg);
  dbg_index_start(&ffi->dbg);
  return ffi;
}

void ffi_viz_load(ffi_t* ffi, const c8* dir) {
  dbg_viz_load(&ffi->dbg, sp_cstr_as_str(dir));
}

u32 ffi_run_state(ffi_t* ffi) {
  return (u32)dbg_run_state(&ffi->dbg);
}

s32 ffi_exit_code(ffi_t* ffi) {
  if (!ffi->dbg.bk) return 0;
  return bk_exit_code(ffi->dbg.bk);
}

void ffi_key(ffi_t* ffi, u32 code, bool ctrl, bool alt) {
  sp_mem_arena_clear(ffi->out);

  in_focus_t focus = IN_FOCUS_NORMAL;
  if (ffi->dbg.pick.open) focus = IN_FOCUS_PICK;
  else if (ffi->dbg.edit.open) focus = IN_FOCUS_EDIT;

  in_key_t key = { .code = code, .ctrl = ctrl, .alt = alt };
  act_t act = in_key(&ffi->in, key, focus);
  dbg_apply(&ffi->dbg, act);
}

bool ffi_keys(ffi_t* ffi, const c8* text) {
  sp_mem_arena_marker_t marker = sp_mem_begin_scratch();
  script_t script = sp_zero;
  bool ok = script_parse(&script, sp_mem_get_scratch(), sp_cstr_as_str(text));
  if (ok) {
    in_key_t key = sp_zero;
    while (script_next(&script, &key)) {
      ffi_key(ffi, key.code, key.ctrl, key.alt);
    }
  }
  sp_mem_end_scratch(marker);
  return ok;
}

void ffi_poll(ffi_t* ffi) {
  sp_mem_arena_clear(ffi->out);
  dbg_poll(&ffi->dbg);
}

void ffi_view_lines(ffi_t* ffi, u32 lines) {
  ffi->dbg.view_lines = lines;
}

void ffi_watch_view_lines(ffi_t* ffi, u32 lines) {
  ffi->dbg.watch_view = lines;
}

void ffi_scrolloff(ffi_t* ffi, u32 lines) {
  ffi->dbg.scrolloff = lines;
}

u32 ffi_panel(ffi_t* ffi) {
  return (u32)ffi->dbg.panel;
}

u32 ffi_session_cursor(ffi_t* ffi) {
  return ffi->dbg.session_cursor;
}

u32 ffi_num_files(ffi_t* ffi) {
  return (u32)sp_da_size(ffi->dbg.files);
}

u32 ffi_active_file(ffi_t* ffi) {
  return ffi->dbg.active_file;
}

const c8* ffi_file_name(ffi_t* ffi, u32 file) {
  dbg_file_t* entry = ffi_file(ffi, file);
  return entry ? ffi_cstr(ffi, entry->name) : "";
}

const c8* ffi_file_path(ffi_t* ffi, u32 file) {
  dbg_file_t* entry = ffi_file(ffi, file);
  return entry ? ffi_cstr(ffi, entry->path) : "";
}

const c8* ffi_file_text(ffi_t* ffi, u32 file) {
  dbg_file_t* entry = ffi_file(ffi, file);
  return entry ? ffi_cstr(ffi, entry->text) : "";
}

u32 ffi_cursor_line(ffi_t* ffi) {
  return ffi->dbg.cursor.line;
}

u32 ffi_cursor_col(ffi_t* ffi) {
  return ffi->dbg.cursor.col;
}

u32 ffi_scroll(ffi_t* ffi) {
  return ffi->dbg.scroll;
}

u32 ffi_num_breakpoints(ffi_t* ffi) {
  return (u32)sp_da_size(ffi->dbg.breakpoints);
}

u32 ffi_breakpoint_file(ffi_t* ffi, u32 index) {
  if (index >= sp_da_size(ffi->dbg.breakpoints)) return 0;
  return ffi->dbg.breakpoints[index].file;
}

u32 ffi_breakpoint_line(ffi_t* ffi, u32 index) {
  if (index >= sp_da_size(ffi->dbg.breakpoints)) return 0;
  return ffi->dbg.breakpoints[index].line;
}

bool ffi_breakpoint_active(ffi_t* ffi, u32 index) {
  if (index >= sp_da_size(ffi->dbg.breakpoints)) return false;
  return ffi->dbg.breakpoints[index].active;
}

const c8* ffi_breakpoint_condition(ffi_t* ffi, u32 index) {
  if (index >= sp_da_size(ffi->dbg.breakpoints)) return "";
  return ffi_cstr(ffi, ffi->dbg.breakpoints[index].condition);
}

u32 ffi_breakpoint_hits(ffi_t* ffi, u32 index) {
  if (index >= sp_da_size(ffi->dbg.breakpoints)) return 0;
  return ffi->dbg.breakpoints[index].hit_count;
}

u32 ffi_bp_cursor(ffi_t* ffi) {
  return ffi->dbg.bp_cursor;
}

static dbg_frame_t* ffi_frame(ffi_t* ffi, u32 index) {
  if (index >= sp_da_size(ffi->dbg.frames)) return SP_NULLPTR;
  return &ffi->dbg.frames[index];
}

u32 ffi_num_frames(ffi_t* ffi) {
  return (u32)sp_da_size(ffi->dbg.frames);
}

const c8* ffi_frame_function(ffi_t* ffi, u32 index) {
  dbg_frame_t* frame = ffi_frame(ffi, index);
  return frame ? ffi_cstr(ffi, frame->function) : "";
}

const c8* ffi_frame_file(ffi_t* ffi, u32 index) {
  dbg_frame_t* frame = ffi_frame(ffi, index);
  return frame ? ffi_cstr(ffi, frame->file) : "";
}

u32 ffi_frame_line(ffi_t* ffi, u32 index) {
  dbg_frame_t* frame = ffi_frame(ffi, index);
  return frame ? frame->line : 0;
}

u32 ffi_frame_cursor(ffi_t* ffi) {
  return ffi->dbg.frame_cursor;
}

u32 ffi_frame_active(ffi_t* ffi) {
  return ffi->dbg.frame_active;
}

static dbg_watch_t* ffi_watch(ffi_t* ffi, u32 index) {
  if (index >= sp_da_size(ffi->dbg.watches)) return SP_NULLPTR;
  return &ffi->dbg.watches[index];
}

u32 ffi_num_watches(ffi_t* ffi) {
  return (u32)sp_da_size(ffi->dbg.watches);
}

u32 ffi_watch_first(ffi_t* ffi) {
  return (u32)ffi->dbg.watch_first;
}

u32 ffi_watch_total(ffi_t* ffi) {
  return (u32)ffi->dbg.watch_total;
}

u32 ffi_watch_cursor(ffi_t* ffi) {
  return (u32)ffi->dbg.watch_cursor;
}

const c8* ffi_watch_name(ffi_t* ffi, u32 index) {
  dbg_watch_t* watch = ffi_watch(ffi, index);
  return watch ? ffi_cstr(ffi, watch->name) : "";
}

const c8* ffi_watch_type(ffi_t* ffi, u32 index) {
  dbg_watch_t* watch = ffi_watch(ffi, index);
  return watch ? ffi_cstr(ffi, watch->type) : "";
}

const c8* ffi_watch_value(ffi_t* ffi, u32 index) {
  dbg_watch_t* watch = ffi_watch(ffi, index);
  return watch ? ffi_cstr(ffi, watch->value) : "";
}

u32 ffi_watch_depth(ffi_t* ffi, u32 index) {
  dbg_watch_t* watch = ffi_watch(ffi, index);
  return watch ? watch->depth : 0;
}

bool ffi_watch_expandable(ffi_t* ffi, u32 index) {
  dbg_watch_t* watch = ffi_watch(ffi, index);
  return watch ? watch->expandable : false;
}

bool ffi_watch_expanded(ffi_t* ffi, u32 index) {
  dbg_watch_t* watch = ffi_watch(ffi, index);
  return watch ? watch->expanded : false;
}

bool ffi_pick_open(ffi_t* ffi) {
  return ffi->dbg.pick.open;
}

const c8* ffi_pick_query(ffi_t* ffi) {
  return ffi_cstr(ffi, pick_query(&ffi->dbg.pick));
}

#define FFI_PICK_PREVIEW_MAX_LINES 64

// Mirrors ui_pick_preview: previews come from the core by pick kind, so
// root-join semantics, size caps, and caching stay in one place.
const c8* ffi_pick_preview(ffi_t* ffi) {
  dbg_t* dbg = &ffi->dbg;
  pick_entry_t* entry = pick_selected(&dbg->pick);
  if (!entry) return "";

  hl_source_t* source = SP_NULLPTR;
  switch (dbg_pick_kind(entry->data)) {
    case DBG_PICK_FILE: {
      source = &dbg->files[dbg_pick_index(entry->data)].hl;
    } break;
    case DBG_PICK_PATH: {
      source = dbg_preview_path(dbg, entry->label);
    } break;
    case DBG_PICK_BINARY:
    case DBG_PICK_PROJECT:
    case DBG_PICK_VIZ: {
    } break;
  }
  if (!source) return "";

  sp_mem_arena_marker_t marker = sp_mem_begin_scratch();
  u32 count = sp_min((u32)sp_da_size(source->lines), FFI_PICK_PREVIEW_MAX_LINES);
  sp_str_t* lines = sp_alloc_n(sp_mem_get_scratch(), sp_str_t, count);
  sp_for(it, count) {
    lines[it] = source->lines[it].text;
  }
  sp_str_t text = sp_str_join_n(sp_mem_arena_as_allocator(ffi->out), lines, count, sp_str_lit("\n"));
  sp_mem_end_scratch(marker);
  return ffi_cstr(ffi, text);
}

u32 ffi_pick_num_matches(ffi_t* ffi) {
  return (u32)sp_da_size(ffi->dbg.pick.matches);
}

const c8* ffi_pick_match(ffi_t* ffi, u32 index) {
  pick_t* pick = &ffi->dbg.pick;
  if (index >= sp_da_size(pick->matches)) return "";
  return ffi_cstr(ffi, pick->entries[pick->matches[index].entry].label);
}

u32 ffi_pick_cursor(ffi_t* ffi) {
  return ffi->dbg.pick.cursor;
}

bool ffi_edit_open(ffi_t* ffi) {
  return ffi->dbg.edit.open;
}

u32 ffi_edit_target(ffi_t* ffi) {
  return (u32)ffi->dbg.edit.target;
}

const c8* ffi_edit_text(ffi_t* ffi) {
  sp_str_t text = {
    .data = ffi->dbg.edit.text,
    .len = (u32)sp_da_size(ffi->dbg.edit.text),
  };
  return ffi_cstr(ffi, text);
}

const c8* ffi_search(ffi_t* ffi) {
  return ffi_cstr(ffi, ffi->dbg.search);
}

const c8* ffi_binary(ffi_t* ffi) {
  return ffi_cstr(ffi, ffi->dbg.binary);
}

const c8* ffi_args(ffi_t* ffi) {
  return ffi_cstr(ffi, ffi->dbg.args);
}

u32 ffi_current_file(ffi_t* ffi) {
  return ffi->dbg.current_file;
}

u32 ffi_current_line(ffi_t* ffi) {
  return ffi->dbg.current_line;
}

u32 ffi_num_projects(ffi_t* ffi) {
  return (u32)sp_da_size(ffi->dbg.projects);
}

const c8* ffi_project(ffi_t* ffi, u32 index) {
  if (index >= sp_da_size(ffi->dbg.projects)) return "";
  return ffi_cstr(ffi, ffi->dbg.projects[index]);
}
