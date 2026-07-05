#ifndef HL_H
#define HL_H

#include "sp.h"
#include "intern/intern.h"

#define HL_X_TOKENS(X) \
  X(HL_TOKEN_NONE)     \
  X(HL_TOKEN_KEYWORD)  \
  X(HL_TOKEN_TYPE)     \
  X(HL_TOKEN_FUNCTION) \
  X(HL_TOKEN_STRING)   \
  X(HL_TOKEN_NUMBER)   \
  X(HL_TOKEN_COMMENT)  \
  X(HL_TOKEN_PREPROC)  \
  X(HL_TOKEN_CONSTANT)

typedef enum {
  HL_X_TOKENS(SP_X_ENUM_DEFINE)
  HL_TOKEN_COUNT,
} hl_token_t;

typedef struct {
  u32 start;
  u32 end;
  hl_token_t token;
} hl_mark_t;

typedef struct {
  sp_str_t text;
  hl_token_t token;
} hl_span_t;

typedef struct {
  sp_str_t text;
  sp_da(hl_span_t) spans;
} hl_line_t;

typedef struct {
  sp_da(hl_line_t) lines;
} hl_source_t;

typedef struct {
  f32 scroll;
  f32 height;
  f32 line_height;
  f32 padding;
  u32 num_lines;
  u32 overscan;
} hl_viewport_t;

typedef struct {
  u32 first;
  u32 count;
} hl_range_t;

struct TSParser;
struct TSQuery;

typedef struct {
  sp_mem_t mem;
  sp_intern_t* intern;
  struct TSParser* parser;
  struct TSQuery* query;
  sp_da(hl_token_t) captures;
} hl_t;

void             hl_init(hl_t* hl, sp_mem_t mem, sp_intern_t* intern);
void             hl_deinit(hl_t* hl);
hl_source_t      hl_highlight(hl_t* hl, sp_mem_t mem, sp_str_t text);
sp_da(hl_mark_t) hl_marks(hl_t* hl, sp_mem_t mem, sp_str_t text);
hl_source_t      hl_source(sp_mem_t mem, sp_intern_t* intern, sp_str_t text, sp_da(hl_mark_t) marks);
hl_token_t       hl_token_from_capture(sp_str_t name);
sp_str_t         hl_token_to_str(hl_token_t token);
hl_range_t       hl_visible(hl_viewport_t viewport);

#endif
