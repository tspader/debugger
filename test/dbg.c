#define SP_IMPLEMENTATION
#include "sp.h"
#include "sp/sp_glob.h"

#define UTEST_IMPLEMENTATION
#include "utest.h"

#define SP_TEST_IMPLEMENTATION
#include "test.h"

#include "dbg.h"
#include "input.h"
#include "script.h"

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
  u32 scrolloff;
  s32 scrolls [DBG_TEST_MAX_SCROLLS];
  dbg_expect_t expect;
} dbg_test_t;

UTEST_EMPTY_FIXTURE(dbg)

void feed_keys(s32* utest_result, dbg_t* dbg, in_t* in, const c8* keys) {
  script_t script = sp_zero;
  ASSERT_TRUE(script_parse(&script, tc.mem, sp_cstr_as_str(keys)));
  in_key_t key = sp_zero;
  while (script_next(&script, &key)) {
    in_focus_t focus = IN_FOCUS_NORMAL;
    if (dbg->pick.open) focus = IN_FOCUS_PICK;
    else if (dbg->edit.open) focus = IN_FOCUS_EDIT;
    act_t act = in_key(in, key, focus);
    dbg_apply(dbg, act);
    // Scans stream in over frames; tests expect them settled per key.
    dbg_scan_finish(dbg);
  }
}

void run_dbg_test(s32* utest_result, dbg_test_t t) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.view_lines = t.view_lines;
  dbg.scrolloff = t.scrolloff;

  in_t in = sp_zero;
  in_init(&in);

  if (t.keys) {
    u32 repeat = sp_max(t.repeat, 1);
    sp_for(rt, repeat) {
      feed_keys(utest_result, &dbg, &in, t.keys);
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

UTEST_F(dbg, scrolloff_keeps_margin_below) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "jjjjjjjjjjjjjjj",
    .view_lines = 10,
    .scrolloff = 2,
    .expect = { .line = 15, .scroll = 8 },
  });
}

UTEST_F(dbg, scrolloff_keeps_margin_above) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "jjjjjjjjjjjjjjjkkkkkkkkkk",
    .view_lines = 10,
    .scrolloff = 2,
    .expect = { .line = 5, .scroll = 3 },
  });
}

UTEST_F(dbg, scrolloff_clamps_at_top) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "jjjjjjjjjjjjjjjkkkkkkkkkkkkkk",
    .view_lines = 10,
    .scrolloff = 2,
    .expect = { .line = 1 },
  });
}

UTEST_F(dbg, scrolloff_clamps_at_bottom) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "G",
    .view_lines = 10,
    .scrolloff = 2,
    .expect = { .line = 45, .scroll = 36 },
  });
}

UTEST_F(dbg, scrolloff_maxed_centers) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "jjjjjjjjjjjjjjj",
    .view_lines = 10,
    .scrolloff = 5,
    .expect = { .line = 15, .scroll = 10 },
  });
}

UTEST_F(dbg, scrolloff_maxed_centers_moving_up) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "Gkkkkkkkkkkkkkkkkkkkk",
    .view_lines = 10,
    .scrolloff = 5,
    .expect = { .line = 25, .scroll = 20 },
  });
}

UTEST_F(dbg, scrolloff_maxed_clamps_at_top) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "jj",
    .view_lines = 10,
    .scrolloff = 5,
    .expect = { .line = 2 },
  });
}

UTEST_F(dbg, scrolloff_maxed_clamps_at_bottom) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "G",
    .view_lines = 10,
    .scrolloff = 5,
    .expect = { .line = 45, .scroll = 36 },
  });
}

UTEST_F(dbg, scrolloff_has_default) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  EXPECT_EQ(dbg.scrolloff, 5u);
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
    .keys = "<space>fbproto<cr>"
      "llllllllllllllllllllllllllllllllllllllllllllllllll"
      "llllllllllllllllllllllllllllllllllllllllllllllllll",
    .expect = { .active_file = 1, .col = 68 },
  });
}

UTEST_F(dbg, cursor_move_snaps_scroll_back) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.view_lines = 10;
  dbg.scrolloff = 0;

  dbg_apply(&dbg, (act_t) { .kind = ACT_SCROLL, .scroll = { .lines = 20 } });
  EXPECT_EQ(dbg.scroll, 20u);

  dbg_apply(&dbg, (act_t) { .kind = ACT_CURSOR_MOVE, .move = { .dy = 1 } });
  EXPECT_EQ(dbg.cursor.line, 1u);
  EXPECT_EQ(dbg.scroll, 1u);
}

UTEST_F(dbg, gg_jumps_to_top) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "jjjjgg",
    .expect = sp_zero,
  });
}

UTEST_F(dbg, G_jumps_to_bottom) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "G",
    .view_lines = 10,
    .expect = { .line = 45, .scroll = 36 },
  });
}

UTEST_F(dbg, gg_after_G_returns_to_top) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "Ggg",
    .view_lines = 10,
    .expect = sp_zero,
  });
}

UTEST_F(dbg, search_jumps_to_first_match) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "/listen<cr>",
    .expect = { .line = 8, .col = 20 },
  });
}

UTEST_F(dbg, search_is_incremental) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "/listen",
    .expect = { .line = 8, .col = 20 },
  });
}

UTEST_F(dbg, search_escape_restores_cursor) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "jjll/listen<esc>",
    .expect = { .line = 2, .col = 2 },
  });
}

UTEST_F(dbg, search_no_match_keeps_cursor) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "jj/zzz<cr>",
    .expect = { .line = 2 },
  });
}

UTEST_F(dbg, search_next_advances) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "/listen<cr>;",
    .expect = { .line = 10, .col = 18 },
  });
}

UTEST_F(dbg, search_next_finds_second_match_on_line) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "/listen<cr>;;;",
    .expect = { .line = 11, .col = 43 },
  });
}

UTEST_F(dbg, search_prev_returns) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "/listen<cr>;,",
    .expect = { .line = 8, .col = 20 },
  });
}

UTEST_F(dbg, search_prev_steps_back_on_same_line) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "/listen<cr>;;;,",
    .expect = { .line = 11, .col = 26 },
  });
}

UTEST_F(dbg, search_forward_wraps) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "G/listen<cr>",
    .expect = { .line = 8, .col = 20 },
  });
}

UTEST_F(dbg, search_prev_wraps_backward) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "/listen<cr>gg,",
    .expect = { .line = 39, .col = 22 },
  });
}

UTEST_F(dbg, search_empty_confirm_repeats_last) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "/listen<cr>gg/<cr>",
    .expect = { .line = 8, .col = 20 },
  });
}

UTEST_F(dbg, search_next_without_query_is_harmless) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = ";,",
    .expect = sp_zero,
  });
}

UTEST_F(dbg, search_follows_cursor) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "/connect_refused<cr>",
    .view_lines = 10,
    .expect = { .line = 32, .col = 20, .scroll = 23 },
  });
}

UTEST_F(dbg, search_escape_restores_scroll) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "/connect_refused<esc>",
    .view_lines = 10,
    .expect = sp_zero,
  });
}

UTEST_F(dbg, panel_jk_does_not_move_source_cursor) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<tab>jj",
    .expect = sp_zero,
  });
}

UTEST_F(dbg, tab_cycles_panels) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  EXPECT_EQ((u32)DBG_PANEL_SOURCE, (u32)dbg.panel);
  dbg_apply(&dbg, (act_t) { .kind = ACT_PANEL_NEXT });
  EXPECT_EQ((u32)DBG_PANEL_SESSION, (u32)dbg.panel);
  dbg_apply(&dbg, (act_t) { .kind = ACT_PANEL_NEXT });
  EXPECT_EQ((u32)DBG_PANEL_WATCHES, (u32)dbg.panel);
  dbg_apply(&dbg, (act_t) { .kind = ACT_PANEL_NEXT });
  EXPECT_EQ((u32)DBG_PANEL_STACK, (u32)dbg.panel);
  dbg_apply(&dbg, (act_t) { .kind = ACT_PANEL_NEXT });
  EXPECT_EQ((u32)DBG_PANEL_BREAKPOINTS, (u32)dbg.panel);
  dbg_apply(&dbg, (act_t) { .kind = ACT_PANEL_NEXT });
  EXPECT_EQ((u32)DBG_PANEL_SOURCE, (u32)dbg.panel);
}

UTEST_F(dbg, session_confirm_on_args_opens_edit) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.args = sp_str_lit("--port 8080");

  dbg_apply(&dbg, (act_t) { .kind = ACT_PANEL_NEXT });
  dbg_apply(&dbg, (act_t) { .kind = ACT_CURSOR_MOVE, .move = { .dy = 1 } });
  EXPECT_EQ(dbg.session_cursor, (u32)DBG_SESSION_ARGS);

  dbg_apply(&dbg, (act_t) { .kind = ACT_CONFIRM });
  EXPECT_TRUE(dbg.edit.open);
  EXPECT_EQ((u32)DBG_EDIT_ARGS, (u32)dbg.edit.target);
  EXPECT_EQ(sp_da_size(dbg.edit.text), (u64)11);
}

