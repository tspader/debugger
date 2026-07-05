typedef struct {
  const c8* text;
  hl_mark_t expect[HL_TEST_MAX_MARKS];
} marks_test_t;

UTEST_EMPTY_FIXTURE(marks)

static const c8* render_marks(sp_mem_t mem, hl_mark_t* marks, u64 count) {
  sp_str_t out = sp_str_lit("");
  sp_for(it, count) {
    hl_mark_t* mark = &marks[it];
    out = sp_fmt(mem, "{}[{}] {}..{}\n",
      sp_fmt_str(out),
      sp_fmt_str(hl_token_to_str(mark->token)),
      sp_fmt_uint(mark->start),
      sp_fmt_uint(mark->end)).value;
  }
  return sp_str_to_cstr(mem, out);
}

void run_marks_test(s32* utest_result, marks_test_t t) {
  sp_mem_arena_marker_t scratch = sp_mem_begin_scratch();
  sp_mem_t mem = sp_mem_get_scratch();

  u64 num_expected = 0;
  sp_carr_for(t.expect, it) {
    if (!t.expect[it].end) break;
    num_expected++;
  }

  sp_da(hl_mark_t) marks = hl_marks(&tc.hl, mem, sp_cstr_as_str(t.text));
  EXPECT_STREQ(
    render_marks(mem, t.expect, num_expected),
    render_marks(mem, marks, sp_da_size(marks)));

  sp_mem_end_scratch(scratch);
}

UTEST_F(marks, declaration_with_number) {
  run_marks_test(&ur, (marks_test_t) {
    .text = "u32 x = 1;\n",
    .expect = {
      { .start = 0, .end = 3, .token = HL_TOKEN_TYPE },
      { .start = 8, .end = 9, .token = HL_TOKEN_NUMBER },
    },
  });
}

UTEST_F(marks, multiline_capture_is_one_global_range) {
  run_marks_test(&ur, (marks_test_t) {
    .text = "/* a\nb */\nu32 x;\n",
    .expect = {
      { .start = 0, .end = 9, .token = HL_TOKEN_COMMENT },
      { .start = 10, .end = 13, .token = HL_TOKEN_TYPE },
    },
  });
}

UTEST_F(marks, nested_capture_emitted_after_outer) {
  run_marks_test(&ur, (marks_test_t) {
    .text = "unsigned int x;\n",
    .expect = {
      { .start = 0, .end = 12, .token = HL_TOKEN_TYPE },
      { .start = 9, .end = 12, .token = HL_TOKEN_TYPE },
    },
  });
}

UTEST_F(marks, empty_text_yields_no_marks) {
  run_marks_test(&ur, (marks_test_t) {
    .text = "",
    .expect = sp_zero,
  });
}
