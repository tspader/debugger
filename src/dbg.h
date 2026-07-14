#ifndef DBG_H
#define DBG_H

#include "sp.h"
#include "hl.h"
#include "action.h"
#include "pick.h"
#include "bk.h"
#include "viz.h"
#include "wid.h"
#include "series.h"

typedef struct {
  wid_t id;
  sp_str_t name;
  sp_str_t type;
  sp_str_t value;
  u32 depth;
  bool expandable;
  bool expanded;
} dbg_watch_t;

typedef struct {
  wid_t id;
  sp_str_t name;
  sp_str_t type;
  sp_str_t fallback;
  bk_val_t val;
} dbg_top_t;

typedef struct dbg_node_t dbg_node_t;

typedef enum {
  DBG_WATCH_AUTO,
  DBG_WATCH_RAW,
} dbg_watch_mode_t;

typedef struct {
  bool active;
  u32 file;
  u32 line;
  sp_str_t condition;
  u32 hit_count;
  u32 id;
} dbg_breakpoint_t;

typedef struct {
  sp_str_t name;
  sp_str_t path;
  sp_str_t text;
  hl_source_t hl;
} dbg_file_t;

typedef enum {
  DBG_PICK_FILE,
  DBG_PICK_PATH,
  DBG_PICK_BINARY,
  DBG_PICK_PROJECT,
  DBG_PICK_VIZ,
} dbg_pick_kind_t;

typedef struct {
  sp_str_t path;
  sp_hash_t hash;
} dbg_proj_t;

// A filesystem scan runs on its own thread with its own heap; discovered
// paths cross to the main thread through the mutex-guarded queue and are
// drained into the index each poll. The heap outlives the thread until the
// final drain so queued strings stay valid.
typedef struct {
  sp_thread_t thread;
  sp_mutex_t mutex;
  sp_mem_heap_t* heap;
  sp_mem_t mem;
  sp_da(sp_str_t) queue;
  sp_atomic_s32_t cancel;
  sp_atomic_s32_t done;
  bool running;
  bool joined;
  bool binaries;
  sp_str_t root;
  sp_str_t real_root;
} dbg_scan_job_t;

typedef enum {
  DBG_INDEX_EMPTY,
  DBG_INDEX_BUILDING,
  DBG_INDEX_READY,
} dbg_index_state_t;

// The pickers match against these in-memory indexes; builds happen in the
// background (warmed at startup) so opening a picker is just a filter pass.
typedef struct {
  dbg_index_state_t state;
  sp_str_t root;
  sp_da(sp_str_t) paths;
  dbg_scan_job_t job;
} dbg_index_t;

typedef struct {
  hl_source_t hl;
  bool ok;
} dbg_preview_t;

typedef struct {
  sp_str_t function;
  sp_str_t file;
  u32 line;
} dbg_frame_t;

typedef struct {
  u32 line;
  u32 col;
} dbg_cursor_t;

// Keyboard focus cycles through these with ACT_PANEL_NEXT; ACT_CURSOR_MOVE,
// ACT_CURSOR_TOP/BOTTOM, and ACT_CONFIRM route to the focused panel.
typedef enum {
  DBG_PANEL_SOURCE,
  DBG_PANEL_SESSION,
  DBG_PANEL_WATCHES,
  DBG_PANEL_STACK,
  DBG_PANEL_BREAKPOINTS,
  DBG_PANEL_COUNT,
} dbg_panel_t;

typedef enum {
  DBG_SESSION_EXE,
  DBG_SESSION_ARGS,
  DBG_SESSION_COUNT,
} dbg_session_row_t;

typedef enum {
  DBG_EDIT_ARGS,
  DBG_EDIT_WATCH,
  DBG_EDIT_SEARCH,
} dbg_edit_target_t;

typedef struct {
  bool open;
  dbg_edit_target_t target;
  sp_da(c8) text;
} dbg_edit_t;

typedef enum {
  DBG_RUN_IDLE,
  DBG_RUN_LAUNCHING,
  DBG_RUN_RUNNING,
  DBG_RUN_STOPPED,
  DBG_RUN_EXITED,
} dbg_run_state_t;