UTEST_F(dbg, watches_confirm_on_add_row_opens_edit) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  dbg_apply(&dbg, (act_t) { .kind = ACT_PANEL_NEXT });
  dbg_apply(&dbg, (act_t) { .kind = ACT_PANEL_NEXT });
  EXPECT_EQ((u32)DBG_PANEL_WATCHES, (u32)dbg.panel);
  EXPECT_EQ(dbg.watch_cursor, (u64)0);

  dbg_apply(&dbg, (act_t) { .kind = ACT_CONFIRM });
  EXPECT_TRUE(dbg.edit.open);
  EXPECT_EQ((u32)DBG_EDIT_WATCH, (u32)dbg.edit.target);
}

UTEST_F(dbg, breakpoints_panel_confirm_toggles_active) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  in_t in = sp_zero;
  in_init(&in);
  feed_keys(&ur, &dbg, &in, "bjb<tab><tab><tab><tab>");
  ASSERT_EQ(sp_da_size(dbg.breakpoints), (u64)2);
  EXPECT_EQ((u32)DBG_PANEL_BREAKPOINTS, (u32)dbg.panel);

  feed_keys(&ur, &dbg, &in, "j<cr>");
  EXPECT_EQ(dbg.bp_cursor, 1u);
  EXPECT_FALSE(dbg.breakpoints[1].active);

  feed_keys(&ur, &dbg, &in, "<cr>");
  EXPECT_TRUE(dbg.breakpoints[1].active);
}

UTEST_F(dbg, bp_cursor_clamps_when_breakpoint_removed) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  in_t in = sp_zero;
  in_init(&in);
  feed_keys(&ur, &dbg, &in, "bjb<tab><tab><tab><tab>j");
  EXPECT_EQ(dbg.bp_cursor, 1u);

  // Source cursor sits on line 2; toggling there removes the second bp.
  dbg_apply(&dbg, (act_t) { .kind = ACT_BP_TOGGLE });
  ASSERT_EQ(sp_da_size(dbg.breakpoints), (u64)1);
  EXPECT_EQ(dbg.bp_cursor, 0u);
}

UTEST_F(dbg, bp_active_action_sets_state) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  dbg_apply(&dbg, (act_t) { .kind = ACT_BP_TOGGLE });
  ASSERT_EQ(sp_da_size(dbg.breakpoints), (u64)1);

  dbg_apply(&dbg, (act_t) { .kind = ACT_BP_ACTIVE, .bp = { .index = 0, .active = false } });
  EXPECT_FALSE(dbg.breakpoints[0].active);
  dbg_apply(&dbg, (act_t) { .kind = ACT_BP_ACTIVE, .bp = { .index = 0, .active = true } });
  EXPECT_TRUE(dbg.breakpoints[0].active);
}

UTEST_F(dbg, no_files_cursor_actions_are_harmless) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);

  EXPECT_EQ(sp_da_size(dbg.files), (u64)0);
  dbg_apply(&dbg, (act_t) { .kind = ACT_CURSOR_MOVE, .move = { .dy = 1 } });
  dbg_apply(&dbg, (act_t) { .kind = ACT_CURSOR_BOTTOM });
  dbg_apply(&dbg, (act_t) { .kind = ACT_BP_TOGGLE });
  dbg_apply(&dbg, (act_t) { .kind = ACT_CONFIRM });
  EXPECT_EQ(dbg.cursor.line, 0u);
  EXPECT_EQ(sp_da_size(dbg.breakpoints), (u64)0);
}

UTEST_F(dbg, stray_pick_actions_when_closed) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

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
    .keys = "<space>fbzzz<cr><bs><bs><bs>proto<cr>",
    .expect = { .active_file = 1 },
  });
}

UTEST_F(dbg, picker_opens_with_files) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>fb",
    .expect = { .pick_open = true, .pick_selected = "main.c" },
  });
}

UTEST_F(dbg, picker_confirm_opens_file) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>fbproto<cr>",
    .expect = { .active_file = 1 },
  });
}

UTEST_F(dbg, picker_confirm_resets_cursor) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "jjll<space>fbmain<cr>",
    .expect = { .active_file = 2 },
  });
}

UTEST_F(dbg, picker_cancel_keeps_file) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>fbproto<esc>",
    .expect = sp_zero,
  });
}

UTEST_F(dbg, picker_confirm_no_match_stays_open) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>fbzzz<cr>",
    .expect = { .pick_open = true },
  });
}

UTEST_F(dbg, picker_escape_after_failed_confirm) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>fbzzz<cr><esc>j",
    .expect = { .line = 1 },
  });
}

UTEST_F(dbg, picker_prev_selects_second_best) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>fb<c-p><cr>",
    .expect = { .active_file = 1 },
  });
}

UTEST_F(dbg, picker_swallows_hjkl) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>fbjj<esc>",
    .expect = sp_zero,
  });
}

UTEST_F(dbg, reopen_has_no_duplicates) {
  run_dbg_test(&ur, (dbg_test_t) {
    .keys = "<space>fb<esc><space>fbproto<cr>",
    .expect = { .active_file = 1 },
  });
}

#define FS_TEST_MAX_FILES 8

typedef struct {
  const c8* path;
  const c8* content;
  bool exec;
  const c8* link;
} fs_file_t;

typedef struct {
  bool pick_open;
  const c8* labels [FS_TEST_MAX_FILES];
  const c8* selected;
  const c8* active_name;
  const c8* active_text;
  const c8* binary;
  u32 num_files;
} fs_expect_t;

typedef struct {
  const c8* dir;
  fs_file_t files [FS_TEST_MAX_FILES];
  const c8* gitignore;
  const c8* keys;
  fs_expect_t expect;
} fs_test_t;

void run_fs_test(s32* utest_result, fs_test_t t) {
  sp_test_file_manager_t fm = sp_zero;
  sp_test_file_manager_init(&fm);
  sp_str_t root = sp_test_file_create_dir(&fm, t.dir);

  sp_carr_for(t.files, it) {
    if (!t.files[it].path) break;
    sp_str_t path = sp_fs_join_path(fm.mem, root, sp_cstr_as_str(t.files[it].path));
    if (t.files[it].link) {
      ASSERT_EQ(SP_OK, sp_fs_create_sym_link(sp_cstr_as_str(t.files[it].link), path));
      continue;
    }
    sp_test_file_create_ex((sp_test_file_config_t) {
      .path = path,
      .content = t.files[it].content ? sp_cstr_as_str(t.files[it].content) : sp_str_lit("stub\n"),
    });
    if (t.files[it].exec) {
      sp_sys_file_meta_t meta = sp_zero;
      ASSERT_EQ(0, sp_sys_get_path_metadata_s(sp_sys_get_root(0), path, &meta));
      meta.raw_attrs |= 0755;
      ASSERT_EQ(0, sp_sys_chmod_s(sp_sys_get_root(0), path, &meta));
    }
  }
  if (t.gitignore) {
    sp_test_file_create_ex((sp_test_file_config_t) {
      .path = sp_fs_join_path(fm.mem, root, sp_str_lit(".gitignore")),
      .content = sp_cstr_as_str(t.gitignore),
    });
  }

  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.root = sp_str_copy(tc.mem, root);

  in_t in = sp_zero;
  in_init(&in);
  feed_keys(utest_result, &dbg, &in, t.keys);

  EXPECT_EQ_MSG(t.expect.pick_open, dbg.pick.open, "pick open");
  if (t.expect.num_files) {
    EXPECT_EQ_MSG((u64)t.expect.num_files, sp_da_size(dbg.files), "num files");
  }

  if (t.expect.labels[0]) {
    u32 num_labels = 0;
    sp_carr_for(t.expect.labels, it) {
      if (!t.expect.labels[it]) break;
      num_labels++;
    }
    ASSERT_EQ((u64)num_labels, sp_da_size(dbg.pick.matches));
    sp_for(it, num_labels) {
      pick_entry_t* entry = &dbg.pick.entries[dbg.pick.matches[it].entry];
      EXPECT_STREQ(t.expect.labels[it], sp_str_to_cstr(tc.mem, entry->label));
    }
  }

  if (t.expect.selected) {
    pick_entry_t* selected = pick_selected(&dbg.pick);
    ASSERT_NE(selected, SP_NULLPTR);
    EXPECT_STREQ(t.expect.selected, sp_str_to_cstr(tc.mem, selected->label));
  }

  if (t.expect.active_name) {
    EXPECT_STREQ(t.expect.active_name, sp_str_to_cstr(tc.mem, dbg_active_file(&dbg)->name));
  }
  if (t.expect.active_text) {
    EXPECT_STREQ(t.expect.active_text, sp_str_to_cstr(tc.mem, dbg_active_file(&dbg)->text));
  }
  if (t.expect.binary) {
    sp_str_t full = sp_fs_join_path(tc.mem, sp_str_strip_right(root, sp_str_lit("/")), sp_cstr_as_str(t.expect.binary));
    EXPECT_STREQ(sp_str_to_cstr(tc.mem, full), sp_str_to_cstr(tc.mem, dbg.binary));
  }

  sp_test_file_manager_cleanup(&fm);
}

