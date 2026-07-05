#include "hl.h"

#include <tree_sitter/api.h>
#include <tree_sitter/tree-sitter-c.h>

static const c8* hl_query_source =
  "(comment) @comment\n"
  "(string_literal) @string\n"
  "(system_lib_string) @string\n"
  "(char_literal) @string\n"
  "(number_literal) @number\n"
  "(primitive_type) @type\n"
  "(sized_type_specifier) @type\n"
  "(type_identifier) @type\n"
  "(true) @constant\n"
  "(false) @constant\n"
  "(null) @constant\n"
  "(call_expression function: (identifier) @function)\n"
  "(call_expression function: (field_expression field: (field_identifier) @function))\n"
  "(function_declarator declarator: (identifier) @function)\n"
  "(preproc_function_def name: (identifier) @function)\n"
  "(preproc_def name: (identifier) @constant)\n"
  "(preproc_ifdef name: (identifier) @constant)\n"
  "(preproc_directive) @preproc\n"
  "[\n"
  "  \"#include\"\n"
  "  \"#define\"\n"
  "  \"#if\"\n"
  "  \"#ifdef\"\n"
  "  \"#ifndef\"\n"
  "  \"#else\"\n"
  "  \"#elif\"\n"
  "  \"#endif\"\n"
  "] @preproc\n"
  "[\n"
  "  \"if\"\n"
  "  \"else\"\n"
  "  \"for\"\n"
  "  \"while\"\n"
  "  \"do\"\n"
  "  \"switch\"\n"
  "  \"case\"\n"
  "  \"default\"\n"
  "  \"break\"\n"
  "  \"continue\"\n"
  "  \"return\"\n"
  "  \"goto\"\n"
  "  \"typedef\"\n"
  "  \"struct\"\n"
  "  \"enum\"\n"
  "  \"union\"\n"
  "  \"sizeof\"\n"
  "  \"static\"\n"
  "  \"extern\"\n"
  "  \"inline\"\n"
  "  \"const\"\n"
  "  \"volatile\"\n"
  "  \"register\"\n"
  "] @keyword\n";

void hl_init(hl_t* hl, sp_mem_t mem, sp_intern_t* intern) {
  hl->mem = mem;
  hl->intern = intern;

  hl->parser = ts_parser_new();
  ts_parser_set_language((TSParser*)hl->parser, tree_sitter_c());

  u32 error_offset = 0;
  TSQueryError error = TSQueryErrorNone;
  hl->query = ts_query_new(tree_sitter_c(), hl_query_source, sp_cstr_len(hl_query_source), &error_offset, &error);
  if (!hl->query) {
    sp_log_err("hl: query compile failed at offset {}: {}", sp_fmt_uint(error_offset), sp_fmt_uint((u32)error));
    SP_ASSERT(false);
  }

  hl->captures = sp_da_new(mem, hl_token_t);
  u32 num_captures = ts_query_capture_count((TSQuery*)hl->query);
  sp_for(it, num_captures) {
    u32 len = 0;
    const c8* name = ts_query_capture_name_for_id((TSQuery*)hl->query, it, &len);
    sp_da_push(hl->captures, hl_token_from_capture(sp_str(name, len)));
  }
}

void hl_deinit(hl_t* hl) {
  if (hl->query) {
    ts_query_delete((TSQuery*)hl->query);
    hl->query = SP_NULLPTR;
  }
  if (hl->parser) {
    ts_parser_delete((TSParser*)hl->parser);
    hl->parser = SP_NULLPTR;
  }
}

hl_source_t hl_highlight(hl_t* hl, sp_mem_t mem, sp_str_t text) {
  sp_mem_arena_marker_t marker = sp_mem_begin_scratch_for(mem);
  sp_da(hl_mark_t) marks = hl_marks(hl, sp_mem_arena_as_allocator(marker.arena), text);
  hl_source_t source = hl_source(mem, hl->intern, text, marks);
  sp_mem_end_scratch(marker);
  return source;
}

sp_da(hl_mark_t) hl_marks(hl_t* hl, sp_mem_t mem, sp_str_t text) {
  sp_da(hl_mark_t) marks = sp_da_new(mem, hl_mark_t);
  if (!hl->parser || !hl->query) return marks;
  if (sp_str_empty(text)) return marks;

  TSTree* tree = ts_parser_parse_string((TSParser*)hl->parser, SP_NULLPTR, text.data, text.len);
  if (!tree) return marks;

  TSQueryCursor* cursor = ts_query_cursor_new();
  ts_query_cursor_exec(cursor, (TSQuery*)hl->query, ts_tree_root_node(tree));

  TSQueryMatch match;
  while (ts_query_cursor_next_match(cursor, &match)) {
    sp_for(it, match.capture_count) {
      const TSQueryCapture* capture = &match.captures[it];
      sp_da_push(marks, ((hl_mark_t) {
        .start = ts_node_start_byte(capture->node),
        .end = ts_node_end_byte(capture->node),
        .token = hl->captures[capture->index],
      }));
    }
  }

  ts_query_cursor_delete(cursor);
  ts_tree_delete(tree);
  return marks;
}

