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
#include "gen/state.gen.h"

UTEST_STATE();

typedef struct {
  sp_mem_t mem;
  sp_intern_t* intern;
} proj_test_ctx_t;

static proj_test_ctx_t tc;

s32 main(s32 argc, const c8** argv) {
  sp_mem_heap_t* heap = sp_mem_heap_new();
  tc.mem = sp_mem_heap_as_allocator(heap);
  tc.intern = sp_intern_new(tc.mem);
  return utest_main(argc, argv);
}

#define PROJ_TEST_MAX_FILES 8
#define PROJ_TEST_SOURCE "u32 a;\nu32 b;\nu32 c;\nu32 d;\n"

typedef struct {
  const c8* path;
  const c8* content;
} proj_file_t;

typedef struct {
  u32 num_projects;
  u32 num_breakpoints;
  u32 bp_line;
  const c8* expr;
  u32 line;
  const c8* active_name;
  bool pick_open;
  const c8* selected;
  const c8* binary;
} proj_expect_t;

typedef struct {
  const c8* dir;
  proj_file_t files [PROJ_TEST_MAX_FILES];
  const c8* seed;
  const c8* binary;
  const c8* keys;
  const c8* binary2;
  const c8* keys2;
  proj_expect_t expect;
} proj_test_t;

UTEST_EMPTY_FIXTURE(proj)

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
    dbg_scan_finish(dbg);
  }
}

static sp_str_t proj_test_bin(sp_str_t root, const c8* binary) {
  return sp_fs_join_path(tc.mem, sp_str_strip_right(root, sp_str_lit("/")), sp_cstr_as_str(binary));
}

void proj_test_session(s32* utest_result, dbg_t* dbg, sp_str_t root, const c8* binary, sp_str_t state_path, const c8* keys) {
  dbg_init(dbg, tc.mem, tc.intern);
  dbg_demo(dbg);
  dbg->root = sp_str_copy(tc.mem, root);
  dbg->binary = proj_test_bin(root, binary);
  proj_attach(dbg, state_path);

  if (keys) {
    in_t in = sp_zero;
    in_init(&in);
    feed_keys(utest_result, dbg, &in, keys);
  }
}

void run_proj_test(s32* utest_result, proj_test_t t) {
  sp_test_file_manager_t fm = sp_zero;
  sp_test_file_manager_init(&fm);
  sp_str_t root = sp_str_copy(tc.mem, sp_test_file_create_dir(&fm, t.dir));

  sp_carr_for(t.files, it) {
    if (!t.files[it].path) break;
    sp_test_file_create_ex((sp_test_file_config_t) {
      .path = sp_fs_join_path(fm.mem, root, sp_cstr_as_str(t.files[it].path)),
      .content = t.files[it].content ? sp_cstr_as_str(t.files[it].content) : sp_str_lit(PROJ_TEST_SOURCE),
    });
  }

  sp_str_t state_path = sp_fs_join_path(tc.mem, root, sp_str_lit("state/state.json"));
  if (t.seed) {
    sp_test_file_create_ex((sp_test_file_config_t) {
      .path = state_path,
      .content = sp_cstr_as_str(t.seed),
    });
  }

  const c8* binary = t.binary ? t.binary : "bin";
  dbg_t one = sp_zero;
  proj_test_session(utest_result, &one, root, binary, state_path, t.keys);

  dbg_t two = sp_zero;
  proj_test_session(utest_result, &two, root, t.binary2 ? t.binary2 : binary, state_path, t.keys2);

  if (t.expect.num_projects) {
    sp_str_t json = sp_zero;
    ASSERT_FALSE(sp_io_read_file(tc.mem, state_path, &json));
    state_t state = sp_zero;
    ASSERT_TRUE(state_read(tc.mem, json, &state));
    EXPECT_EQ_MSG((u64)t.expect.num_projects, sp_da_size(state.projects), "num projects");
  }

  if (t.expect.num_breakpoints) {
    ASSERT_EQ((u64)t.expect.num_breakpoints, sp_da_size(two.breakpoints));
    EXPECT_EQ_MSG(t.expect.bp_line, two.breakpoints[0].line, "bp line");
    EXPECT_TRUE(two.breakpoints[0].active);
  }

  if (t.expect.expr) {
    ASSERT_EQ(sp_da_size(two.exprs), 1u);
    EXPECT_STREQ(t.expect.expr, sp_str_to_cstr(tc.mem, two.exprs[0]));
  }

  if (t.expect.line) {
    EXPECT_EQ_MSG(t.expect.line, two.cursor.line, "cursor line");
  }

  if (t.expect.active_name) {
    ASSERT_NE(dbg_active_file(&two), SP_NULLPTR);
    EXPECT_STREQ(t.expect.active_name, sp_str_to_cstr(tc.mem, dbg_active_file(&two)->name));
  }

  EXPECT_EQ_MSG(t.expect.pick_open, two.pick.open, "pick open");

  if (t.expect.selected) {
    pick_entry_t* selected = pick_selected(&two.pick);
    ASSERT_NE(selected, SP_NULLPTR);
    EXPECT_STREQ(sp_str_to_cstr(tc.mem, proj_test_bin(root, t.expect.selected)), sp_str_to_cstr(tc.mem, selected->label));
  }

  if (t.expect.binary) {
    EXPECT_STREQ(sp_str_to_cstr(tc.mem, proj_test_bin(root, t.expect.binary)), sp_str_to_cstr(tc.mem, two.binary));
  }

  sp_test_file_manager_cleanup(&fm);
}