UTEST_F(dbg, fs_lists_files_best_at_bottom) {
  run_fs_test(&ur, (fs_test_t) {
    .dir = "fs_lists",
    .files = {
      { "main.c" },
      { "notes.md" },
      { "sub/util.c" },
    },
    .keys = "<space>ff",
    .expect = {
      .pick_open = true,
      .labels = { "sub/util.c", "notes.md", "main.c" },
      .selected = "main.c",
      .num_files = 3,
    },
  });
}

UTEST_F(dbg, fs_respects_gitignore) {
  run_fs_test(&ur, (fs_test_t) {
    .dir = "fs_gitignore",
    .files = {
      { "main.c" },
      { "debug.log" },
      { "build/gen.c" },
      { ".git/config" },
    },
    .gitignore = "*.log\nbuild/\n",
    .keys = "<space>ff",
    .expect = {
      .pick_open = true,
      .labels = { ".gitignore", "main.c" },
      .selected = "main.c",
    },
  });
}

UTEST_F(dbg, fs_anchored_gitignore_pattern) {
  run_fs_test(&ur, (fs_test_t) {
    .dir = "fs_anchored",
    .files = {
      { "main.c" },
      { "gen/a.c" },
    },
    .gitignore = "/gen\n",
    .keys = "<space>ff",
    .expect = {
      .pick_open = true,
      .labels = { ".gitignore", "main.c" },
      .selected = "main.c",
    },
  });
}

UTEST_F(dbg, fs_confirm_opens_from_disk) {
  run_fs_test(&ur, (fs_test_t) {
    .dir = "fs_open",
    .files = {
      { "main2.c" },
      { "sub/util.c", "u32 util(void) { return 1; }\n" },
    },
    .keys = "<space>ffutil<cr>",
    .expect = {
      .active_name = "util.c",
      .active_text = "u32 util(void) { return 1; }\n",
      .num_files = 4,
    },
  });
}

UTEST_F(dbg, fs_reopen_does_not_duplicate) {
  run_fs_test(&ur, (fs_test_t) {
    .dir = "fs_reopen",
    .files = {
      { "main2.c" },
      { "sub/util.c", "u32 util(void) { return 1; }\n" },
    },
    .keys = "<space>ffutil<cr><space>ffutil<cr>",
    .expect = {
      .active_name = "util.c",
      .num_files = 4,
    },
  });
}

UTEST_F(dbg, fs_cancel_adds_nothing) {
  run_fs_test(&ur, (fs_test_t) {
    .dir = "fs_cancel",
    .files = {
      { "main2.c" },
    },
    .keys = "<space>ff<esc>",
    .expect = {
      .num_files = 3,
    },
  });
}

UTEST_F(dbg, fs_unreadable_confirm_keeps_going) {
  run_fs_test(&ur, (fs_test_t) {
    .dir = "fs_filter_all",
    .files = {
      { "main2.c" },
    },
    .keys = "<space>ffzzz<cr>",
    .expect = {
      .pick_open = true,
      .num_files = 3,
    },
  });
}

UTEST_F(dbg, bin_lists_only_extensionless_elf) {
  run_fs_test(&ur, (fs_test_t) {
    .dir = "bin_lists",
    .files = {
      { "tool", "\x7f" "ELF\x02\x01\x01", .exec = true },
      { "script", "#!/bin/sh\n", .exec = true },
      { "elfy.c", "\x7f" "ELF\x02\x01\x01", .exec = true },
      { "main.c" },
    },
    .keys = "<space>fo",
    .expect = {
      .pick_open = true,
      .labels = { "tool" },
      .selected = "tool",
    },
  });
}

UTEST_F(dbg, bin_skips_elf_without_exec_bit) {
  run_fs_test(&ur, (fs_test_t) {
    .dir = "bin_noexec",
    .files = {
      { "tool", "\x7f" "ELF\x02\x01\x01", .exec = true },
      { "core", "\x7f" "ELF\x02\x01\x01" },
    },
    .keys = "<space>fo",
    .expect = {
      .pick_open = true,
      .labels = { "tool" },
      .selected = "tool",
    },
  });
}

UTEST_F(dbg, bin_scan_ignores_gitignore) {
  run_fs_test(&ur, (fs_test_t) {
    .dir = "bin_gitignore",
    .files = {
      { "build2/tool2", "\x7f" "ELF\x02\x01\x01", .exec = true },
      { "main.c" },
    },
    .gitignore = "build2\n",
    .keys = "<space>fo",
    .expect = {
      .pick_open = true,
      .labels = { "build2/tool2" },
      .selected = "build2/tool2",
    },
  });
}

UTEST_F(dbg, bin_follows_symlink_inside_root) {
  run_fs_test(&ur, (fs_test_t) {
    .dir = "bin_symlink",
    .files = {
      { "out/tool", "\x7f" "ELF\x02\x01\x01", .exec = true },
      { "boot", .link = "out" },
    },
    .keys = "<space>fo",
    .expect = {
      .pick_open = true,
      .labels = { "boot/tool", "out/tool" },
      .selected = "out/tool",
    },
  });
}

UTEST_F(dbg, bin_symlink_cycle_terminates) {
  run_fs_test(&ur, (fs_test_t) {
    .dir = "bin_cycle",
    .files = {
      { "sub/tool", "\x7f" "ELF\x02\x01\x01", .exec = true },
      { "sub/cycle", .link = "../sub" },
      { "self", .link = "." },
    },
    .keys = "<space>fo",
    .expect = {
      .pick_open = true,
      .labels = { "sub/tool" },
      .selected = "sub/tool",
    },
  });
}

UTEST_F(dbg, bin_skips_symlink_outside_root) {
  run_fs_test(&ur, (fs_test_t) {
    .dir = "bin_external",
    .files = {
      { "tool", "\x7f" "ELF\x02\x01\x01", .exec = true },
      { "sys", .link = "/usr/bin" },
    },
    .keys = "<space>fo",
    .expect = {
      .pick_open = true,
      .labels = { "tool" },
      .selected = "tool",
    },
  });
}

UTEST_F(dbg, bin_confirm_sets_session_binary) {
  run_fs_test(&ur, (fs_test_t) {
    .dir = "bin_confirm",
    .files = {
      { "tool", "\x7f" "ELF\x02\x01\x01", .exec = true },
      { "main.c" },
    },
    .keys = "<space>fo<cr>",
    .expect = {
      .binary = "tool",
      .num_files = 3,
    },
  });
}

UTEST_F(dbg, bin_short_file_is_not_elf) {
  run_fs_test(&ur, (fs_test_t) {
    .dir = "bin_short",
    .files = {
      { "stub2", "\x7f" "E", .exec = true },
    },
    .keys = "<space>fo",
    .expect = {
      .pick_open = true,
    },
  });
}

UTEST_F(dbg, preview_reads_and_caches) {
  sp_test_file_manager_t fm = sp_zero;
  sp_test_file_manager_init(&fm);
  sp_str_t root = sp_test_file_create_dir(&fm, "fs_preview");
  sp_test_file_create_ex((sp_test_file_config_t) {
    .path = sp_fs_join_path(fm.mem, root, sp_str_lit("prev.c")),
    .content = sp_str_lit("u32 x;\n"),
  });

  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.root = sp_str_copy(tc.mem, root);

  hl_source_t* source = dbg_preview_path(&dbg, sp_str_lit("prev.c"));
  ASSERT_NE(source, SP_NULLPTR);
  ASSERT_EQ(sp_da_size(source->lines), 1u);
  EXPECT_STREQ("u32 x;", sp_str_to_cstr(tc.mem, source->lines[0].text));

  EXPECT_EQ(source, dbg_preview_path(&dbg, sp_str_lit("prev.c")));
  EXPECT_EQ(dbg_preview_path(&dbg, sp_str_lit("missing.c")), SP_NULLPTR);

  sp_test_file_manager_cleanup(&fm);
}

