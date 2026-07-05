#ifndef STATE_GEN_H
#define STATE_GEN_H

#include "sp.h"

typedef struct {
  sp_str_t path;
  u32 line;
  u32 col;
  u32 scroll;
  bool active;
} state_file_t;

typedef struct {
  sp_str_t path;
  u32 line;
  bool enabled;
  sp_str_t condition;
} state_breakpoint_t;

typedef struct {
  sp_str_t name;
  sp_str_t viz;
} state_view_t;

typedef struct {
  sp_str_t binary;
  sp_str_t args;
  sp_da(state_file_t) files;
  sp_da(state_breakpoint_t) breakpoints;
  sp_da(sp_str_t) watches;
  sp_da(state_view_t) views;
} state_project_t;

typedef struct {
  sp_da(state_project_t) projects;
} state_t;

bool state_read(sp_mem_t mem, sp_str_t json, state_t* out);
sp_str_t state_write(sp_mem_t mem, const state_t* in);

#endif
