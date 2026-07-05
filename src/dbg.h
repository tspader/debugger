#ifndef DBG_H
#define DBG_H

#include "sp.h"
#include "hl.h"
#include "action.h"
#include "pick.h"

typedef struct {
  sp_str_t name;
  sp_str_t type;
  sp_str_t value;
} dbg_watch_t;

typedef struct {
  bool active;
  u32 file;
  u32 line;
  sp_str_t condition;
  u32 hit_count;
} dbg_breakpoint_t;

typedef struct {
  sp_str_t name;
  sp_str_t text;
  hl_source_t hl;
} dbg_file_t;

typedef struct {
  u32 line;
  u32 col;
} dbg_cursor_t;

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
  pick_t pick;
} dbg_t;

void              dbg_init(dbg_t* dbg, sp_mem_t mem, sp_intern_t* intern);
dbg_file_t*       dbg_active_file(dbg_t* dbg);
dbg_breakpoint_t* dbg_find_breakpoint(dbg_t* dbg, u32 file, u32 line);
void              dbg_toggle_breakpoint(dbg_t* dbg, u32 file, u32 line);
void              dbg_apply(dbg_t* dbg, act_t action);
void              dbg_open_file(dbg_t* dbg, u32 file);
u32               dbg_line_len(dbg_t* dbg, u32 line);

#endif
