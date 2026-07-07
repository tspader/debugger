#define PICK_TEST_MAX_OPS     24
#define PICK_TEST_MAX_ENTRIES 8

typedef enum {
  PICK_OP_NONE,
  PICK_OP_OPEN,
  PICK_OP_ADD,
  PICK_OP_TEXT,
  PICK_OP_BS,
  PICK_OP_NEXT,
  PICK_OP_PREV,
  PICK_OP_CLOSE,
} pick_op_kind_t;

typedef struct {
  pick_op_kind_t kind;
  const c8* str;
} pick_op_t;

typedef struct {
  bool open;
  const c8* query;
  const c8* matches [PICK_TEST_MAX_ENTRIES];
  const c8* selected;
} pick_expect_t;

typedef struct {
  pick_op_t ops [PICK_TEST_MAX_OPS];
  pick_expect_t expect;
} pick_test_t;

UTEST_EMPTY_FIXTURE(pick)

void run_pick_test(s32* utest_result, pick_test_t t) {
  pick_t pick = sp_zero;
  pick_init(&pick, tmem);

  sp_carr_for(t.ops, it) {
    pick_op_t* op = &t.ops[it];
    if (op->kind == PICK_OP_NONE) break;
    switch (op->kind) {
      case PICK_OP_NONE: {
      } break;
      case PICK_OP_OPEN: {
        pick_open(&pick);
      } break;
      case PICK_OP_ADD: {
        pick_add(&pick, (pick_entry_t) { .label = sp_cstr_as_str(op->str) });
      } break;
      case PICK_OP_TEXT: {
        sp_str_t text = sp_cstr_as_str(op->str);
        sp_for(jt, text.len) {
          pick_text(&pick, text.data[jt]);
        }
      } break;
      case PICK_OP_BS: {
        pick_backspace(&pick);
      } break;
      case PICK_OP_NEXT: {
        pick_next(&pick);
      } break;
      case PICK_OP_PREV: {
        pick_prev(&pick);
      } break;
      case PICK_OP_CLOSE: {
        pick_close(&pick);
      } break;
    }
    // Adds are deferred; the app refreshes once per frame, so mirror that.
    pick_refresh(&pick);
  }

  EXPECT_EQ(t.expect.open, pick.open);

  if (t.expect.query) {
    EXPECT_STREQ(t.expect.query, sp_str_to_cstr(tmem, pick_query(&pick)));
  }

  u32 num_matches = 0;
  sp_carr_for(t.expect.matches, it) {
    if (!t.expect.matches[it]) break;
    num_matches++;
  }
  ASSERT_EQ((u64)num_matches, sp_da_size(pick.matches));

  sp_for(it, num_matches) {
    pick_entry_t* entry = &pick.entries[pick.matches[it].entry];
    EXPECT_STREQ(t.expect.matches[it], sp_str_to_cstr(tmem, entry->label));
  }

  pick_entry_t* selected = pick_selected(&pick);
  if (t.expect.selected) {
    ASSERT_NE(selected, SP_NULLPTR);
    EXPECT_STREQ(t.expect.selected, sp_str_to_cstr(tmem, selected->label));
  }
  else {
    EXPECT_EQ(selected, SP_NULLPTR);
  }
}

UTEST_F(pick, open_empty) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
    },
    .expect = { .open = true },
  });
}

UTEST_F(pick, empty_query_matches_all_in_order) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "socket.c" },
      { PICK_OP_ADD, "proto.c" },
      { PICK_OP_ADD, "main.c" },
    },
    .expect = {
      .open = true,
      .matches = { "socket.c", "proto.c", "main.c" },
      .selected = "main.c",
    },
  });
}

UTEST_F(pick, filter_narrows) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "socket.c" },
      { PICK_OP_ADD, "proto.c" },
      { PICK_OP_ADD, "main.c" },
      { PICK_OP_TEXT, "so" },
    },
    .expect = {
      .open = true,
      .query = "so",
      .matches = { "socket.c" },
      .selected = "socket.c",
    },
  });
}

UTEST_F(pick, best_match_at_bottom) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "improto.c" },
      { PICK_OP_ADD, "proto.c" },
      { PICK_OP_TEXT, "pro" },
    },
    .expect = {
      .open = true,
      .matches = { "improto.c", "proto.c" },
      .selected = "proto.c",
    },
  });
}

UTEST_F(pick, no_match_selects_nothing) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "socket.c" },
      { PICK_OP_TEXT, "zzz" },
    },
    .expect = {
      .open = true,
      .query = "zzz",
    },
  });
}

UTEST_F(pick, backspace_widens) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "socket.c" },
      { PICK_OP_ADD, "main.c" },
      { PICK_OP_TEXT, "sox" },
      { PICK_OP_BS },
    },
    .expect = {
      .open = true,
      .query = "so",
      .matches = { "socket.c" },
      .selected = "socket.c",
    },
  });
}

UTEST_F(pick, backspace_resets_cursor_to_bottom) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "a" },
      { PICK_OP_ADD, "b" },
      { PICK_OP_ADD, "c" },
      { PICK_OP_TEXT, "c" },
      { PICK_OP_BS },
    },
    .expect = {
      .open = true,
      .query = "",
      .matches = { "a", "b", "c" },
      .selected = "c",
    },
  });
}

