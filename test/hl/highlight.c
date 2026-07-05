typedef struct {
  hl_test_line_t lines[HL_TEST_MAX_LINES];
  bool no_trailing_newline;
  bool crlf;
} highlight_test_t;

UTEST_EMPTY_FIXTURE(highlight)

void run_highlight_test(s32* utest_result, highlight_test_t t) {
  sp_mem_arena_marker_t scratch = sp_mem_begin_scratch();
  sp_mem_t mem = sp_mem_get_scratch();

  const c8* newline = t.crlf ? "\r\n" : "\n";
  sp_str_t text = sp_str_lit("");
  sp_carr_for(t.lines, it) {
    if (!t.lines[it].code) break;
    text = sp_fmt(mem, "{}{}{}", sp_fmt_str(text), sp_fmt_cstr(t.lines[it].code), sp_fmt_cstr(newline)).value;
  }
  if (t.no_trailing_newline && !sp_str_empty(text)) {
    text = sp_str_sub(text, 0, text.len - 1);
  }

  hl_source_t source = hl_highlight(&tc.hl, mem, text);
  verify_source(utest_result, mem, source, t.lines, false);

  sp_mem_end_scratch(scratch);
}

UTEST_F(highlight, empty_source) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = sp_zero,
  });
}

UTEST_F(highlight, plain_identifiers) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "void f(void) {", .expect.spans = {
        { .text = "void", .token = HL_TOKEN_TYPE },
        { .text = "f", .token = HL_TOKEN_FUNCTION },
        { .text = "void", .token = HL_TOKEN_TYPE },
      }},
      { .code = "  x = y;" },
      { .code = "}" },
    },
  });
}

UTEST_F(highlight, function_definition) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "int main(void) {", .expect.spans = {
        { .text = "int", .token = HL_TOKEN_TYPE },
        { .text = "main", .token = HL_TOKEN_FUNCTION },
        { .text = "void", .token = HL_TOKEN_TYPE },
      }},
      { .code = "  return 0;", .expect.spans = {
        { .text = "return", .token = HL_TOKEN_KEYWORD },
        { .text = "0", .token = HL_TOKEN_NUMBER },
      }},
      { .code = "}" },
    },
  });
}

UTEST_F(highlight, call_expression) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "void f(void) {", .expect.spans = {
        { .text = "void", .token = HL_TOKEN_TYPE },
        { .text = "f", .token = HL_TOKEN_FUNCTION },
        { .text = "void", .token = HL_TOKEN_TYPE },
      }},
      { .code = "  sp_da_push(files, file);", .expect.spans = {
        { .text = "sp_da_push", .token = HL_TOKEN_FUNCTION },
      }},
      { .code = "}" },
    },
  });
}

UTEST_F(highlight, string_literal) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "const char* s = \"hi\";", .expect.spans = {
        { .text = "const", .token = HL_TOKEN_KEYWORD },
        { .text = "char", .token = HL_TOKEN_TYPE },
        { .text = "\"hi\"", .token = HL_TOKEN_STRING },
      }},
    },
  });
}

UTEST_F(highlight, string_with_escape) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "const c8* s = \"a\\nb\";", .expect.spans = {
        { .text = "const", .token = HL_TOKEN_KEYWORD },
        { .text = "c8", .token = HL_TOKEN_TYPE },
        { .text = "\"a\\nb\"", .token = HL_TOKEN_STRING },
      }},
    },
  });
}

UTEST_F(highlight, char_literal) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "char c = 'a';", .expect.spans = {
        { .text = "char", .token = HL_TOKEN_TYPE },
        { .text = "'a'", .token = HL_TOKEN_STRING },
      }},
    },
  });
}

UTEST_F(highlight, number_literals) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "u32 x = 0xFF + 42;", .expect.spans = {
        { .text = "u32", .token = HL_TOKEN_TYPE },
        { .text = "0xFF", .token = HL_TOKEN_NUMBER },
        { .text = "42", .token = HL_TOKEN_NUMBER },
      }},
    },
  });
}

UTEST_F(highlight, include_system) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "#include <sp.h>", .expect.spans = {
        { .text = "#include", .token = HL_TOKEN_PREPROC },
        { .text = "<sp.h>", .token = HL_TOKEN_STRING },
      }},
    },
  });
}

UTEST_F(highlight, include_quoted) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "#include \"sp.h\"", .expect.spans = {
        { .text = "#include", .token = HL_TOKEN_PREPROC },
        { .text = "\"sp.h\"", .token = HL_TOKEN_STRING },
      }},
    },
  });
}

UTEST_F(highlight, define_constant) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "#define MAX_FOO 8", .expect.spans = {
        { .text = "#define", .token = HL_TOKEN_PREPROC },
        { .text = "MAX_FOO", .token = HL_TOKEN_CONSTANT },
      }},
    },
  });
}

