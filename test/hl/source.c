typedef struct {
  const c8* text;
  hl_mark_t marks[HL_TEST_MAX_MARKS];
  hl_test_line_t expect[HL_TEST_MAX_LINES];
} source_test_t;

UTEST_EMPTY_FIXTURE(source)

void run_source_test(s32* utest_result, source_test_t t) {
  sp_mem_arena_marker_t scratch = sp_mem_begin_scratch();
  sp_mem_t mem = sp_mem_get_scratch();

  sp_da(hl_mark_t) marks = sp_da_new(mem, hl_mark_t);
  sp_carr_for(t.marks, it) {
    if (!t.marks[it].end) break;
    sp_da_push(marks, t.marks[it]);
  }

  hl_source_t source = hl_source(mem, tc.intern, sp_cstr_as_str(t.text), marks);
  verify_source(utest_result, mem, source, t.expect, true);

  sp_mem_end_scratch(scratch);
}

UTEST_F(source, no_marks) {
  run_source_test(&ur, (source_test_t) {
    .text = "hello\n",
    .expect = {
      { .code = "hello", .expect.spans = {
        { .text = "hello" },
      }},
    },
  });
}

UTEST_F(source, gap_filling) {
  run_source_test(&ur, (source_test_t) {
    .text = "a foo b\n",
    .marks = {
      { .start = 2, .end = 5, .token = HL_TOKEN_KEYWORD },
    },
    .expect = {
      { .code = "a foo b", .expect.spans = {
        { .text = "a " },
        { .text = "foo", .token = HL_TOKEN_KEYWORD },
        { .text = " b" },
      }},
    },
  });
}

UTEST_F(source, full_line_mark) {
  run_source_test(&ur, (source_test_t) {
    .text = "abc\n",
    .marks = {
      { .start = 0, .end = 3, .token = HL_TOKEN_STRING },
    },
    .expect = {
      { .code = "abc", .expect.spans = {
        { .text = "abc", .token = HL_TOKEN_STRING },
      }},
    },
  });
}

UTEST_F(source, adjacent_same_token_merge) {
  run_source_test(&ur, (source_test_t) {
    .text = "abcdef\n",
    .marks = {
      { .start = 0, .end = 3, .token = HL_TOKEN_KEYWORD },
      { .start = 3, .end = 6, .token = HL_TOKEN_KEYWORD },
    },
    .expect = {
      { .code = "abcdef", .expect.spans = {
        { .text = "abcdef", .token = HL_TOKEN_KEYWORD },
      }},
    },
  });
}

UTEST_F(source, adjacent_distinct_tokens) {
  run_source_test(&ur, (source_test_t) {
    .text = "abcdef\n",
    .marks = {
      { .start = 0, .end = 3, .token = HL_TOKEN_KEYWORD },
      { .start = 3, .end = 6, .token = HL_TOKEN_STRING },
    },
    .expect = {
      { .code = "abcdef", .expect.spans = {
        { .text = "abc", .token = HL_TOKEN_KEYWORD },
        { .text = "def", .token = HL_TOKEN_STRING },
      }},
    },
  });
}

UTEST_F(source, overlap_later_mark_wins) {
  run_source_test(&ur, (source_test_t) {
    .text = "abcdef\n",
    .marks = {
      { .start = 0, .end = 4, .token = HL_TOKEN_KEYWORD },
      { .start = 2, .end = 6, .token = HL_TOKEN_STRING },
    },
    .expect = {
      { .code = "abcdef", .expect.spans = {
        { .text = "ab", .token = HL_TOKEN_KEYWORD },
        { .text = "cdef", .token = HL_TOKEN_STRING },
      }},
    },
  });
}

UTEST_F(source, overlap_order_flipped) {
  run_source_test(&ur, (source_test_t) {
    .text = "abcdef\n",
    .marks = {
      { .start = 2, .end = 6, .token = HL_TOKEN_STRING },
      { .start = 0, .end = 4, .token = HL_TOKEN_KEYWORD },
    },
    .expect = {
      { .code = "abcdef", .expect.spans = {
        { .text = "abcd", .token = HL_TOKEN_KEYWORD },
        { .text = "ef", .token = HL_TOKEN_STRING },
      }},
    },
  });
}

