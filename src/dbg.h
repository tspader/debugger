#ifndef DBG_H
#define DBG_H

#include "sp.h"
#include "hl.h"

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
  sp_mem_t mem;
  sp_intern_t* intern;
  hl_t hl;
  sp_da(dbg_file_t) files;
  u32 active_file;
  u32 current_file;
  u32 current_line;
  sp_da(dbg_watch_t) watches;
  sp_da(dbg_breakpoint_t) breakpoints;
} dbg_t;

void              dbg_init(dbg_t* dbg, sp_mem_t mem, sp_intern_t* intern);
dbg_file_t*       dbg_active_file(dbg_t* dbg);
dbg_breakpoint_t* dbg_find_breakpoint(dbg_t* dbg, u32 file, u32 line);
void              dbg_toggle_breakpoint(dbg_t* dbg, u32 file, u32 line);

#endif