UTEST_F(pick, backspace_to_empty_restores_all) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "socket.c" },
      { PICK_OP_ADD, "main.c" },
      { PICK_OP_TEXT, "so" },
      { PICK_OP_BS },
      { PICK_OP_BS },
    },
    .expect = {
      .open = true,
      .query = "",
      .matches = { "socket.c", "main.c" },
      .selected = "main.c",
    },
  });
}

UTEST_F(pick, backspace_on_empty_query) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "main.c" },
      { PICK_OP_BS },
    },
    .expect = {
      .open = true,
      .query = "",
      .matches = { "main.c" },
      .selected = "main.c",
    },
  });
}

UTEST_F(pick, prev_moves_up_and_clamps) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "a" },
      { PICK_OP_ADD, "b" },
      { PICK_OP_ADD, "c" },
      { PICK_OP_PREV },
      { PICK_OP_PREV },
      { PICK_OP_PREV },
      { PICK_OP_PREV },
    },
    .expect = {
      .open = true,
      .matches = { "a", "b", "c" },
      .selected = "a",
    },
  });
}

UTEST_F(pick, next_moves_down_and_clamps) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "a" },
      { PICK_OP_ADD, "b" },
      { PICK_OP_PREV },
      { PICK_OP_NEXT },
      { PICK_OP_NEXT },
    },
    .expect = {
      .open = true,
      .matches = { "a", "b" },
      .selected = "b",
    },
  });
}

UTEST_F(pick, movement_on_empty_matches) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "a" },
      { PICK_OP_TEXT, "zzz" },
      { PICK_OP_NEXT },
      { PICK_OP_PREV },
    },
    .expect = {
      .open = true,
      .query = "zzz",
    },
  });
}

UTEST_F(pick, refilter_resets_cursor_to_bottom) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "aa" },
      { PICK_OP_ADD, "ab" },
      { PICK_OP_ADD, "ac" },
      { PICK_OP_PREV },
      { PICK_OP_PREV },
      { PICK_OP_TEXT, "a" },
    },
    .expect = {
      .open = true,
      .query = "a",
      .matches = { "aa", "ab", "ac" },
      .selected = "ac",
    },
  });
}

UTEST_F(pick, equal_scores_keep_insertion_order) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "ab1" },
      { PICK_OP_ADD, "ab2" },
      { PICK_OP_ADD, "ab3" },
      { PICK_OP_TEXT, "ab" },
    },
    .expect = {
      .open = true,
      .matches = { "ab1", "ab2", "ab3" },
      .selected = "ab3",
    },
  });
}

UTEST_F(pick, streamed_add_preserves_selection) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "a" },
      { PICK_OP_ADD, "b" },
      { PICK_OP_PREV },
      { PICK_OP_ADD, "c" },
    },
    .expect = {
      .open = true,
      .matches = { "a", "b", "c" },
      .selected = "a",
    },
  });
}

UTEST_F(pick, streamed_add_follows_best_from_bottom) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "aa" },
      { PICK_OP_ADD, "b" },
    },
    .expect = {
      .open = true,
      .matches = { "aa", "b" },
      .selected = "b",
    },
  });
}

UTEST_F(pick, case_insensitive_filter) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "main.c" },
      { PICK_OP_TEXT, "MA" },
    },
    .expect = {
      .open = true,
      .matches = { "main.c" },
      .selected = "main.c",
    },
  });
}

UTEST_F(pick, add_after_typing_refilters) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_TEXT, "ma" },
      { PICK_OP_ADD, "main.c" },
      { PICK_OP_ADD, "proto.c" },
    },
    .expect = {
      .open = true,
      .query = "ma",
      .matches = { "main.c" },
      .selected = "main.c",
    },
  });
}

UTEST_F(pick, close_marks_closed) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "a" },
      { PICK_OP_CLOSE },
    },
  });
}

UTEST_F(pick, reopen_clears_state) {
  run_pick_test(&ur, (pick_test_t) {
    .ops = {
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "a" },
      { PICK_OP_ADD, "b" },
      { PICK_OP_TEXT, "a" },
      { PICK_OP_CLOSE },
      { PICK_OP_OPEN },
      { PICK_OP_ADD, "c" },
    },
    .expect = {
      .open = true,
      .query = "",
      .matches = { "c" },
      .selected = "c",
    },
  });
}

UTEST_F(pick, query_overflow_drops_chars) {
  pick_t pick = sp_zero;
  pick_init(&pick, tmem);
  pick_open(&pick);
  pick_add(&pick, (pick_entry_t) { .label = sp_str_lit("a") });
  sp_for(it, PICK_QUERY_CAP + 32) {
    pick_text(&pick, 'a');
  }
  EXPECT_EQ(pick.query_len, (u32)PICK_QUERY_CAP);
  pick_backspace(&pick);
  EXPECT_EQ(pick.query_len, (u32)(PICK_QUERY_CAP - 1));
}