UTEST_F(source, multiline_mark_splits_per_line) {
  run_source_test(&ur, (source_test_t) {
    .text = "ab\ncd\nef\n",
    .marks = {
      { .start = 0, .end = 8, .token = HL_TOKEN_COMMENT },
    },
    .expect = {
      { .code = "ab", .expect.spans = {
        { .text = "ab", .token = HL_TOKEN_COMMENT },
      }},
      { .code = "cd", .expect.spans = {
        { .text = "cd", .token = HL_TOKEN_COMMENT },
      }},
      { .code = "ef", .expect.spans = {
        { .text = "ef", .token = HL_TOKEN_COMMENT },
      }},
    },
  });
}

UTEST_F(source, mark_spanning_line_boundary) {
  run_source_test(&ur, (source_test_t) {
    .text = "ab\ncd\n",
    .marks = {
      { .start = 1, .end = 4, .token = HL_TOKEN_STRING },
    },
    .expect = {
      { .code = "ab", .expect.spans = {
        { .text = "a" },
        { .text = "b", .token = HL_TOKEN_STRING },
      }},
      { .code = "cd", .expect.spans = {
        { .text = "c", .token = HL_TOKEN_STRING },
        { .text = "d" },
      }},
    },
  });
}

UTEST_F(source, marks_out_of_order_across_lines) {
  run_source_test(&ur, (source_test_t) {
    .text = "aa\nbb\n",
    .marks = {
      { .start = 3, .end = 5, .token = HL_TOKEN_KEYWORD },
      { .start = 0, .end = 2, .token = HL_TOKEN_STRING },
    },
    .expect = {
      { .code = "aa", .expect.spans = {
        { .text = "aa", .token = HL_TOKEN_STRING },
      }},
      { .code = "bb", .expect.spans = {
        { .text = "bb", .token = HL_TOKEN_KEYWORD },
      }},
    },
  });
}

UTEST_F(source, two_multiline_marks_meet_mid_line) {
  run_source_test(&ur, (source_test_t) {
    .text = "ab\ncd\nef\n",
    .marks = {
      { .start = 0, .end = 4, .token = HL_TOKEN_COMMENT },
      { .start = 4, .end = 8, .token = HL_TOKEN_STRING },
    },
    .expect = {
      { .code = "ab", .expect.spans = {
        { .text = "ab", .token = HL_TOKEN_COMMENT },
      }},
      { .code = "cd", .expect.spans = {
        { .text = "c", .token = HL_TOKEN_COMMENT },
        { .text = "d", .token = HL_TOKEN_STRING },
      }},
      { .code = "ef", .expect.spans = {
        { .text = "ef", .token = HL_TOKEN_STRING },
      }},
    },
  });
}

UTEST_F(source, single_trailing_newline_dropped) {
  run_source_test(&ur, (source_test_t) {
    .text = "ab\n\n",
    .expect = {
      { .code = "ab", .expect.spans = {
        { .text = "ab" },
      }},
      { .code = "" },
    },
  });
}

UTEST_F(source, multiple_trailing_newlines_keep_empty_lines) {
  run_source_test(&ur, (source_test_t) {
    .text = "ab\n\n\n",
    .expect = {
      { .code = "ab", .expect.spans = {
        { .text = "ab" },
      }},
      { .code = "" },
      { .code = "" },
    },
  });
}

UTEST_F(source, no_trailing_newline) {
  run_source_test(&ur, (source_test_t) {
    .text = "ab",
    .expect = {
      { .code = "ab", .expect.spans = {
        { .text = "ab" },
      }},
    },
  });
}

UTEST_F(source, empty_text) {
  run_source_test(&ur, (source_test_t) {
    .text = "",
    .expect = sp_zero,
  });
}

UTEST_F(source, only_newline) {
  run_source_test(&ur, (source_test_t) {
    .text = "\n",
    .expect = {
      { .code = "" },
    },
  });
}

UTEST_F(source, empty_line_between) {
  run_source_test(&ur, (source_test_t) {
    .text = "a\n\nb\n",
    .expect = {
      { .code = "a", .expect.spans = {
        { .text = "a" },
      }},
      { .code = "" },
      { .code = "b", .expect.spans = {
        { .text = "b" },
      }},
    },
  });
}

UTEST_F(source, whitespace_only_line) {
  run_source_test(&ur, (source_test_t) {
    .text = "   \n",
    .expect = {
      { .code = "   ", .expect.spans = {
        { .text = "   " },
      }},
    },
  });
}

