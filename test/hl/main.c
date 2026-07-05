#define SP_IMPLEMENTATION
#include "sp.h"

#define UTEST_IMPLEMENTATION
#include "utest.h"

#include "hl.h"

#define ur (*utest_result)

UTEST_STATE();

typedef struct {
  sp_mem_t mem;
  sp_intern_t* intern;
  hl_t hl;
} hl_test_ctx_t;

static hl_test_ctx_t tc;

s32 main(s32 argc, const c8** argv) {
  sp_mem_heap_t* heap = sp_mem_heap_new();
  tc.mem = sp_mem_heap_as_allocator(heap);
  tc.intern = sp_intern_new(tc.mem);
  hl_init(&tc.hl, tc.mem, tc.intern);

  s32 result = utest_main(argc, argv);

  hl_deinit(&tc.hl);
  return result;
}

#define HL_TEST_MAX_LINES 16
#define HL_TEST_MAX_SPANS 12
#define HL_TEST_MAX_MARKS 12

typedef struct {
  const c8* text;
  hl_token_t token;
} hl_expect_span_t;

typedef struct {
  hl_expect_span_t spans[HL_TEST_MAX_SPANS];
} hl_expect_line_t;

typedef struct {
  const c8* code;
  hl_expect_line_t expect;
} hl_test_line_t;

static const c8* render_expect_spans(sp_mem_t mem, hl_expect_span_t* spans, bool include_none) {
  sp_str_t out = sp_str_lit("");
  sp_for(it, HL_TEST_MAX_SPANS) {
    hl_expect_span_t* span = &spans[it];
    if (!span->text) break;
    if (!include_none && span->token == HL_TOKEN_NONE) continue;
    out = sp_fmt(mem, "{}[{}] '{}'\n",
      sp_fmt_str(out),
      sp_fmt_str(hl_token_to_str(span->token)),
      sp_fmt_cstr(span->text)).value;
  }
  return sp_str_to_cstr(mem, out);
}

static const c8* render_line_spans(sp_mem_t mem, hl_line_t* line, bool include_none) {
  sp_str_t out = sp_str_lit("");
  sp_da_for(line->spans, it) {
    hl_span_t* span = &line->spans[it];
    if (!include_none && span->token == HL_TOKEN_NONE) continue;
    out = sp_fmt(mem, "{}[{}] '{}'\n",
      sp_fmt_str(out),
      sp_fmt_str(hl_token_to_str(span->token)),
      sp_fmt_str(span->text)).value;
  }
  return sp_str_to_cstr(mem, out);
}

static const c8* render_source(sp_mem_t mem, hl_source_t source) {
  sp_str_t out = sp_str_lit("");
  sp_da_for(source.lines, it) {
    out = sp_fmt(mem, "{}{}: {}",
      sp_fmt_str(out),
      sp_fmt_uint((u32)it),
      sp_fmt_cstr(render_line_spans(mem, &source.lines[it], true))).value;
  }
  return sp_str_to_cstr(mem, out);
}

void verify_source(s32* utest_result, sp_mem_t mem, hl_source_t source, hl_test_line_t* lines, bool include_none) {
  u32 num_lines = 0;
  sp_for(it, HL_TEST_MAX_LINES) {
    if (!lines[it].code) break;
    num_lines++;
  }
  ASSERT_EQ((u64)num_lines, sp_da_size(source.lines));

  sp_for(it, num_lines) {
    hl_test_line_t* expected = &lines[it];
    hl_line_t* line = &source.lines[it];

    EXPECT_STREQ_MSG(expected->code, sp_str_to_cstr(mem, line->text), "line text");

    sp_str_t joined = sp_str_lit("");
    sp_da_for(line->spans, jt) {
      hl_span_t* span = &line->spans[jt];
      EXPECT_TRUE_MSG(!sp_str_empty(span->text), "empty spans must never be emitted");
      EXPECT_TRUE_MSG(sp_intern_is_interned(tc.intern, span->text), "span text must be interned");
      joined = sp_str_concat(mem, joined, span->text);
    }
    EXPECT_STREQ_MSG(expected->code, sp_str_to_cstr(mem, joined), "span concatenation must reproduce the line");

    EXPECT_STREQ(
      render_expect_spans(mem, expected->expect.spans, include_none),
      render_line_spans(mem, line, include_none));
  }
}

#include "highlight.c"
#include "marks.c"
#include "source.c"
#include "visible.c"
#include "capture.c"
