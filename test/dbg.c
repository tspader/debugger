#define SP_IMPLEMENTATION
#include "sp.h"

#define UTEST_IMPLEMENTATION
#include "utest.h"

#include "dbg.h"
#include "input.h"
#include "script.h"

#define ur (*utest_result)

UTEST_STATE();

typedef struct {
  sp_mem_t mem;
  sp_intern_t* intern;
} dbg_test_ctx_t;

static dbg_test_ctx_t tc;

s32 main(s32 argc, const c8** argv) {
  sp_mem_heap_t* heap = sp_mem_heap_new();
  tc.mem = sp_mem_heap_as_allocator(heap);
  tc.intern = sp_intern_new(tc.mem);
  return utest_main(argc, argv);
}

#define DBG_TEST_MAX_SCROLLS 8

typedef struct {
  u32 line;
  u32 col;
  u32 scroll;
  u32 active_file;
  bool pick_open;
  const c8* pick_selected;
} dbg_expect_t;

typedef struct {
  const c8* keys;
  u32 repeat;
  u32 view_lines;
  s32 scrolls [DBG_TEST_MAX_SCROLLS];
  dbg_expect_t expect;
} dbg_test_t;

UTEST_EMPTY_FIXTURE(dbg)

void run_dbg_test(s32* utest_result, dbg_test_t t) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg.view_lines = t.view_lines;

  in_t in = sp_zero;
  in_init(&in);

  if (t.keys) {
    u32 repeat = sp_max(t.repeat, 1);
    sp_for(rt, repeat) {
      script_t script = sp_zero;
      ASSERT_TRUE(script_parse(&script, tc.mem, sp_cstr_as_str(t.keys)));
      in_key_t key = sp_zero;
      while (script_next(&script, &key)) {
        act_t act = in_key(&in, key, dbg.pick.open);
        dbg_apply(&dbg, act);
      }
    }
  }

  sp_carr_for(t.scrolls, it) {
    if (!t.scrolls[it]) break;
    dbg_apply(&dbg, (act_t) { .kind = ACT_SCROLL, .scroll = { .lines = t.scrolls[it] } });
  }

  EXPECT_EQ_MSG(t.expect.line, dbg.cursor.line, "cursor line");
  EXPECT_EQ_MSG(t.expect.col, dbg.cursor.col, "cursor col");
  EXPECT_EQ_MSG(t.expect.scroll, dbg.scroll, "scroll");
  EXPECT_EQ_MSG(t.expect.active_file, dbg.active_file, "active file");
  EXPECT_EQ_MSG(t.expect.pick_open, dbg.pick.open, "pick open");

  pick_entry_t* selected = pick_selected(&dbg.pick);
  if (t.expect.pick_selected) {
    ASSERT_NE(selected, SP_NULLPTR);
    EXPECT_STREQ(t.expect.pick_selected, sp_str_to_cstr(tc.mem, selected->label));
  }
  else if (t.expect.pick_open) {
    EXPECT_EQ(selected, SP_NULLPTR);
  }
}

UTEST_F(dbg, initial_state) {
  run_dbg_test(&ur, (dbg_test_t) {
    .expect = sp_zero,
  });
}

UTEST_F(dbg, j_moves_down) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "j",
    .expect = { .line = 1 },
  });
}

UTEST_F(dbg, jk_round_trip) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "jjjk",
    .expect = { .line = 2 },
  });
}

UTEST_F(dbg, k_clamps_at_top) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "k",
    .expect = sp_zero,
  });
}

UTEST_F(dbg, h_clamps_at_left) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "h",
    .expect = sp_zero,
  });
}

UTEST_F(dbg, l_moves_right) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "lll",
    .expect = { .col = 3 },
  });
}

UTEST_F(dbg, l_clamps_at_line_end) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "l",
    .repeat = 100,
    .expect = { .col = 46 },
  });
}

UTEST_F(dbg, j_clamps_at_bottom) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "j",
    .repeat = 100,
    .expect = { .line = 45 },
  });
}

UTEST_F(dbg, col_clamps_on_shorter_line) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "lllllllllllllllllllljj",
    .expect = { .line = 2, .col = 13 },
  });
}

UTEST_F(dbg, empty_line_col_zero) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "llllljjjjjjj",
    .expect = { .line = 7 },
  });
}

UTEST_F(dbg, scroll_follows_cursor_down) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "jjjjjjjjjjjjjjj",
    .view_lines = 10,
    .expect = { .line = 15, .scroll = 6 },
  });
}

UTEST_F(dbg, scroll_follows_cursor_up) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "jjjjjjjjjjjjjjjkkkkkkkkkkkkkkk",
    .view_lines = 10,
    .expect = sp_zero,
  });
}

UTEST_F(dbg, zero_view_lines_no_follow) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "jjjjjjjjjjjjjjj",
    .expect = { .line = 15 },
  });
}

UTEST_F(dbg, wheel_scrolls_view_not_cursor) {
  run_dbg_test(&ur, (dbg_test_t) {
    .view_lines = 10,
    .scrolls = { 5 },
    .expect = { .scroll = 5 },
  });
}