typedef struct {
  sp_mem_t mem;
  sp_intern_t* intern;
  hl_t hl;
  sp_da(dbg_file_t) files;
  u32 active_file;
  u32 current_file;
  u32 current_line;
  sp_da(dbg_watch_t) watches;
  sp_da(dbg_breakpoint_t) breakpoints;
  dbg_cursor_t cursor;
  u32 scroll;
  u32 view_lines;
  u32 scrolloff;
  dbg_panel_t panel;
  u32 session_cursor;
  u32 bp_cursor;
  sp_da(dbg_frame_t) frames;
  u32 frame_cursor;
  u32 frame_active;
  // Cursor over the flattened watch rows; watch_total is the "add" row.
  u64 watch_cursor;
  u32 watch_view;
  pick_t pick;
  sp_str_t binary;
  sp_str_t root;
  dbg_index_t index [2];
  // Which index the open pick streams from: -1 none, 0 paths, 1 binaries.
  s32 pick_scan;
  sp_str_ht(dbg_preview_t) previews;
  bk_t* bk;
  bool pending_run;
  sp_str_t loaded_binary;
  sp_str_t args;
  dbg_edit_t edit;
  sp_str_t search;
  dbg_cursor_t search_origin;
  u32 search_scroll;
  viz_t* viz;
  sp_da(sp_str_t) exprs;
  sp_da(dbg_top_t) tops;
  wid_table_t* wids;
  series_store_t* series;
  sp_ht(wid_t, dbg_watch_mode_t) watch_modes;
  sp_ht(wid_t, sp_str_t) watch_vizs;
  sp_ht(wid_t, bool) watch_expands;
  sp_str_ht(sp_str_t) restored_vizs;
  dbg_node_t* watch_root;
  u64 watch_first;
  u32 watch_count;
  u64 watch_total;
  bool watch_dirty;
  wid_t viz_target;
  dbg_proj_t proj;
  sp_da(sp_str_t) projects;
} dbg_t;

void              dbg_init(dbg_t* dbg, sp_mem_t mem, sp_intern_t* intern);
void              dbg_demo(dbg_t* dbg);
dbg_file_t*       dbg_active_file(dbg_t* dbg);
dbg_breakpoint_t* dbg_find_breakpoint(dbg_t* dbg, u32 file, u32 line);
void              dbg_toggle_breakpoint(dbg_t* dbg, u32 file, u32 line);
void              dbg_breakpoint_set_active(dbg_t* dbg, u32 index, bool active);
void              dbg_run(dbg_t* dbg);
void              dbg_poll(dbg_t* dbg);
dbg_run_state_t   dbg_run_state(dbg_t* dbg);
void              dbg_frame_select(dbg_t* dbg, u32 index);
void              dbg_apply(dbg_t* dbg, act_t action);
void              dbg_open_file(dbg_t* dbg, u32 file);
void              dbg_open_path(dbg_t* dbg, sp_str_t path);
void              dbg_close_file(dbg_t* dbg, u32 file);
void              dbg_set_binary(dbg_t* dbg, sp_str_t path);
void              dbg_viz_load(dbg_t* dbg, sp_str_t dir);
void              dbg_watch_expr_add(dbg_t* dbg, sp_str_t expr);
void              dbg_watch_window(dbg_t* dbg, u64 first, u32 count);
void              dbg_watch_set_viz(dbg_t* dbg, wid_t id, sp_str_t viz);
sp_str_t          dbg_watch_viz(dbg_t* dbg, wid_t id);
void              dbg_pick_vizs(dbg_t* dbg);
void              dbg_scan(dbg_t* dbg, bool binaries);
void              dbg_scan_finish(dbg_t* dbg);
void              dbg_index_start(dbg_t* dbg);
hl_source_t*      dbg_preview_path(dbg_t* dbg, sp_str_t path);
sp_str_t          dbg_display_path(dbg_t* dbg, sp_str_t path);
u32               dbg_line_len(dbg_t* dbg, u32 line);
u64               dbg_pick_data(dbg_pick_kind_t kind, u32 index);
dbg_pick_kind_t   dbg_pick_kind(u64 data);
u32               dbg_pick_index(u64 data);

sp_str_t          proj_default_path(sp_mem_t mem);
void              proj_attach(dbg_t* dbg, sp_str_t path);
void              proj_restore(dbg_t* dbg);
void              proj_sync(dbg_t* dbg);
void              proj_scan(dbg_t* dbg);
void              proj_list(dbg_t* dbg);

#endif