UTEST_F(proj, attach_creates_entry) {
  run_proj_test(&ur, (proj_test_t) {
    .dir = "proj_attach",
    .expect = { .num_projects = 1 },
  });
}

UTEST_F(proj, breakpoint_and_position_persist) {
  run_proj_test(&ur, (proj_test_t) {
    .dir = "proj_bp",
    .files = { { "main.c" } },
    .keys = "<space>ffmain<cr>jjb",
    .expect = {
      .num_projects = 1,
      .num_breakpoints = 1,
      .bp_line = 3,
      .line = 2,
      .active_name = "main.c",
    },
  });
}

UTEST_F(proj, watch_persists) {
  run_proj_test(&ur, (proj_test_t) {
    .dir = "proj_watch",
    .keys = "wfoo+bar<cr>",
    .expect = { .expr = "foo+bar" },
  });
}

UTEST_F(proj, corrupt_state_recovers) {
  run_proj_test(&ur, (proj_test_t) {
    .dir = "proj_corrupt",
    .seed = "not json at all",
    .keys = "j",
    .expect = { .num_projects = 1 },
  });
}

UTEST_F(proj, second_binary_adds_entry) {
  run_proj_test(&ur, (proj_test_t) {
    .dir = "proj_two",
    .binary2 = "other_bin",
    .expect = { .num_projects = 2 },
  });
}

UTEST_F(proj, picker_lists_projects) {
  run_proj_test(&ur, (proj_test_t) {
    .dir = "proj_pick",
    .keys2 = "<space>fp",
    .expect = {
      .pick_open = true,
      .selected = "bin",
    },
  });
}

UTEST_F(proj, pick_project_switches_and_restores) {
  run_proj_test(&ur, (proj_test_t) {
    .dir = "proj_switch",
    .files = { { "main.c" } },
    .binary = "a_bin",
    .keys = "<space>ffmain<cr>b",
    .binary2 = "b_bin",
    .keys2 = "<space>fp<c-p><cr>",
    .expect = {
      .num_projects = 2,
      .num_breakpoints = 1,
      .bp_line = 1,
      .active_name = "main.c",
      .binary = "a_bin",
    },
  });
}

UTEST_F(proj, args_persist) {
  sp_test_file_manager_t fm = sp_zero;
  sp_test_file_manager_init(&fm);
  sp_str_t root = sp_str_copy(tc.mem, sp_test_file_create_dir(&fm, "proj_args"));
  sp_str_t state_path = sp_fs_join_path(tc.mem, root, sp_str_lit("state.json"));

  dbg_t one = sp_zero;
  proj_test_session(&ur, &one, root, "bin", state_path, SP_NULLPTR);
  in_t in = sp_zero;
  in_init(&in);
  dbg_apply(&one, (act_t) { .kind = ACT_ARGS_EDIT });
  feed_keys(&ur, &one, &in, "-v 1<cr>");

  dbg_t two = sp_zero;
  proj_test_session(&ur, &two, root, "bin", state_path, SP_NULLPTR);
  EXPECT_STREQ("-v 1", sp_str_to_cstr(tc.mem, two.args));

  sp_test_file_manager_cleanup(&fm);
}