UTEST_F(dbg, display_path_strips_root) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.root = sp_str_lit("/home/user/proj");

  sp_str_t stripped = dbg_display_path(&dbg, sp_str_lit("/home/user/proj/build/bin/tool"));
  EXPECT_STREQ("build/bin/tool", sp_str_to_cstr(tc.mem, stripped));

  sp_str_t outside = dbg_display_path(&dbg, sp_str_lit("/usr/bin/tool"));
  EXPECT_STREQ("/usr/bin/tool", sp_str_to_cstr(tc.mem, outside));

  sp_str_t sibling = dbg_display_path(&dbg, sp_str_lit("/home/user/proj2/tool"));
  EXPECT_STREQ("/home/user/proj2/tool", sp_str_to_cstr(tc.mem, sibling));
}

UTEST_F(dbg, pick_data_round_trip) {
  u64 data = dbg_pick_data(DBG_PICK_PATH, 7);
  EXPECT_EQ(dbg_pick_kind(data), DBG_PICK_PATH);
  EXPECT_EQ(dbg_pick_index(data), 7u);
}

UTEST_F(dbg, b_toggles_breakpoint_at_cursor) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  in_t in = sp_zero;
  in_init(&in);

  feed_keys(&ur, &dbg, &in, "jjb");
  ASSERT_EQ(sp_da_size(dbg.breakpoints), 1u);
  EXPECT_EQ(dbg.breakpoints[0].file, 0u);
  EXPECT_EQ(dbg.breakpoints[0].line, 3u);
  EXPECT_TRUE(dbg.breakpoints[0].active);

  feed_keys(&ur, &dbg, &in, "b");
  EXPECT_EQ(sp_da_size(dbg.breakpoints), 0u);
}

UTEST_F(dbg, bp_toggle_tracks_file_and_cursor) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  in_t in = sp_zero;
  in_init(&in);

  feed_keys(&ur, &dbg, &in, "b<space>fbproto<cr>jb");
  ASSERT_EQ(sp_da_size(dbg.breakpoints), 2u);
  EXPECT_EQ(dbg.breakpoints[0].file, 0u);
  EXPECT_EQ(dbg.breakpoints[0].line, 1u);
  EXPECT_EQ(dbg.breakpoints[1].file, 1u);
  EXPECT_EQ(dbg.breakpoints[1].line, 2u);
}

UTEST_F(dbg, breakpoint_set_active) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  dbg_toggle_breakpoint(&dbg, 0, 5);
  dbg_breakpoint_set_active(&dbg, 0, false);
  EXPECT_FALSE(dbg.breakpoints[0].active);
  dbg_breakpoint_set_active(&dbg, 0, true);
  EXPECT_TRUE(dbg.breakpoints[0].active);
  dbg_breakpoint_set_active(&dbg, 7, false);
}

UTEST_F(dbg, run_with_missing_binary_is_harmless) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.binary = sp_str_lit("/does/not/exist");

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  dbg_poll(&dbg);

  ASSERT_NE(dbg.bk, SP_NULLPTR);
  EXPECT_EQ(bk_state(dbg.bk), BK_STATE_IDLE);
  bk_free(dbg.bk);
}

#define DBG_FIXTURE_BP_LINE 30

static dbg_watch_t* find_watch(dbg_t* dbg, const c8* name) {
  sp_da_for(dbg->watches, it) {
    if (sp_str_equal(dbg->watches[it].name, sp_cstr_as_str(name))) {
      return &dbg->watches[it];
    }
  }
  return SP_NULLPTR;
}

static bool poll_until(dbg_t* dbg, bk_state_t state) {
  sp_for(it, 1000) {
    dbg_poll(dbg);
    if (bk_state(dbg->bk) == state) return true;
    sp_os_sleep_ms(10);
  }
  return false;
}

UTEST_F(dbg, lldb_run_stops_at_breakpoint_with_locals) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.binary = sp_str_lit(DBG_TEST_FIXTURE_BIN);
  dbg.view_lines = 10;
  dbg.scrolloff = 2;

  dbg_open_path(&dbg, sp_str_lit(DBG_TEST_FIXTURE_SRC));
  u32 file = dbg.active_file;
  dbg_toggle_breakpoint(&dbg, file, DBG_FIXTURE_BP_LINE);

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  dbg_poll(&dbg);
  ASSERT_NE(dbg.bk, SP_NULLPTR);
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));

  EXPECT_EQ(dbg.current_file, file);
  EXPECT_EQ(dbg.current_line, (u32)DBG_FIXTURE_BP_LINE);
  EXPECT_EQ(dbg.cursor.line, (u32)DBG_FIXTURE_BP_LINE - 1);
  EXPECT_EQ(dbg.scroll, 22u);
  EXPECT_EQ(dbg.breakpoints[0].hit_count, 1u);

  dbg_watch_t* x = find_watch(&dbg, "x");
  ASSERT_NE(x, SP_NULLPTR);
  EXPECT_STREQ("3", sp_str_to_cstr(tc.mem, x->value));
  EXPECT_STREQ("int", sp_str_to_cstr(tc.mem, x->type));

  dbg_watch_t* y = find_watch(&dbg, "y");
  ASSERT_NE(y, SP_NULLPTR);
  EXPECT_STREQ("4", sp_str_to_cstr(tc.mem, y->value));

  bk_free(dbg.bk);
}

UTEST_F(dbg, close_buffer_shifts_state) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  in_t in = sp_zero;
  in_init(&in);

  dbg_toggle_breakpoint(&dbg, 0, 5);
  dbg_toggle_breakpoint(&dbg, 1, 8);
  dbg_toggle_breakpoint(&dbg, 2, 2);

  feed_keys(&ur, &dbg, &in, "<space>fd");

  EXPECT_EQ(sp_da_size(dbg.files), 2u);
  EXPECT_STREQ("proto.c", sp_str_to_cstr(tc.mem, dbg_active_file(&dbg)->name));
  ASSERT_EQ(sp_da_size(dbg.breakpoints), 2u);
  EXPECT_EQ(dbg.breakpoints[0].file, 0u);
  EXPECT_EQ(dbg.breakpoints[0].line, 8u);
  EXPECT_EQ(dbg.breakpoints[1].file, 1u);
  EXPECT_EQ(dbg.breakpoints[1].line, 2u);
}

UTEST_F(dbg, close_all_buffers_is_harmless) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  in_t in = sp_zero;
  in_init(&in);

  feed_keys(&ur, &dbg, &in, "<space>fd<space>fd<space>fd<space>fdjjb");
  EXPECT_EQ(sp_da_size(dbg.files), 0u);
  EXPECT_EQ(dbg_active_file(&dbg), SP_NULLPTR);
  EXPECT_EQ(sp_da_size(dbg.breakpoints), 0u);
}

UTEST_F(dbg, set_binary_clears_breakpoints) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  dbg_toggle_breakpoint(&dbg, 0, 5);
  dbg_toggle_breakpoint(&dbg, 1, 8);
  dbg.current_file = 0;
  dbg.current_line = 5;

  dbg_set_binary(&dbg, sp_str_lit("/bin/other"));

  EXPECT_EQ(sp_da_size(dbg.breakpoints), 0u);
  EXPECT_EQ(sp_da_size(dbg.watches), 0u);
  EXPECT_EQ(dbg.current_line, 0u);
  EXPECT_STREQ("/bin/other", sp_str_to_cstr(tc.mem, dbg.binary));
}

UTEST_F(dbg, args_edit_confirm_and_cancel) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  dbg_apply(&dbg, (act_t) { .kind = ACT_ARGS_EDIT });
  EXPECT_TRUE(dbg.edit.open);
  dbg_apply(&dbg, (act_t) { .kind = ACT_EDIT_TEXT, .ch = 'a' });
  dbg_apply(&dbg, (act_t) { .kind = ACT_EDIT_TEXT, .ch = 'x' });
  dbg_apply(&dbg, (act_t) { .kind = ACT_EDIT_BACKSPACE });
  dbg_apply(&dbg, (act_t) { .kind = ACT_EDIT_TEXT, .ch = ' ' });
  dbg_apply(&dbg, (act_t) { .kind = ACT_EDIT_TEXT, .ch = 'b' });
  dbg_apply(&dbg, (act_t) { .kind = ACT_EDIT_CONFIRM });

  EXPECT_FALSE(dbg.edit.open);
  EXPECT_STREQ("a b", sp_str_to_cstr(tc.mem, dbg.args));

  dbg_apply(&dbg, (act_t) { .kind = ACT_ARGS_EDIT });
  dbg_apply(&dbg, (act_t) { .kind = ACT_EDIT_TEXT, .ch = 'z' });
  dbg_apply(&dbg, (act_t) { .kind = ACT_EDIT_CANCEL });
  EXPECT_STREQ("a b", sp_str_to_cstr(tc.mem, dbg.args));
}