UTEST_F(source, tab_characters_preserved) {
  run_source_test(&ur, (source_test_t) {
    .text = "a\tb\n",
    .marks = {
      { .start = 2, .end = 3, .token = HL_TOKEN_KEYWORD },
    },
    .expect = {
      { .code = "a\tb", .expect.spans = {
        { .text = "a\t" },
        { .text = "b", .token = HL_TOKEN_KEYWORD },
      }},
    },
  });
}

UTEST_F(source, crlf_stripped) {
  run_source_test(&ur, (source_test_t) {
    .text = "ab\r\ncd\r\n",
    .marks = {
      { .start = 0, .end = 3, .token = HL_TOKEN_KEYWORD },
    },
    .expect = {
      { .code = "ab", .expect.spans = {
        { .text = "ab", .token = HL_TOKEN_KEYWORD },
      }},
      { .code = "cd", .expect.spans = {
        { .text = "cd" },
      }},
    },
  });
}

UTEST_F(source, bare_cr_stays_in_line) {
  run_source_test(&ur, (source_test_t) {
    .text = "a\rb\n",
    .expect = {
      { .code = "a\rb", .expect.spans = {
        { .text = "a\rb" },
      }},
    },
  });
}

UTEST_F(source, mark_past_end_clamped) {
  run_source_test(&ur, (source_test_t) {
    .text = "abc\n",
    .marks = {
      { .start = 1, .end = 99, .token = HL_TOKEN_KEYWORD },
    },
    .expect = {
      { .code = "abc", .expect.spans = {
        { .text = "a" },
        { .text = "bc", .token = HL_TOKEN_KEYWORD },
      }},
    },
  });
}

UTEST_F(source, mark_entirely_past_end_ignored) {
  run_source_test(&ur, (source_test_t) {
    .text = "abc\n",
    .marks = {
      { .start = 10, .end = 20, .token = HL_TOKEN_KEYWORD },
    },
    .expect = {
      { .code = "abc", .expect.spans = {
        { .text = "abc" },
      }},
    },
  });
}

UTEST_F(source, inverted_mark_ignored) {
  run_source_test(&ur, (source_test_t) {
    .text = "abcdef\n",
    .marks = {
      { .start = 5, .end = 2, .token = HL_TOKEN_KEYWORD },
    },
    .expect = {
      { .code = "abcdef", .expect.spans = {
        { .text = "abcdef" },
      }},
    },
  });
}

UTEST_F(source, mark_covering_only_newline) {
  run_source_test(&ur, (source_test_t) {
    .text = "ab\ncd\n",
    .marks = {
      { .start = 2, .end = 3, .token = HL_TOKEN_STRING },
    },
    .expect = {
      { .code = "ab", .expect.spans = {
        { .text = "ab" },
      }},
      { .code = "cd", .expect.spans = {
        { .text = "cd" },
      }},
    },
  });
}

UTEST_F(source, zero_length_mark_ignored) {
  run_source_test(&ur, (source_test_t) {
    .text = "abcd\n",
    .marks = {
      { .start = 2, .end = 2, .token = HL_TOKEN_KEYWORD },
      { .start = 0, .end = 1, .token = HL_TOKEN_STRING },
    },
    .expect = {
      { .code = "abcd", .expect.spans = {
        { .text = "a", .token = HL_TOKEN_STRING },
        { .text = "bcd" },
      }},
    },
  });
}

UTEST_F(source, utf8_end_mid_codepoint_extends_forward) {
  run_source_test(&ur, (source_test_t) {
    .text = "a\xc3\xa9 b\n",
    .marks = {
      { .start = 0, .end = 2, .token = HL_TOKEN_KEYWORD },
    },
    .expect = {
      { .code = "a\xc3\xa9 b", .expect.spans = {
        { .text = "a\xc3\xa9", .token = HL_TOKEN_KEYWORD },
        { .text = " b" },
      }},
    },
  });
}

UTEST_F(source, utf8_mark_inside_codepoint_covers_whole_codepoint) {
  run_source_test(&ur, (source_test_t) {
    .text = "x\xe2\x82\xacy\n",
    .marks = {
      { .start = 2, .end = 3, .token = HL_TOKEN_KEYWORD },
    },
    .expect = {
      { .code = "x\xe2\x82\xacy", .expect.spans = {
        { .text = "x" },
        { .text = "\xe2\x82\xac", .token = HL_TOKEN_KEYWORD },
        { .text = "y" },
      }},
    },
  });
}