UTEST_F(highlight, define_function_macro) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "#define sq(x) ((x) * (x))", .expect.spans = {
        { .text = "#define", .token = HL_TOKEN_PREPROC },
        { .text = "sq", .token = HL_TOKEN_FUNCTION },
      }},
    },
  });
}

UTEST_F(highlight, preproc_ifdef) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "#ifdef FOO", .expect.spans = {
        { .text = "#ifdef", .token = HL_TOKEN_PREPROC },
        { .text = "FOO", .token = HL_TOKEN_CONSTANT },
      }},
      { .code = "#endif", .expect.spans = {
        { .text = "#endif", .token = HL_TOKEN_PREPROC },
      }},
    },
  });
}

UTEST_F(highlight, line_comment) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "s32 x; // trailing comment", .expect.spans = {
        { .text = "s32", .token = HL_TOKEN_TYPE },
        { .text = "// trailing comment", .token = HL_TOKEN_COMMENT },
      }},
    },
  });
}

UTEST_F(highlight, block_comment_multiline) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "/* first", .expect.spans = {
        { .text = "/* first", .token = HL_TOKEN_COMMENT },
      }},
      { .code = " second", .expect.spans = {
        { .text = " second", .token = HL_TOKEN_COMMENT },
      }},
      { .code = " last */", .expect.spans = {
        { .text = " last */", .token = HL_TOKEN_COMMENT },
      }},
      { .code = "u32 x;", .expect.spans = {
        { .text = "u32", .token = HL_TOKEN_TYPE },
      }},
    },
  });
}

UTEST_F(highlight, comment_end_then_code) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "/* a", .expect.spans = {
        { .text = "/* a", .token = HL_TOKEN_COMMENT },
      }},
      { .code = "b */ u32 x;", .expect.spans = {
        { .text = "b */", .token = HL_TOKEN_COMMENT },
        { .text = "u32", .token = HL_TOKEN_TYPE },
      }},
    },
  });
}

UTEST_F(highlight, control_flow_keywords) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "void f(u32 x) {", .expect.spans = {
        { .text = "void", .token = HL_TOKEN_TYPE },
        { .text = "f", .token = HL_TOKEN_FUNCTION },
        { .text = "u32", .token = HL_TOKEN_TYPE },
      }},
      { .code = "  while (true) {", .expect.spans = {
        { .text = "while", .token = HL_TOKEN_KEYWORD },
        { .text = "true", .token = HL_TOKEN_CONSTANT },
      }},
      { .code = "    if (x) break;", .expect.spans = {
        { .text = "if", .token = HL_TOKEN_KEYWORD },
        { .text = "break", .token = HL_TOKEN_KEYWORD },
      }},
      { .code = "    else continue;", .expect.spans = {
        { .text = "else", .token = HL_TOKEN_KEYWORD },
        { .text = "continue", .token = HL_TOKEN_KEYWORD },
      }},
      { .code = "  }" },
      { .code = "  return;", .expect.spans = {
        { .text = "return", .token = HL_TOKEN_KEYWORD },
      }},
      { .code = "}" },
    },
  });
}

UTEST_F(highlight, switch_case_keywords) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "void f(u32 x) {", .expect.spans = {
        { .text = "void", .token = HL_TOKEN_TYPE },
        { .text = "f", .token = HL_TOKEN_FUNCTION },
        { .text = "u32", .token = HL_TOKEN_TYPE },
      }},
      { .code = "  switch (x) {", .expect.spans = {
        { .text = "switch", .token = HL_TOKEN_KEYWORD },
      }},
      { .code = "    case 1: break;", .expect.spans = {
        { .text = "case", .token = HL_TOKEN_KEYWORD },
        { .text = "1", .token = HL_TOKEN_NUMBER },
        { .text = "break", .token = HL_TOKEN_KEYWORD },
      }},
      { .code = "  }" },
      { .code = "}" },
    },
  });
}

UTEST_F(highlight, typedef_struct) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "typedef struct {", .expect.spans = {
        { .text = "typedef", .token = HL_TOKEN_KEYWORD },
        { .text = "struct", .token = HL_TOKEN_KEYWORD },
      }},
      { .code = "  u32 x;", .expect.spans = {
        { .text = "u32", .token = HL_TOKEN_TYPE },
      }},
      { .code = "} foo_t;", .expect.spans = {
        { .text = "foo_t", .token = HL_TOKEN_TYPE },
      }},
    },
  });
}

UTEST_F(highlight, sizeof_keyword) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "u64 n = sizeof(u32);", .expect.spans = {
        { .text = "u64", .token = HL_TOKEN_TYPE },
        { .text = "sizeof", .token = HL_TOKEN_KEYWORD },
      }},
    },
  });
}