UTEST_F(proj, disabled_breakpoint_persists) {
  sp_test_file_manager_t fm = sp_zero;
  sp_test_file_manager_init(&fm);
  sp_str_t root = sp_str_copy(tc.mem, sp_test_file_create_dir(&fm, "proj_disabled"));
  sp_test_file_create_ex((sp_test_file_config_t) {
    .path = sp_fs_join_path(fm.mem, root, sp_str_lit("a.c")),
    .content = sp_str_lit(PROJ_TEST_SOURCE),
  });
  sp_str_t state_path = sp_fs_join_path(tc.mem, root, sp_str_lit("state.json"));

  dbg_t one = sp_zero;
  proj_test_session(&ur, &one, root, "bin", state_path, SP_NULLPTR);
  dbg_open_path(&one, sp_str_lit("a.c"));
  dbg_toggle_breakpoint(&one, one.active_file, 2);
  dbg_breakpoint_set_active(&one, 0, false);
  proj_sync(&one);

  dbg_t two = sp_zero;
  proj_test_session(&ur, &two, root, "bin", state_path, SP_NULLPTR);
  ASSERT_EQ(sp_da_size(two.breakpoints), 1u);
  EXPECT_EQ(two.breakpoints[0].line, 2u);
  EXPECT_FALSE(two.breakpoints[0].active);

  sp_test_file_manager_cleanup(&fm);
}

UTEST_F(proj, restore_is_idempotent) {
  sp_test_file_manager_t fm = sp_zero;
  sp_test_file_manager_init(&fm);
  sp_str_t root = sp_str_copy(tc.mem, sp_test_file_create_dir(&fm, "proj_idem"));
  sp_test_file_create_ex((sp_test_file_config_t) {
    .path = sp_fs_join_path(fm.mem, root, sp_str_lit("a.c")),
    .content = sp_str_lit(PROJ_TEST_SOURCE),
  });
  sp_str_t state_path = sp_fs_join_path(tc.mem, root, sp_str_lit("state.json"));

  dbg_t one = sp_zero;
  proj_test_session(&ur, &one, root, "bin", state_path, SP_NULLPTR);
  dbg_open_path(&one, sp_str_lit("a.c"));
  dbg_toggle_breakpoint(&one, one.active_file, 2);
  dbg_watch_expr_add(&one, sp_str_lit("x"));
  proj_sync(&one);
  u64 num_files = sp_da_size(one.files);

  proj_restore(&one);
  proj_restore(&one);

  EXPECT_EQ(sp_da_size(one.files), num_files);
  EXPECT_EQ(sp_da_size(one.breakpoints), 1u);
  EXPECT_EQ(sp_da_size(one.exprs), 1u);

  sp_test_file_manager_cleanup(&fm);
}

UTEST_F(proj, unreadable_saved_file_is_skipped) {
  sp_test_file_manager_t fm = sp_zero;
  sp_test_file_manager_init(&fm);
  sp_str_t root = sp_str_copy(tc.mem, sp_test_file_create_dir(&fm, "proj_gone"));
  sp_test_file_create_ex((sp_test_file_config_t) {
    .path = sp_fs_join_path(fm.mem, root, sp_str_lit("gone.c")),
    .content = sp_str_lit(PROJ_TEST_SOURCE),
  });
  sp_str_t state_path = sp_fs_join_path(tc.mem, root, sp_str_lit("state.json"));

  dbg_t one = sp_zero;
  proj_test_session(&ur, &one, root, "bin", state_path, SP_NULLPTR);
  dbg_open_path(&one, sp_str_lit("gone.c"));
  dbg_toggle_breakpoint(&one, one.active_file, 2);
  proj_sync(&one);

  sp_fs_remove_file(proj_test_bin(root, "gone.c"));

  dbg_t two = sp_zero;
  proj_test_session(&ur, &two, root, "bin", state_path, SP_NULLPTR);
  EXPECT_EQ(sp_da_size(two.breakpoints), 0u);
  EXPECT_EQ(sp_da_size(two.files), 3u);

  sp_test_file_manager_cleanup(&fm);
}

UTEST_F(proj, default_path_under_storage) {
  sp_str_t path = proj_default_path(tc.mem);
  EXPECT_TRUE(sp_str_ends_with(path, sp_str_lit("debugger/state.json")));
}