UTEST_F(dbg, lldb_next_steps_over) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.binary = sp_str_lit(DBG_TEST_FIXTURE_BIN);

  dbg_open_path(&dbg, sp_str_lit(DBG_TEST_FIXTURE_SRC));
  dbg_toggle_breakpoint(&dbg, dbg.active_file, DBG_FIXTURE_BP_LINE);

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));

  dbg_apply(&dbg, (act_t) { .kind = ACT_NEXT });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));

  EXPECT_EQ(dbg.current_line, (u32)DBG_FIXTURE_BP_LINE + 1);
  dbg_watch_t* total = find_watch(&dbg, "total");
  ASSERT_NE(total, SP_NULLPTR);
  EXPECT_STREQ("7", sp_str_to_cstr(tc.mem, total->value));

  bk_free(dbg.bk);
}

UTEST_F(dbg, lldb_continue_runs_to_exit) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.binary = sp_str_lit(DBG_TEST_FIXTURE_BIN);

  dbg_open_path(&dbg, sp_str_lit(DBG_TEST_FIXTURE_SRC));
  dbg_toggle_breakpoint(&dbg, dbg.active_file, DBG_FIXTURE_BP_LINE);

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));

  dbg_apply(&dbg, (act_t) { .kind = ACT_CONTINUE });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_EXITED));
  EXPECT_EQ(dbg.current_line, 0u);

  bk_free(dbg.bk);
}

UTEST_F(dbg, lldb_run_reruns_while_stopped) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.binary = sp_str_lit(DBG_TEST_FIXTURE_BIN);

  dbg_open_path(&dbg, sp_str_lit(DBG_TEST_FIXTURE_SRC));
  dbg_toggle_breakpoint(&dbg, dbg.active_file, DBG_FIXTURE_BP_LINE);

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  dbg_poll(&dbg);
  EXPECT_EQ(bk_state(dbg.bk), BK_STATE_RUNNING);
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));
  EXPECT_EQ(dbg.current_line, (u32)DBG_FIXTURE_BP_LINE);

  bk_free(dbg.bk);
}

UTEST_F(dbg, lldb_args_reach_process) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.binary = sp_str_lit(DBG_TEST_FIXTURE_BIN);
  dbg.args = sp_str_lit("alpha beta");

  dbg_open_path(&dbg, sp_str_lit(DBG_TEST_FIXTURE_SRC));
  dbg_toggle_breakpoint(&dbg, dbg.active_file, DBG_FIXTURE_BP_LINE);

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));

  dbg_watch_t* argc = find_watch(&dbg, "argc");
  ASSERT_NE(argc, SP_NULLPTR);
  EXPECT_STREQ("3", sp_str_to_cstr(tc.mem, argc->value));

  bk_free(dbg.bk);
}

UTEST_F(dbg, lldb_run_without_breakpoints_exits) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.binary = sp_str_lit(DBG_TEST_FIXTURE_BIN);

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  dbg_poll(&dbg);
  ASSERT_NE(dbg.bk, SP_NULLPTR);
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_EXITED));

  EXPECT_EQ(dbg.current_line, 0u);
  EXPECT_EQ(sp_da_size(dbg.watches), 0u);

  bk_free(dbg.bk);
}

UTEST_F(dbg, watch_edit_confirm_adds_expr) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  in_t in = sp_zero;
  in_init(&in);

  feed_keys(&ur, &dbg, &in, "wx+y<cr>");
  EXPECT_FALSE(dbg.edit.open);
  ASSERT_EQ(sp_da_size(dbg.exprs), 1u);
  EXPECT_STREQ("x+y", sp_str_to_cstr(tc.mem, dbg.exprs[0]));
}

UTEST_F(dbg, watch_edit_cancel_adds_nothing) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  in_t in = sp_zero;
  in_init(&in);

  feed_keys(&ur, &dbg, &in, "wx<esc>w<cr>");
  EXPECT_FALSE(dbg.edit.open);
  EXPECT_EQ(sp_da_size(dbg.exprs), 0u);
}

UTEST_F(dbg, watch_edit_does_not_clobber_args) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.args = sp_str_lit("alpha");

  in_t in = sp_zero;
  in_init(&in);

  feed_keys(&ur, &dbg, &in, "wx+y<cr>");
  EXPECT_STREQ("alpha", sp_str_to_cstr(tc.mem, dbg.args));
}

UTEST_F(dbg, lldb_expr_watch_evaluates) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.binary = sp_str_lit(DBG_TEST_FIXTURE_BIN);

  dbg_open_path(&dbg, sp_str_lit(DBG_TEST_FIXTURE_SRC));
  dbg_toggle_breakpoint(&dbg, dbg.active_file, DBG_FIXTURE_BP_LINE);
  dbg_watch_expr_add(&dbg, sp_str_lit("x + y"));

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));

  dbg_watch_t* expr = find_watch(&dbg, "x + y");
  ASSERT_NE(expr, SP_NULLPTR);
  EXPECT_STREQ("7", sp_str_to_cstr(tc.mem, expr->value));
  EXPECT_STREQ("int", sp_str_to_cstr(tc.mem, expr->type));

  bk_free(dbg.bk);
}

UTEST_F(dbg, lldb_expr_watch_via_keys_while_stopped) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.binary = sp_str_lit(DBG_TEST_FIXTURE_BIN);

  in_t in = sp_zero;
  in_init(&in);

  dbg_open_path(&dbg, sp_str_lit(DBG_TEST_FIXTURE_SRC));
  dbg_toggle_breakpoint(&dbg, dbg.active_file, DBG_FIXTURE_BP_LINE);

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));

  feed_keys(&ur, &dbg, &in, "wx*2<cr>");

  dbg_watch_t* expr = find_watch(&dbg, "x*2");
  ASSERT_NE(expr, SP_NULLPTR);
  EXPECT_STREQ("6", sp_str_to_cstr(tc.mem, expr->value));

  bk_free(dbg.bk);
}

UTEST_F(dbg, lldb_expr_watch_error_is_marked) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.binary = sp_str_lit(DBG_TEST_FIXTURE_BIN);

  dbg_open_path(&dbg, sp_str_lit(DBG_TEST_FIXTURE_SRC));
  dbg_toggle_breakpoint(&dbg, dbg.active_file, DBG_FIXTURE_BP_LINE);
  dbg_watch_expr_add(&dbg, sp_str_lit("no_such_symbol_zzz"));

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));

  dbg_watch_t* expr = find_watch(&dbg, "no_such_symbol_zzz");
  ASSERT_NE(expr, SP_NULLPTR);
  EXPECT_STREQ("<error>", sp_str_to_cstr(tc.mem, expr->value));

  bk_free(dbg.bk);
}

UTEST_F(dbg, lldb_viz_sp_str_summary) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.binary = sp_str_lit(DBG_TEST_FIXTURE_BIN);

  dbg_viz_load(&dbg, sp_str_lit(DBG_TEST_VIZ_DIR));
  ASSERT_NE(dbg.viz, SP_NULLPTR);
  ASSERT_GT(viz_num_modules(dbg.viz), 0u);

  dbg_open_path(&dbg, sp_str_lit(DBG_TEST_FIXTURE_SRC));
  dbg_toggle_breakpoint(&dbg, dbg.active_file, DBG_FIXTURE_BP_LINE);

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));

  dbg_watch_t* str = find_watch(&dbg, "str");
  ASSERT_NE(str, SP_NULLPTR);
  EXPECT_STREQ("sp_str_t", sp_str_to_cstr(tc.mem, str->type));
  EXPECT_STREQ("\"hello\"", sp_str_to_cstr(tc.mem, str->value));

  dbg_watch_t* x = find_watch(&dbg, "x");
  ASSERT_NE(x, SP_NULLPTR);
  EXPECT_STREQ("3", sp_str_to_cstr(tc.mem, x->value));

  bk_free(dbg.bk);
}

static u32 find_watch_index(dbg_t* dbg, const c8* name) {
  sp_da_for(dbg->watches, it) {
    if (sp_str_equal(dbg->watches[it].name, sp_cstr_as_str(name))) {
      return (u32)it;
    }
  }
  return (u32)sp_da_size(dbg->watches);
}

