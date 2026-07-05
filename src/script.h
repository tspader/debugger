#ifndef SCRIPT_H
#define SCRIPT_H

#include "sp.h"
#include "input.h"

typedef struct {
  sp_da(in_key_t) keys;
  u32 cursor;
} script_t;

bool script_parse(script_t* script, sp_mem_t mem, sp_str_t text);
bool script_next(script_t* script, in_key_t* key);

#endif
