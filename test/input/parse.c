#define PARSE_TEST_MAX_KEYS 16

typedef struct {
  u32 code;
  bool ctrl;
  bool alt;
} parse_key_t;

typedef struct {
  bool err;
  parse_key_t keys [PARSE_TEST_MAX_KEYS];
} parse_expect_t;

typedef struct {
  const c8* text;
  parse_expect_t expect;
} parse_test_t;

UTEST_EMPTY_FIXTURE(parse)

void run_parse_test(s32* utest_result, parse_test_t t) {
  script_t script = sp_zero;
  bool ok = script_parse(&script, tmem, sp_cstr_as_str(t.text));
  ASSERT_EQ(!t.expect.err, ok);
  if (!ok) return;

  u32 num_keys = 0;
  sp_carr_for(t.expect.keys, it) {
    if (!t.expect.keys[it].code) break;
    num_keys++;
  }
  ASSERT_EQ((u64)num_keys, sp_da_size(script.keys));

  sp_for(it, num_keys) {
    in_key_t key = sp_zero;
    ASSERT_TRUE(script_next(&script, &key));
    EXPECT_EQ_MSG(t.expect.keys[it].code, key.code, t.text);
    EXPECT_EQ_MSG(t.expect.keys[it].ctrl, key.ctrl, t.text);
    EXPECT_EQ_MSG(t.expect.keys[it].alt, key.alt, t.text);
  }

  in_key_t key = sp_zero;
  EXPECT_FALSE(script_next(&script, &key));
}

UTEST_F(parse, empty) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "",
  });
}

UTEST_F(parse, plain_chars) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "ffj",
    .expect = { .keys = { { 'f' }, { 'f' }, { 'j' } } },
  });
}

UTEST_F(parse, literal_space) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "a b",
    .expect = { .keys = { { 'a' }, { ' ' }, { 'b' } } },
  });
}

UTEST_F(parse, space_token) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<space>f",
    .expect = { .keys = { { ' ' }, { 'f' } } },
  });
}

UTEST_F(parse, escape_token) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<esc>",
    .expect = { .keys = { { IN_KEY_ESCAPE } } },
  });
}

UTEST_F(parse, enter_token) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<cr>",
    .expect = { .keys = { { IN_KEY_ENTER } } },
  });
}

UTEST_F(parse, backspace_token) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<bs>",
    .expect = { .keys = { { IN_KEY_BACKSPACE } } },
  });
}

UTEST_F(parse, arrow_tokens) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<up><down>",
    .expect = { .keys = { { IN_KEY_UP }, { IN_KEY_DOWN } } },
  });
}

UTEST_F(parse, ctrl_key) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<c-n>",
    .expect = { .keys = { { 'n', .ctrl = true } } },
  });
}

UTEST_F(parse, alt_key) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<a-x>",
    .expect = { .keys = { { 'x', .alt = true } } },
  });
}

UTEST_F(parse, literal_lt) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<lt>a",
    .expect = { .keys = { { '<' }, { 'a' } } },
  });
}

UTEST_F(parse, mixed) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<space>ffproto<cr>",
    .expect = { .keys = {
      { ' ' }, { 'f' }, { 'f' },
      { 'p' }, { 'r' }, { 'o' }, { 't' }, { 'o' },
      { IN_KEY_ENTER },
    } },
  });
}

UTEST_F(parse, empty_token_fails) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<>",
    .expect = { .err = true },
  });
}

UTEST_F(parse, modifier_multi_char_fails) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<c-nn>",
    .expect = { .err = true },
  });
}

UTEST_F(parse, modifier_empty_fails) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<c->",
    .expect = { .err = true },
  });
}

UTEST_F(parse, token_names_are_lowercase) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<CR>",
    .expect = { .err = true },
  });
}

UTEST_F(parse, modifier_char_normalizes_to_lowercase) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<c-N>",
    .expect = { .keys = { { 'n', .ctrl = true } } },
  });
}

UTEST_F(parse, unknown_token) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<foo>",
    .expect = { .err = true },
  });
}

UTEST_F(parse, unterminated_token) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "<c-",
    .expect = { .err = true },
  });
}

UTEST_F(parse, uppercase_char) {
  run_parse_test(&ur, (parse_test_t) {
    .text = "F",
    .expect = { .keys = { { 'F' } } },
  });
}