UTEST_F(dbg, wheel_scroll_accumulates) {
  run_dbg_test(&ur, (dbg_test_t) {
    .view_lines = 10,
    .scrolls = { 5, -3 },
    .expect = { .scroll = 2 },
  });
}

UTEST_F(dbg, wheel_scroll_clamps_at_top) {
  run_dbg_test(&ur, (dbg_test_t) {
    .view_lines = 10,
    .scrolls = { -5 },
    .expect = sp_zero,
  });
}

UTEST_F(dbg, wheel_scroll_clamps_at_bottom) {
  run_dbg_test(&ur, (dbg_test_t) {
    .view_lines = 10,
    .scrolls = { 1000 },
    .expect = { .scroll = 36 },
  });
}

UTEST_F(dbg, wheel_scroll_clamps_without_view_lines) {
  run_dbg_test(&ur, (dbg_test_t) {
    .scrolls = { 1000 },
    .expect = { .scroll = 45 },
  });
}

UTEST_F(dbg, wheel_scroll_view_larger_than_file) {
  run_dbg_test(&ur, (dbg_test_t) {
    .view_lines = 100,
    .scrolls = { 1000 },
    .expect = sp_zero,
  });
}

UTEST_F(dbg, l_clamps_in_switched_file) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>ffproto<cr>"
      "llllllllllllllllllllllllllllllllllllllllllllllllll"
      "llllllllllllllllllllllllllllllllllllllllllllllllll",
    .expect = { .active_file = 1, .col = 68 },
  });
}

UTEST_F(dbg, cursor_move_snaps_scroll_back) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg.view_lines = 10;

  dbg_apply(&dbg, (act_t) { .kind = ACT_SCROLL, .scroll = { .lines = 20 } });
  EXPECT_EQ(dbg.scroll, 20u);

  dbg_apply(&dbg, (act_t) { .kind = ACT_CURSOR_MOVE, .move = { .dy = 1 } });
  EXPECT_EQ(dbg.cursor.line, 1u);
  EXPECT_EQ(dbg.scroll, 1u);
}

UTEST_F(dbg, stray_pick_actions_when_closed) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);

  dbg_apply(&dbg, (act_t) { .kind = ACT_PICK_CONFIRM });
  dbg_apply(&dbg, (act_t) { .kind = ACT_PICK_TEXT, .ch = 'a' });
  dbg_apply(&dbg, (act_t) { .kind = ACT_PICK_NEXT });
  dbg_apply(&dbg, (act_t) { .kind = ACT_PICK_PREV });
  dbg_apply(&dbg, (act_t) { .kind = ACT_PICK_BACKSPACE });
  dbg_apply(&dbg, (act_t) { .kind = ACT_PICK_CANCEL });

  EXPECT_FALSE(dbg.pick.open);
  EXPECT_EQ(dbg.active_file, 0u);
  EXPECT_EQ(dbg.cursor.line, 0u);
  EXPECT_EQ(pick_selected(&dbg.pick), SP_NULLPTR);
}

UTEST_F(dbg, picker_typing_works_after_failed_confirm) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>ffzzz<cr><bs><bs><bs>proto<cr>",
    .expect = { .active_file = 1 },
  });
}

UTEST_F(dbg, picker_opens_with_files) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>ff",
    .expect = { .pick_open = true, .pick_selected = "main.c" },
  });
}

UTEST_F(dbg, picker_confirm_opens_file) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>ffproto<cr>",
    .expect = { .active_file = 1 },
  });
}

UTEST_F(dbg, picker_confirm_resets_cursor) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "jjll<space>ffmain<cr>",
    .expect = { .active_file = 2 },
  });
}

UTEST_F(dbg, picker_cancel_keeps_file) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>ffproto<esc>",
    .expect = sp_zero,
  });
}

UTEST_F(dbg, picker_confirm_no_match_stays_open) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>ffzzz<cr>",
    .expect = { .pick_open = true },
  });
}

UTEST_F(dbg, picker_escape_after_failed_confirm) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>ffzzz<cr><esc>j",
    .expect = { .line = 1 },
  });
}

UTEST_F(dbg, picker_prev_selects_second_best) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>ff<c-p><cr>",
    .expect = { .active_file = 1 },
  });
}

UTEST_F(dbg, picker_swallows_hjkl) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>ffjj<esc>",
    .expect = sp_zero,
  });
}

UTEST_F(dbg, reopen_has_no_duplicates) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>ff<esc><space>ffproto<cr>",
    .expect = { .active_file = 1 },
  });
}

UTEST_F(dbg, picker_entries_carry_file_payload) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);

  dbg_apply(&dbg, (act_t) { .kind = ACT_PICK_FILES });

  ASSERT_EQ(sp_da_size(dbg.pick.entries), sp_da_size(dbg.files));
  sp_da_for(dbg.pick.entries, it) {
    pick_entry_t* entry = &dbg.pick.entries[it];
    EXPECT_TRUE(sp_str_equal(entry->label, dbg.files[it].name));
    EXPECT_TRUE(sp_str_equal(entry->preview, dbg.files[it].text));
    EXPECT_EQ(entry->data, (u64)it);
  }
}
