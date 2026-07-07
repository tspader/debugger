#ifndef PICK_H
#define PICK_H

#include "sp.h"

#define PICK_QUERY_CAP 256

typedef struct {
  sp_str_t label;
  sp_str_t preview;
  u64 data;
} pick_entry_t;

typedef struct {
  u32 entry;
  s32 score;
} pick_match_t;

typedef struct {
  sp_mem_t mem;
  bool open;
  sp_da(pick_entry_t) entries;
  sp_da(pick_match_t) matches;
  c8 query [PICK_QUERY_CAP];
  u32 query_len;
  u32 cursor;
  bool dirty;
} pick_t;

void          pick_init(pick_t* pick, sp_mem_t mem);
void          pick_open(pick_t* pick);
void          pick_add(pick_t* pick, pick_entry_t entry);
void          pick_refresh(pick_t* pick);
void          pick_close(pick_t* pick);
void          pick_text(pick_t* pick, c8 ch);
void          pick_backspace(pick_t* pick);
void          pick_next(pick_t* pick);
void          pick_prev(pick_t* pick);
sp_str_t      pick_query(pick_t* pick);
pick_entry_t* pick_selected(pick_t* pick);
bool          pick_fuzzy(sp_str_t query, sp_str_t label, s32* score);

#endif