UTEST_F(dbg, lldb_watch_toggle_raw_persists_and_reverts) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.binary = sp_str_lit(DBG_TEST_FIXTURE_BIN);

  dbg_viz_load(&dbg, sp_str_lit(DBG_TEST_VIZ_DIR));
  ASSERT_NE(dbg.viz, SP_NULLPTR);

  dbg_open_path(&dbg, sp_str_lit(DBG_TEST_FIXTURE_SRC));
  dbg_toggle_breakpoint(&dbg, dbg.active_file, DBG_FIXTURE_BP_LINE);

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));

  u32 index = find_watch_index(&dbg, "str");
  ASSERT_LT(index, (u32)sp_da_size(dbg.watches));
  EXPECT_STREQ("\"hello\"", sp_str_to_cstr(tc.mem, dbg.watches[index].value));

  dbg_apply(&dbg, (act_t) { .kind = ACT_WATCH_TOGGLE, .watch = { .index = index } });
  EXPECT_STREQ("{...}", sp_str_to_cstr(tc.mem, dbg.watches[index].value));

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));

  index = find_watch_index(&dbg, "str");
  ASSERT_LT(index, (u32)sp_da_size(dbg.watches));
  EXPECT_STREQ("{...}", sp_str_to_cstr(tc.mem, dbg.watches[index].value));

  dbg_apply(&dbg, (act_t) { .kind = ACT_WATCH_TOGGLE, .watch = { .index = index } });
  EXPECT_STREQ("\"hello\"", sp_str_to_cstr(tc.mem, dbg.watches[index].value));

  bk_free(dbg.bk);
}

UTEST_F(dbg, lldb_viz_derefs_pointers) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.binary = sp_str_lit(DBG_TEST_FIXTURE_BIN);

  dbg_viz_load(&dbg, sp_str_lit(DBG_TEST_VIZ_DIR));
  ASSERT_NE(dbg.viz, SP_NULLPTR);

  dbg_open_path(&dbg, sp_str_lit(DBG_TEST_FIXTURE_SRC));
  dbg_toggle_breakpoint(&dbg, dbg.active_file, DBG_FIXTURE_BP_LINE);

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));

  u32 index = find_watch_index(&dbg, "ptr");
  ASSERT_LT(index, (u32)sp_da_size(dbg.watches));
  EXPECT_STREQ("sp_str_t *", sp_str_to_cstr(tc.mem, dbg.watches[index].type));
  EXPECT_STREQ("\"hello\"", sp_str_to_cstr(tc.mem, dbg.watches[index].value));

  dbg_apply(&dbg, (act_t) { .kind = ACT_WATCH_TOGGLE, .watch = { .index = index } });
  EXPECT_TRUE(sp_str_starts_with(dbg.watches[index].value, sp_str_lit("0x")));

  dbg_apply(&dbg, (act_t) { .kind = ACT_WATCH_TOGGLE, .watch = { .index = index } });
  EXPECT_STREQ("\"hello\"", sp_str_to_cstr(tc.mem, dbg.watches[index].value));

  bk_free(dbg.bk);
}

static void run_to_fixture_bp(s32* utest_result, dbg_t* dbg) {
  dbg_init(dbg, tc.mem, tc.intern);
  dbg_demo(dbg);
  dbg->binary = sp_str_lit(DBG_TEST_FIXTURE_BIN);

  dbg_viz_load(dbg, sp_str_lit(DBG_TEST_VIZ_DIR));
  ASSERT_NE(dbg->viz, SP_NULLPTR);

  dbg_open_path(dbg, sp_str_lit(DBG_TEST_FIXTURE_SRC));
  dbg_toggle_breakpoint(dbg, dbg->active_file, DBG_FIXTURE_BP_LINE);

  dbg_apply(dbg, (act_t) { .kind = ACT_RUN });
  ASSERT_TRUE(poll_until(dbg, BK_STATE_STOPPED));
}

UTEST_F(dbg, viz_sp_da_lens_summarizes_and_expands) {
  dbg_t dbg = sp_zero;
  run_to_fixture_bp(utest_result, &dbg);

  // sp_da(T) erases to T*, so only the lens can bind the module
  dbg_watch_set_viz(&dbg, wid_local(dbg.wids, sp_str_lit("nums")), sp_str_lit("sp_da"));

  u32 index = find_watch_index(&dbg, "nums");
  ASSERT_LT(index, (u32)sp_da_size(dbg.watches));
  EXPECT_STREQ("[5] {10, 20, 30, 40, ...}", sp_str_to_cstr(tc.mem, dbg.watches[index].value));
  EXPECT_TRUE(dbg.watches[index].expandable);
  EXPECT_FALSE(dbg.watches[index].expanded);

  u64 rows = sp_da_size(dbg.watches);
  dbg_apply(&dbg, (act_t) { .kind = ACT_WATCH_EXPAND, .watch = { .index = index } });

  index = find_watch_index(&dbg, "nums");
  ASSERT_LT(index + 5, (u32)sp_da_size(dbg.watches));
  EXPECT_TRUE(dbg.watches[index].expanded);
  EXPECT_EQ(sp_da_size(dbg.watches), rows + 5);
  EXPECT_EQ(dbg.watch_total, rows + 5);

  EXPECT_STREQ("[0]", sp_str_to_cstr(tc.mem, dbg.watches[index + 1].name));
  EXPECT_STREQ("10", sp_str_to_cstr(tc.mem, dbg.watches[index + 1].value));
  EXPECT_EQ(dbg.watches[index + 1].depth, 1u);
  EXPECT_STREQ("[4]", sp_str_to_cstr(tc.mem, dbg.watches[index + 5].name));
  EXPECT_STREQ("50", sp_str_to_cstr(tc.mem, dbg.watches[index + 5].value));

  dbg_apply(&dbg, (act_t) { .kind = ACT_WATCH_EXPAND, .watch = { .index = index } });
  EXPECT_EQ(sp_da_size(dbg.watches), rows);

  bk_free(dbg.bk);
}

UTEST_F(dbg, watch_window_virtualizes_rows) {
  dbg_t dbg = sp_zero;
  run_to_fixture_bp(utest_result, &dbg);

  dbg_watch_set_viz(&dbg, wid_local(dbg.wids, sp_str_lit("nums")), sp_str_lit("sp_da"));
  u32 index = find_watch_index(&dbg, "nums");
  ASSERT_LT(index, (u32)sp_da_size(dbg.watches));
  dbg_apply(&dbg, (act_t) { .kind = ACT_WATCH_EXPAND, .watch = { .index = index } });
  u64 total = dbg.watch_total;

  // a two-row window over the middle of the expansion materializes only
  // those two elements
  dbg_watch_window(&dbg, index + 2, 2);
  ASSERT_EQ(sp_da_size(dbg.watches), (u64)2);
  EXPECT_STREQ("[1]", sp_str_to_cstr(tc.mem, dbg.watches[0].name));
  EXPECT_STREQ("20", sp_str_to_cstr(tc.mem, dbg.watches[0].value));
  EXPECT_STREQ("[2]", sp_str_to_cstr(tc.mem, dbg.watches[1].name));
  EXPECT_STREQ("30", sp_str_to_cstr(tc.mem, dbg.watches[1].value));
  EXPECT_EQ(dbg.watch_first, (u64)index + 2);
  EXPECT_EQ(dbg.watch_total, total);

  bk_free(dbg.bk);
}

UTEST_F(dbg, watch_expands_struct_members) {
  dbg_t dbg = sp_zero;
  run_to_fixture_bp(utest_result, &dbg);

  u32 index = find_watch_index(&dbg, "str");
  ASSERT_LT(index, (u32)sp_da_size(dbg.watches));
  EXPECT_TRUE(dbg.watches[index].expandable);

  dbg_apply(&dbg, (act_t) { .kind = ACT_WATCH_EXPAND, .watch = { .index = index } });

  index = find_watch_index(&dbg, "str");
  ASSERT_LT(index + 2, (u32)sp_da_size(dbg.watches));
  EXPECT_STREQ("data", sp_str_to_cstr(tc.mem, dbg.watches[index + 1].name));
  EXPECT_EQ(dbg.watches[index + 1].depth, 1u);
  EXPECT_STREQ("len", sp_str_to_cstr(tc.mem, dbg.watches[index + 2].name));
  EXPECT_STREQ("5", sp_str_to_cstr(tc.mem, dbg.watches[index + 2].value));

  bk_free(dbg.bk);
}

UTEST_F(dbg, watch_toggle_out_of_range_is_harmless) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  dbg_apply(&dbg, (act_t) { .kind = ACT_WATCH_TOGGLE, .watch = { .index = 3 } });
  EXPECT_EQ(sp_da_size(dbg.watches), 0u);
}

UTEST_F(dbg, lldb_viz_applies_to_expr_watches) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.binary = sp_str_lit(DBG_TEST_FIXTURE_BIN);

  dbg_viz_load(&dbg, sp_str_lit(DBG_TEST_VIZ_DIR));
  ASSERT_NE(dbg.viz, SP_NULLPTR);

  dbg_open_path(&dbg, sp_str_lit(DBG_TEST_FIXTURE_SRC));
  dbg_toggle_breakpoint(&dbg, dbg.active_file, DBG_FIXTURE_BP_LINE);
  dbg_watch_expr_add(&dbg, sp_str_lit("str"));

  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));

  sp_da_for(dbg.watches, it) {
    if (!sp_str_equal_cstr(dbg.watches[it].name, "str")) continue;
    EXPECT_STREQ("\"hello\"", sp_str_to_cstr(tc.mem, dbg.watches[it].value));
  }

  bk_free(dbg.bk);
}