UTEST_F(highlight, constants) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "void* p = NULL;", .expect.spans = {
        { .text = "void", .token = HL_TOKEN_TYPE },
        { .text = "NULL", .token = HL_TOKEN_CONSTANT },
      }},
      { .code = "bool b = false;", .expect.spans = {
        { .text = "bool", .token = HL_TOKEN_TYPE },
        { .text = "false", .token = HL_TOKEN_CONSTANT },
      }},
    },
  });
}

UTEST_F(highlight, unknown_identifier_stays_plain) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "sp_str_t s = sp_zero;", .expect.spans = {
        { .text = "sp_str_t", .token = HL_TOKEN_TYPE },
      }},
    },
  });
}

UTEST_F(highlight, field_access_stays_plain) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "void f(frame_t* frame) {", .expect.spans = {
        { .text = "void", .token = HL_TOKEN_TYPE },
        { .text = "f", .token = HL_TOKEN_FUNCTION },
        { .text = "frame_t", .token = HL_TOKEN_TYPE },
      }},
      { .code = "  frame->kind = frame->len;" },
      { .code = "}" },
    },
  });
}

UTEST_F(highlight, cast_expression) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "void f(void) {", .expect.spans = {
        { .text = "void", .token = HL_TOKEN_TYPE },
        { .text = "f", .token = HL_TOKEN_FUNCTION },
        { .text = "void", .token = HL_TOKEN_TYPE },
      }},
      { .code = "  y = (u8)x;", .expect.spans = {
        { .text = "u8", .token = HL_TOKEN_TYPE },
      }},
      { .code = "}" },
    },
  });
}

UTEST_F(highlight, sized_type_specifier) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "unsigned int x = 1;", .expect.spans = {
        { .text = "unsigned int", .token = HL_TOKEN_TYPE },
        { .text = "1", .token = HL_TOKEN_NUMBER },
      }},
    },
  });
}

UTEST_F(highlight, no_trailing_newline) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "u32 x;", .expect.spans = {
        { .text = "u32", .token = HL_TOKEN_TYPE },
      }},
    },
    .no_trailing_newline = true,
  });
}

UTEST_F(highlight, crlf_line_endings) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "u32 x;", .expect.spans = {
        { .text = "u32", .token = HL_TOKEN_TYPE },
      }},
      { .code = "// hi", .expect.spans = {
        { .text = "// hi", .token = HL_TOKEN_COMMENT },
      }},
    },
    .crlf = true,
  });
}

UTEST_F(highlight, empty_lines_preserved) {
  run_highlight_test(&ur, (highlight_test_t) {
    .lines = {
      { .code = "u32 x;", .expect.spans = {
        { .text = "u32", .token = HL_TOKEN_TYPE },
      }},
      { .code = "" },
      { .code = "u32 y;", .expect.spans = {
        { .text = "u32", .token = HL_TOKEN_TYPE },
      }},
    },
  });
}

UTEST_F(highlight, spans_share_interned_text) {
  sp_mem_arena_marker_t scratch = sp_mem_begin_scratch();
  sp_mem_t mem = sp_mem_get_scratch();

  hl_source_t source = hl_highlight(&tc.hl, mem, sp_str_lit("u32 x;\nu32 y;\n"));
  ASSERT_EQ((u64)2, sp_da_size(source.lines));
  ASSERT_GT(sp_da_size(source.lines[0].spans), (u64)0);
  ASSERT_GT(sp_da_size(source.lines[1].spans), (u64)0);

  hl_span_t* a = &source.lines[0].spans[0];
  hl_span_t* b = &source.lines[1].spans[0];
  EXPECT_EQ(a->token, HL_TOKEN_TYPE);
  EXPECT_EQ(b->token, HL_TOKEN_TYPE);
  EXPECT_EQ((const void*)a->text.data, (const void*)b->text.data);

  sp_mem_end_scratch(scratch);
}

UTEST_F(highlight, repeated_highlight_is_consistent) {
  sp_mem_arena_marker_t scratch = sp_mem_begin_scratch();
  sp_mem_t mem = sp_mem_get_scratch();

  sp_str_t text = sp_str_lit("u32 x = 1; // hi\nreturn;\n");
  hl_source_t a = hl_highlight(&tc.hl, mem, text);
  hl_source_t b = hl_highlight(&tc.hl, mem, text);
  EXPECT_STREQ(render_source(mem, a), render_source(mem, b));

  ASSERT_GT(sp_da_size(a.lines), (u64)0);
  ASSERT_GT(sp_da_size(a.lines[0].spans), (u64)0);
  EXPECT_EQ((const void*)a.lines[0].spans[0].text.data, (const void*)b.lines[0].spans[0].text.data);

  sp_mem_end_scratch(scratch);
}