static bool hl_is_utf8_continuation(c8 byte) {
  return ((u8)byte & 0xC0) == 0x80;
}

hl_source_t hl_source(sp_mem_t mem, sp_intern_t* intern, sp_str_t text, sp_da(hl_mark_t) marks) {
  hl_source_t source = {
    .lines = sp_da_new(mem, hl_line_t),
  };
  if (sp_str_empty(text)) return source;

  sp_mem_arena_marker_t marker = sp_mem_begin_scratch_for(mem);
  u8* paint = sp_alloc_n(sp_mem_arena_as_allocator(marker.arena), u8, text.len);

  sp_da_for(marks, it) {
    hl_mark_t mark = marks[it];
    if (mark.end <= mark.start) continue;
    if (mark.start >= text.len) continue;

    u32 start = mark.start;
    u32 end = sp_min(mark.end, text.len);
    while (start > 0 && hl_is_utf8_continuation(text.data[start])) start--;
    while (end < text.len && hl_is_utf8_continuation(text.data[end])) end++;

    sp_for_range(jt, start, end) {
      paint[jt] = (u8)mark.token;
    }
  }

  u32 offset = 0;
  while (offset <= text.len) {
    u32 line_end = offset;
    while (line_end < text.len && text.data[line_end] != '\n') line_end++;
    bool has_newline = line_end < text.len;

    if (!has_newline && offset == text.len && !sp_da_empty(source.lines)) break;

    u32 content_end = line_end;
    if (content_end > offset && text.data[content_end - 1] == '\r') content_end--;

    hl_line_t line = {
      .text = sp_str_sub(text, (s32)offset, (s32)(content_end - offset)),
      .spans = sp_da_new(mem, hl_span_t),
    };

    u32 it = offset;
    while (it < content_end) {
      u8 token = paint[it];
      u32 run_end = it + 1;
      while (run_end < content_end && paint[run_end] == token) run_end++;

      sp_da_push(line.spans, ((hl_span_t) {
        .text = sp_intern_get_or_insert_str(intern, sp_str_sub(text, (s32)it, (s32)(run_end - it))),
        .token = (hl_token_t)token,
      }));
      it = run_end;
    }

    sp_da_push(source.lines, line);
    if (!has_newline) break;
    offset = line_end + 1;
  }

  sp_mem_end_scratch(marker);
  return source;
}

hl_token_t hl_token_from_capture(sp_str_t name) {
  typedef struct {
    const c8* name;
    hl_token_t token;
  } hl_capture_map_t;

  static const hl_capture_map_t map [] = {
    { "keyword", HL_TOKEN_KEYWORD },
    { "type", HL_TOKEN_TYPE },
    { "function", HL_TOKEN_FUNCTION },
    { "string", HL_TOKEN_STRING },
    { "number", HL_TOKEN_NUMBER },
    { "comment", HL_TOKEN_COMMENT },
    { "preproc", HL_TOKEN_PREPROC },
    { "constant", HL_TOKEN_CONSTANT },
  };

  sp_carr_for(map, it) {
    if (sp_str_equal(name, sp_cstr_as_str(map[it].name))) {
      return map[it].token;
    }
  }
  return HL_TOKEN_NONE;
}

sp_str_t hl_token_to_str(hl_token_t token) {
  switch (token) {
    HL_X_TOKENS(SP_X_ENUM_CASE_TO_STRING)
    case HL_TOKEN_COUNT: break;
  }
  return sp_str_lit("HL_TOKEN_UNKNOWN");
}

hl_range_t hl_visible(hl_viewport_t viewport) {
  if (viewport.line_height <= 0.0f) return sp_zero_s(hl_range_t);
  if (viewport.height <= 0.0f) return sp_zero_s(hl_range_t);
  if (!viewport.num_lines) return sp_zero_s(hl_range_t);

  f32 top = viewport.scroll - viewport.padding;
  f32 bottom = top + viewport.height;
  if (bottom <= 0.0f) return sp_zero_s(hl_range_t);

  s64 first = (s64)(top / viewport.line_height);
  if (first < 0) first = 0;

  s64 end = (s64)(bottom / viewport.line_height);
  if ((f32)end * viewport.line_height < bottom) end++;

  first -= viewport.overscan;
  if (first < 0) first = 0;
  end += viewport.overscan;
  if (end > (s64)viewport.num_lines) end = (s64)viewport.num_lines;
  if (first >= end) return sp_zero_s(hl_range_t);

  return (hl_range_t) {
    .first = (u32)first,
    .count = (u32)(end - first),
  };
}