UTEST_F(dbg, wid_interns_and_displays_paths) {
  wid_table_t* wids = wid_table_new(tc.mem, tc.intern);

  wid_t str = wid_local(wids, sp_str_lit("str"));
  ASSERT_NE(str, 0u);
  EXPECT_EQ(str, wid_local(wids, sp_str_lit("str")));
  EXPECT_EQ(wid_parent(wids, str), 0u);
  EXPECT_STREQ("str", sp_str_to_cstr(tc.mem, wid_display(wids, str)));

  // same name as a local, but a different root kind is a different identity
  wid_t expr = wid_expr(wids, sp_str_lit("str"));
  EXPECT_NE(expr, str);

  wid_t len = wid_child(wids, str, WID_MEMBER, 1, sp_str_lit("len"));
  ASSERT_NE(len, 0u);
  EXPECT_EQ(len, wid_child(wids, str, WID_MEMBER, 1, sp_str_lit("len")));
  EXPECT_EQ(wid_parent(wids, len), str);
  EXPECT_EQ(wid_index(wids, len), 1u);
  EXPECT_EQ(wid_kind(wids, len), WID_MEMBER);
  EXPECT_STREQ("str.len", sp_str_to_cstr(tc.mem, wid_display(wids, len)));

  wid_t nums = wid_local(wids, sp_str_lit("nums"));
  wid_t third = wid_child(wids, nums, WID_INDEX, 2, sp_zero_s(sp_str_t));
  EXPECT_STREQ("nums[2]", sp_str_to_cstr(tc.mem, wid_display(wids, third)));

  wid_t ptr = wid_local(wids, sp_str_lit("ptr"));
  wid_t pointee = wid_child(wids, ptr, WID_DEREF, 0, sp_str_lit("*ptr"));
  wid_t pointee_len = wid_child(wids, pointee, WID_MEMBER, 1, sp_str_lit("len"));
  EXPECT_STREQ("(*ptr).len", sp_str_to_cstr(tc.mem, wid_display(wids, pointee_len)));
}

UTEST_F(dbg, series_ring_wraps_and_keeps_ticks) {
  series_store_t* series = series_new(tc.mem);
  wid_table_t* wids = wid_table_new(tc.mem, tc.intern);
  wid_t x = wid_local(wids, sp_str_lit("x"));

  EXPECT_EQ(series_count(series, x), 0u);

  sp_for(it, SERIES_CAP + 10) {
    series_advance(series);
    series_push(series, x, (bk_num_t) { .kind = BK_NUM_F64, .f = (f64)it });
  }

  EXPECT_EQ(series_count(series, x), (u32)SERIES_CAP);
  series_sample_t oldest = series_at(series, x, 0);
  EXPECT_EQ(oldest.tick, 11u);
  EXPECT_EQ(oldest.num.f, 10.0);
  series_sample_t newest = series_at(series, x, SERIES_CAP - 1);
  EXPECT_EQ(newest.tick, (u32)(SERIES_CAP + 10));
  EXPECT_EQ(newest.num.f, (f64)(SERIES_CAP + 9));
  EXPECT_EQ(series_sample_f64(newest), (f64)(SERIES_CAP + 9));

  // pointers keep their exact bits; doubles would round past 2^53
  wid_t p = wid_local(wids, sp_str_lit("p"));
  series_push(series, p, (bk_num_t) { .kind = BK_NUM_U64, .u = (1ull << 53) + 1 });
  EXPECT_EQ(series_at(series, p, 0).num.u, (1ull << 53) + 1);

  series_clear(series);
  EXPECT_EQ(series_count(series, x), 0u);
  EXPECT_EQ(series_tick(series), 0u);
}

UTEST_F(dbg, lldb_history_samples_scalars_across_stops) {
  dbg_t dbg = sp_zero;
  run_to_fixture_bp(utest_result, &dbg);

  // one stop, one tick; scalars and struct members have one sample each
  EXPECT_EQ(series_tick(dbg.series), 1u);

  wid_t x = wid_local(dbg.wids, sp_str_lit("x"));
  ASSERT_EQ(series_count(dbg.series, x), 1u);
  EXPECT_EQ(series_at(dbg.series, x, 0).tick, 1u);
  EXPECT_EQ(series_at(dbg.series, x, 0).num.kind, BK_NUM_S64);
  EXPECT_EQ(series_at(dbg.series, x, 0).num.s, 3);

  wid_t str = wid_local(dbg.wids, sp_str_lit("str"));
  wid_t len = wid_child(dbg.wids, str, WID_MEMBER, 1, sp_str_lit("len"));
  ASSERT_EQ(series_count(dbg.series, len), 1u);
  EXPECT_EQ(series_at(dbg.series, len, 0).num.kind, BK_NUM_U64);
  EXPECT_EQ(series_at(dbg.series, len, 0).num.u, 5u);

  // pointers are sampled by address, exactly
  wid_t ptr = wid_local(dbg.wids, sp_str_lit("ptr"));
  ASSERT_EQ(series_count(dbg.series, ptr), 1u);
  EXPECT_EQ(series_at(dbg.series, ptr, 0).num.kind, BK_NUM_U64);
  EXPECT_NE(series_at(dbg.series, ptr, 0).num.u, 0u);

  dbg_apply(&dbg, (act_t) { .kind = ACT_NEXT });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));

  EXPECT_EQ(series_tick(dbg.series), 2u);
  ASSERT_EQ(series_count(dbg.series, x), 2u);
  EXPECT_EQ(series_at(dbg.series, x, 1).tick, 2u);
  EXPECT_EQ(series_at(dbg.series, x, 1).num.s, 3);

  // ptr holds &str at both stops
  ASSERT_EQ(series_count(dbg.series, ptr), 2u);
  EXPECT_EQ(series_at(dbg.series, ptr, 1).num.u, series_at(dbg.series, ptr, 0).num.u);

  // total is assigned by the stepped-over line, so its second sample is 7
  wid_t total = wid_local(dbg.wids, sp_str_lit("total"));
  ASSERT_EQ(series_count(dbg.series, total), 2u);
  EXPECT_EQ(series_at(dbg.series, total, 1).num.s, 7);

  // rerunning clears history back to tick zero, then the stop samples anew
  dbg_apply(&dbg, (act_t) { .kind = ACT_RUN });
  ASSERT_TRUE(poll_until(&dbg, BK_STATE_STOPPED));
  EXPECT_EQ(series_tick(dbg.series), 1u);
  EXPECT_EQ(series_count(dbg.series, x), 1u);

  bk_free(dbg.bk);
}

UTEST_F(dbg, lldb_expand_and_viz_key_by_identity) {
  dbg_t dbg = sp_zero;
  run_to_fixture_bp(utest_result, &dbg);

  // expansion state set through actions round-trips through the id map
  u32 index = find_watch_index(&dbg, "str");
  ASSERT_LT(index, (u32)sp_da_size(dbg.watches));
  wid_t str = wid_local(dbg.wids, sp_str_lit("str"));
  EXPECT_EQ(dbg.watches[index].id, str);

  dbg_apply(&dbg, (act_t) { .kind = ACT_WATCH_EXPAND, .watch = { .index = index } });
  bool* expanded = sp_ht_getp(dbg.watch_expands, str);
  ASSERT_NE(expanded, SP_NULLPTR);
  EXPECT_TRUE(*expanded);

  // the materialized member row carries the structured child identity
  index = find_watch_index(&dbg, "str");
  wid_t len = wid_child(dbg.wids, str, WID_MEMBER, 1, sp_str_lit("len"));
  EXPECT_EQ(dbg.watches[index + 2].id, len);

  bk_free(dbg.bk);
}

#define DBG_TEST_MAX_STEPS 8
#define DBG_TEST_MAX_FRAMES 4
#define DBG_TEST_MAX_STEP_WATCHES 4

typedef struct {
  act_t act;
  bk_state_t wait;
  u32 sleep_ms;
} dbg_step_t;

typedef struct {
  const c8* name;
  const c8* value;
} dbg_step_watch_t;

typedef struct {
  bk_state_t state;
  u32 line;
  u32 frame_active;
  u32 min_frames;
  const c8* frames [DBG_TEST_MAX_FRAMES];
  dbg_step_watch_t watches [DBG_TEST_MAX_STEP_WATCHES];
} dbg_step_expect_t;

