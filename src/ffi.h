#ifndef FFI_H
#define FFI_H

#include "sp.h"

// Flat C surface over the debugger core for foreign frontends (bun:ffi).
// Returned strings are NUL-terminated copies valid until the next call to
// ffi_key, ffi_keys, or ffi_poll on the same handle (ffi_view_lines,
// ffi_watch_view_lines, and ffi_scrolloff do not invalidate them). Line
// numbers keep core semantics: cursor/scroll are 0-based, breakpoint and
// current lines are 1-based (0 = none).

typedef struct ffi_t ffi_t;

// state is the project state file; empty/NULL picks the default user path.
ffi_t*    ffi_new(const c8* root, const c8* state);
void      ffi_viz_load(ffi_t* ffi, const c8* dir);
void      ffi_key(ffi_t* ffi, u32 code, bool ctrl, bool alt);
bool      ffi_keys(ffi_t* ffi, const c8* script);
void      ffi_poll(ffi_t* ffi);
void      ffi_view_lines(ffi_t* ffi, u32 lines);
void      ffi_watch_view_lines(ffi_t* ffi, u32 lines);
void      ffi_scrolloff(ffi_t* ffi, u32 lines);

u32       ffi_panel(ffi_t* ffi);
u32       ffi_session_cursor(ffi_t* ffi);

u32       ffi_num_files(ffi_t* ffi);
u32       ffi_active_file(ffi_t* ffi);
const c8* ffi_file_name(ffi_t* ffi, u32 file);
const c8* ffi_file_path(ffi_t* ffi, u32 file);
const c8* ffi_file_text(ffi_t* ffi, u32 file);

u32       ffi_cursor_line(ffi_t* ffi);
u32       ffi_cursor_col(ffi_t* ffi);
u32       ffi_scroll(ffi_t* ffi);

u32       ffi_num_breakpoints(ffi_t* ffi);
u32       ffi_breakpoint_file(ffi_t* ffi, u32 index);
u32       ffi_breakpoint_line(ffi_t* ffi, u32 index);
bool      ffi_breakpoint_active(ffi_t* ffi, u32 index);
const c8* ffi_breakpoint_condition(ffi_t* ffi, u32 index);
u32       ffi_breakpoint_hits(ffi_t* ffi, u32 index);
u32       ffi_bp_cursor(ffi_t* ffi);

u32       ffi_num_frames(ffi_t* ffi);
const c8* ffi_frame_function(ffi_t* ffi, u32 index);
const c8* ffi_frame_file(ffi_t* ffi, u32 index);
u32       ffi_frame_line(ffi_t* ffi, u32 index);
u32       ffi_frame_cursor(ffi_t* ffi);
u32       ffi_frame_active(ffi_t* ffi);

// Watches are a window [watch_first, watch_first + num) into watch_total
// flattened rows; the cursor is absolute (== total addresses the add row).
u32       ffi_num_watches(ffi_t* ffi);
u32       ffi_watch_first(ffi_t* ffi);
u32       ffi_watch_total(ffi_t* ffi);
u32       ffi_watch_cursor(ffi_t* ffi);
const c8* ffi_watch_name(ffi_t* ffi, u32 index);
const c8* ffi_watch_type(ffi_t* ffi, u32 index);
const c8* ffi_watch_value(ffi_t* ffi, u32 index);
u32       ffi_watch_depth(ffi_t* ffi, u32 index);
bool      ffi_watch_expandable(ffi_t* ffi, u32 index);
bool      ffi_watch_expanded(ffi_t* ffi, u32 index);

bool      ffi_pick_open(ffi_t* ffi);
const c8* ffi_pick_query(ffi_t* ffi);
const c8* ffi_pick_preview(ffi_t* ffi);
u32       ffi_pick_num_matches(ffi_t* ffi);
const c8* ffi_pick_match(ffi_t* ffi, u32 index);
u32       ffi_pick_cursor(ffi_t* ffi);

bool      ffi_edit_open(ffi_t* ffi);
u32       ffi_edit_target(ffi_t* ffi);
const c8* ffi_edit_text(ffi_t* ffi);

const c8* ffi_search(ffi_t* ffi);

const c8* ffi_binary(ffi_t* ffi);
const c8* ffi_args(ffi_t* ffi);
u32       ffi_current_file(ffi_t* ffi);
u32       ffi_current_line(ffi_t* ffi);
u32       ffi_run_state(ffi_t* ffi);
s32       ffi_exit_code(ffi_t* ffi);

u32       ffi_num_projects(ffi_t* ffi);
const c8* ffi_project(ffi_t* ffi, u32 index);

#endif