typedef struct {
  const c8* args;
  u32 bp_line;
  dbg_step_t steps [DBG_TEST_MAX_STEPS];
  dbg_step_expect_t expect;
} dbg_step_test_t;

void run_dbg_step_test(s32* utest_result, dbg_step_test_t t) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);
  dbg.binary = sp_str_lit(DBG_TEST_FIXTURE_BIN);
  if (t.args) {
    dbg.args = sp_cstr_as_str(t.args);
  }

  dbg_open_path(&dbg, sp_str_lit(DBG_TEST_FIXTURE_SRC));
  if (t.bp_line) {
    dbg_toggle_breakpoint(&dbg, dbg.active_file, t.bp_line);
  }

  sp_carr_for(t.steps, it) {
    dbg_step_t* step = &t.steps[it];
    if (step->act.kind == ACT_NONE && !step->wait && !step->sleep_ms) break;
    if (step->sleep_ms) {
      sp_os_sleep_ms(step->sleep_ms);
    }
    if (step->act.kind != ACT_NONE) {
      dbg_apply(&dbg, step->act);
      dbg_poll(&dbg);
    }
    if (step->wait) {
      ASSERT_TRUE(poll_until(&dbg, step->wait));
    }
  }

  ASSERT_NE(dbg.bk, SP_NULLPTR);
  EXPECT_EQ_MSG((u32)t.expect.state, (u32)bk_state(dbg.bk), "state");
  if (t.expect.line) {
    EXPECT_EQ_MSG(t.expect.line, dbg.current_line, "current line");
  }
  EXPECT_EQ_MSG(t.expect.frame_active, dbg.frame_active, "active frame");
  if (t.expect.min_frames) {
    EXPECT_GE_MSG((u32)sp_da_size(dbg.frames), t.expect.min_frames, "frame count");
  }

  sp_carr_for(t.expect.frames, ft) {
    if (!t.expect.frames[ft]) break;
    ASSERT_LT((u64)ft, sp_da_size(dbg.frames));
    EXPECT_STREQ(t.expect.frames[ft], sp_str_to_cstr(tc.mem, dbg.frames[ft].function));
  }

  sp_carr_for(t.expect.watches, wt) {
    if (!t.expect.watches[wt].name) break;
    dbg_watch_t* watch = find_watch(&dbg, t.expect.watches[wt].name);
    ASSERT_NE(watch, SP_NULLPTR);
    EXPECT_STREQ(t.expect.watches[wt].value, sp_str_to_cstr(tc.mem, watch->value));
  }

  bk_free(dbg.bk);
}

UTEST_F(dbg, lldb_step_in_enters_callee) {
  run_dbg_step_test(&ur, (dbg_step_test_t) {
    .bp_line = DBG_FIXTURE_BP_LINE,
    .steps = {
      { .act = { .kind = ACT_RUN }, .wait = BK_STATE_STOPPED },
      { .act = { .kind = ACT_STEP_IN }, .wait = BK_STATE_STOPPED },
    },
    .expect = {
      .state = BK_STATE_STOPPED,
      .line = 19,
      .min_frames = 2,
      .frames = { "add", "main" },
      .watches = { { "a", "3" }, { "b", "4" } },
    },
  });
}

UTEST_F(dbg, lldb_step_out_returns_to_caller) {
  run_dbg_step_test(&ur, (dbg_step_test_t) {
    .bp_line = DBG_FIXTURE_BP_LINE,
    .steps = {
      { .act = { .kind = ACT_RUN }, .wait = BK_STATE_STOPPED },
      { .act = { .kind = ACT_STEP_IN }, .wait = BK_STATE_STOPPED },
      { .act = { .kind = ACT_STEP_OUT }, .wait = BK_STATE_STOPPED },
    },
    .expect = {
      .state = BK_STATE_STOPPED,
      .line = DBG_FIXTURE_BP_LINE,
      .min_frames = 1,
      .frames = { "main" },
      .watches = { { "x", "3" }, { "y", "4" } },
    },
  });
}

UTEST_F(dbg, lldb_frame_select_shows_caller_locals) {
  run_dbg_step_test(&ur, (dbg_step_test_t) {
    .bp_line = DBG_FIXTURE_BP_LINE,
    .steps = {
      { .act = { .kind = ACT_RUN }, .wait = BK_STATE_STOPPED },
      { .act = { .kind = ACT_STEP_IN }, .wait = BK_STATE_STOPPED },
      { .act = { .kind = ACT_FRAME_SELECT, .frame = { .index = 1 } } },
    },
    .expect = {
      .state = BK_STATE_STOPPED,
      .line = DBG_FIXTURE_BP_LINE,
      .frame_active = 1,
      .min_frames = 2,
      .frames = { "add", "main" },
      .watches = { { "x", "3" }, { "y", "4" } },
    },
  });
}

UTEST_F(dbg, lldb_pause_stops_running_process) {
  run_dbg_step_test(&ur, (dbg_step_test_t) {
    .args = "spin",
    .steps = {
      { .act = { .kind = ACT_RUN } },
      { .act = { .kind = ACT_PAUSE }, .wait = BK_STATE_STOPPED, .sleep_ms = 200 },
    },
    .expect = {
      .state = BK_STATE_STOPPED,
      .min_frames = 1,
      .frames = { "main" },
    },
  });
}

UTEST_F(dbg, lldb_stop_resets_active_frame) {
  run_dbg_step_test(&ur, (dbg_step_test_t) {
    .bp_line = DBG_FIXTURE_BP_LINE,
    .steps = {
      { .act = { .kind = ACT_RUN }, .wait = BK_STATE_STOPPED },
      { .act = { .kind = ACT_STEP_IN }, .wait = BK_STATE_STOPPED },
      { .act = { .kind = ACT_FRAME_SELECT, .frame = { .index = 1 } } },
      { .act = { .kind = ACT_NEXT }, .wait = BK_STATE_STOPPED },
    },
    .expect = {
      .state = BK_STATE_STOPPED,
      .min_frames = 1,
    },
  });
}

UTEST_F(dbg, frame_actions_without_backend_are_harmless) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  dbg_apply(&dbg, (act_t) { .kind = ACT_STEP_IN });
  dbg_apply(&dbg, (act_t) { .kind = ACT_STEP_OUT });
  dbg_apply(&dbg, (act_t) { .kind = ACT_PAUSE });
  dbg_apply(&dbg, (act_t) { .kind = ACT_FRAME_SELECT, .frame = { .index = 3 } });

  EXPECT_EQ(dbg.bk, SP_NULLPTR);
  EXPECT_EQ(sp_da_size(dbg.frames), 0u);
  EXPECT_EQ(dbg.frame_active, 0u);
}

UTEST_F(dbg, stack_panel_cursor_moves_and_clamps) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  sp_for(it, 3) {
    dbg_frame_t frame = {
      .function = sp_str_lit("fn"),
      .file = sp_str_lit("f.c"),
      .line = (u32)it + 1,
    };
    sp_da_push(dbg.frames, frame);
  }

  dbg.panel = DBG_PANEL_STACK;
  dbg_apply(&dbg, (act_t) { .kind = ACT_CURSOR_MOVE, .move = { .dy = 1 } });
  EXPECT_EQ(dbg.frame_cursor, 1u);
  dbg_apply(&dbg, (act_t) { .kind = ACT_CURSOR_BOTTOM });
  EXPECT_EQ(dbg.frame_cursor, 2u);
  dbg_apply(&dbg, (act_t) { .kind = ACT_CURSOR_MOVE, .move = { .dy = 1 } });
  EXPECT_EQ(dbg.frame_cursor, 2u);
  dbg_apply(&dbg, (act_t) { .kind = ACT_CURSOR_TOP });
  EXPECT_EQ(dbg.frame_cursor, 0u);
  dbg_apply(&dbg, (act_t) { .kind = ACT_CURSOR_MOVE, .move = { .dy = -1 } });
  EXPECT_EQ(dbg.frame_cursor, 0u);
}

UTEST_F(dbg, picker_entries_carry_file_payload) {
  dbg_t dbg = sp_zero;
  dbg_init(&dbg, tc.mem, tc.intern);
  dbg_demo(&dbg);

  dbg_apply(&dbg, (act_t) { .kind = ACT_PICK_FILES });

  ASSERT_EQ(sp_da_size(dbg.pick.entries), sp_da_size(dbg.files));
  sp_da_for(dbg.pick.entries, it) {
    pick_entry_t* entry = &dbg.pick.entries[it];
    EXPECT_TRUE(sp_str_equal(entry->label, dbg.files[it].name));
    EXPECT_TRUE(sp_str_equal(entry->preview, dbg.files[it].text));
    EXPECT_EQ(entry->data, (u64)it);
  }
}
