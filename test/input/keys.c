#define IN_TEST_MAX_KEYS 16

typedef struct {
  act_kind_t kind;
  s32 dx;
  s32 dy;
  c8 ch;
} in_expect_t;

typedef struct {
  const c8* keys;
  bool pick_open;
  bool edit_open;
  in_expect_t expect [IN_TEST_MAX_KEYS];
} in_test_t;

UTEST_EMPTY_FIXTURE(in)

void run_in_test(s32* utest_result, in_test_t t) {
  in_t in = sp_zero;
  in_init(&in);

  script_t script = sp_zero;
  ASSERT_TRUE(script_parse(&script, tmem, sp_cstr_as_str(t.keys)));

  in_focus_t focus = IN_FOCUS_NORMAL;
  if (t.pick_open) focus = IN_FOCUS_PICK;
  else if (t.edit_open) focus = IN_FOCUS_EDIT;

  u32 it = 0;
  in_key_t key = sp_zero;
  while (script_next(&script, &key)) {
    ASSERT_LT(it, (u32)IN_TEST_MAX_KEYS);
    act_t act = in_key(&in, key, focus);
    in_expect_t* expect = &t.expect[it];
    EXPECT_EQ_MSG((u32)expect->kind, (u32)act.kind, t.keys);

    switch (act.kind) {
      case ACT_CURSOR_MOVE: {
        EXPECT_EQ_MSG(expect->dx, act.move.dx, t.keys);
        EXPECT_EQ_MSG(expect->dy, act.move.dy, t.keys);
      } break;
      case ACT_PICK_TEXT:
      case ACT_EDIT_TEXT: {
        EXPECT_EQ_MSG(expect->ch, act.ch, t.keys);
      } break;
      default: break;
    }

    switch (act.kind) {
      case ACT_PICK_FILES:
      case ACT_PICK_PATHS:
      case ACT_PICK_BINARIES: {
        focus = IN_FOCUS_PICK;
      } break;
      case ACT_SEARCH:
      case ACT_ARGS_EDIT:
      case ACT_WATCH_EDIT: {
        focus = IN_FOCUS_EDIT;
      } break;
      case ACT_PICK_CONFIRM:
      case ACT_PICK_CANCEL:
      case ACT_EDIT_CONFIRM:
      case ACT_EDIT_CANCEL: {
        focus = IN_FOCUS_NORMAL;
      } break;
      default: break;
    }
    it++;
  }
}

UTEST_F(in, hjkl_moves) {
  run_in_test(&ur, (in_test_t) {
    .keys = "hjkl",
    .expect = {
      { .kind = ACT_CURSOR_MOVE, .dx = -1 },
      { .kind = ACT_CURSOR_MOVE, .dy = 1 },
      { .kind = ACT_CURSOR_MOVE, .dy = -1 },
      { .kind = ACT_CURSOR_MOVE, .dx = 1 },
    },
  });
}

UTEST_F(in, other_chars_ignored_in_normal) {
  run_in_test(&ur, (in_test_t) {
    .keys = "qx9",
  });
}

UTEST_F(in, debug_keys) {
  run_in_test(&ur, (in_test_t) {
    .keys = "brncw",
    .expect = {
      { .kind = ACT_BP_TOGGLE },
      { .kind = ACT_RUN },
      { .kind = ACT_NEXT },
      { .kind = ACT_CONTINUE },
      { .kind = ACT_WATCH_EDIT },
    },
  });
}

void run_shift_test(s32* utest_result, const c8* from, const c8* to) {
  u32 len = sp_cstr_len(from);
  ASSERT_EQ(len, sp_cstr_len(to));
  sp_for(it, len) {
    EXPECT_EQ_MSG((u32)to[it], in_shifted((u32)from[it]), from);
  }
}

UTEST_F(in, shift_maps_letters) {
  run_shift_test(&ur, "abmz", "ABMZ");
}

UTEST_F(in, shift_maps_us_punctuation) {
  run_shift_test(&ur, "`1234567890-=[]\\;',./", "~!@#$%^&*()_+{}|:\"<>?");
}

UTEST_F(in, shift_leaves_shifted_and_unmapped) {
  run_shift_test(&ur, "A_+? ", "A_+? ");
}

UTEST_F(in, search_keys) {
  run_in_test(&ur, (in_test_t) {
    .keys = "/ab<cr>;,",
    .expect = {
      { .kind = ACT_SEARCH },
      { .kind = ACT_EDIT_TEXT, .ch = 'a' },
      { .kind = ACT_EDIT_TEXT, .ch = 'b' },
      { .kind = ACT_EDIT_CONFIRM },
      { .kind = ACT_SEARCH_NEXT },
      { .kind = ACT_SEARCH_PREV },
    },
  });
}

UTEST_F(in, search_escape_cancels) {
  run_in_test(&ur, (in_test_t) {
    .keys = "/x<esc>j",
    .expect = {
      { .kind = ACT_SEARCH },
      { .kind = ACT_EDIT_TEXT, .ch = 'x' },
      { .kind = ACT_EDIT_CANCEL },
      { .kind = ACT_CURSOR_MOVE, .dy = 1 },
    },
  });
}

UTEST_F(in, leader_fd_closes_buffer) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<space>fd",
    .expect = {
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
      { .kind = ACT_FILE_CLOSE },
    },
  });
}

UTEST_F(in, edit_chars_are_text) {
  run_in_test(&ur, (in_test_t) {
    .keys = "a j",
    .edit_open = true,
    .expect = {
      { .kind = ACT_EDIT_TEXT, .ch = 'a' },
      { .kind = ACT_EDIT_TEXT, .ch = ' ' },
      { .kind = ACT_EDIT_TEXT, .ch = 'j' },
    },
  });
}

UTEST_F(in, edit_enter_confirms_then_normal) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<bs><cr>j",
    .edit_open = true,
    .expect = {
      { .kind = ACT_EDIT_BACKSPACE },
      { .kind = ACT_EDIT_CONFIRM },
      { .kind = ACT_CURSOR_MOVE, .dy = 1 },
    },
  });
}

UTEST_F(in, edit_escape_cancels) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<esc>j",
    .edit_open = true,
    .expect = {
      { .kind = ACT_EDIT_CANCEL },
      { .kind = ACT_CURSOR_MOVE, .dy = 1 },
    },
  });
}

UTEST_F(in, enter_confirms_escape_ignored_in_normal) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<cr><esc>j",
    .expect = {
      { .kind = ACT_CONFIRM },
      { .kind = ACT_NONE },
      { .kind = ACT_CURSOR_MOVE, .dy = 1 },
    },
  });
}

UTEST_F(in, tab_cycles_panel) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<tab>",
    .expect = {
      { .kind = ACT_PANEL_NEXT },
    },
  });
}

UTEST_F(in, gg_jumps_top) {
  run_in_test(&ur, (in_test_t) {
    .keys = "gg",
    .expect = {
      { .kind = ACT_NONE },
      { .kind = ACT_CURSOR_TOP },
    },
  });
}

UTEST_F(in, G_jumps_bottom) {
  run_in_test(&ur, (in_test_t) {
    .keys = "G",
    .expect = {
      { .kind = ACT_CURSOR_BOTTOM },
    },
  });
}

UTEST_F(in, g_then_other_key_resets) {
  run_in_test(&ur, (in_test_t) {
    .keys = "gjg",
    .expect = {
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
    },
  });
}

UTEST_F(in, g_leader_g_does_not_jump) {
  run_in_test(&ur, (in_test_t) {
    .keys = "g<space>g",
    .expect = {
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
    },
  });
}

UTEST_F(in, ctrl_hjkl_no_move) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<c-j><c-k>",
  });
}

UTEST_F(in, alt_hjkl_no_move) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<a-j>",
  });
}

UTEST_F(in, leader_ff_opens_path_picker) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<space>ff",
    .expect = {
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
      { .kind = ACT_PICK_PATHS },
    },
  });
}

UTEST_F(in, leader_fb_opens_buffer_picker) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<space>fb",
    .expect = {
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
      { .kind = ACT_PICK_FILES },
    },
  });
}

UTEST_F(in, leader_fo_opens_binary_picker) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<space>fo",
    .expect = {
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
      { .kind = ACT_PICK_BINARIES },
    },
  });
}

UTEST_F(in, leader_unknown_key_resets) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<space>fxj",
    .expect = {
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
      { .kind = ACT_CURSOR_MOVE, .dy = 1 },
    },
  });
}

UTEST_F(in, leader_unknown_start_resets) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<space>jj",
    .expect = {
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
      { .kind = ACT_CURSOR_MOVE, .dy = 1 },
    },
  });
}

UTEST_F(in, leader_escape_cancels) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<space><esc>j",
    .expect = {
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
      { .kind = ACT_CURSOR_MOVE, .dy = 1 },
    },
  });
}

UTEST_F(in, leader_after_reset_works) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<space>fx<space>ff",
    .expect = {
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
      { .kind = ACT_PICK_PATHS },
    },
  });
}

UTEST_F(in, ff_without_leader_ignored) {
  run_in_test(&ur, (in_test_t) {
    .keys = "ff",
  });
}

UTEST_F(in, second_leader_resets) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<space><space>ff",
  });
}

UTEST_F(in, escape_mid_sequence_resets) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<space>f<esc>ff",
  });
}

UTEST_F(in, nav_keys_ignored_in_normal) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<up><down><bs><c-n><c-p>",
  });
}

UTEST_F(in, pick_chars_are_text) {
  run_in_test(&ur, (in_test_t) {
    .keys = "aj",
    .pick_open = true,
    .expect = {
      { .kind = ACT_PICK_TEXT, .ch = 'a' },
      { .kind = ACT_PICK_TEXT, .ch = 'j' },
    },
  });
}

UTEST_F(in, pick_space_is_text) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<space>",
    .pick_open = true,
    .expect = {
      { .kind = ACT_PICK_TEXT, .ch = ' ' },
    },
  });
}

UTEST_F(in, pick_ctrl_char_is_not_text) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<c-a>",
    .pick_open = true,
  });
}

UTEST_F(in, pick_ctrl_n_p_move_selection) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<c-n><c-p>",
    .pick_open = true,
    .expect = {
      { .kind = ACT_PICK_NEXT },
      { .kind = ACT_PICK_PREV },
    },
  });
}

UTEST_F(in, pick_arrows_move_selection) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<down><up>",
    .pick_open = true,
    .expect = {
      { .kind = ACT_PICK_NEXT },
      { .kind = ACT_PICK_PREV },
    },
  });
}

UTEST_F(in, pick_enter_confirms) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<cr>j",
    .pick_open = true,
    .expect = {
      { .kind = ACT_PICK_CONFIRM },
      { .kind = ACT_CURSOR_MOVE, .dy = 1 },
    },
  });
}

UTEST_F(in, pick_escape_cancels) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<esc>j",
    .pick_open = true,
    .expect = {
      { .kind = ACT_PICK_CANCEL },
      { .kind = ACT_CURSOR_MOVE, .dy = 1 },
    },
  });
}

UTEST_F(in, pick_backspace) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<bs>",
    .pick_open = true,
    .expect = {
      { .kind = ACT_PICK_BACKSPACE },
    },
  });
}

UTEST_F(in, full_flow) {
  run_in_test(&ur, (in_test_t) {
    .keys = "<space>ffso<cr>j",
    .expect = {
      { .kind = ACT_NONE },
      { .kind = ACT_NONE },
      { .kind = ACT_PICK_PATHS },
      { .kind = ACT_PICK_TEXT, .ch = 's' },
      { .kind = ACT_PICK_TEXT, .ch = 'o' },
      { .kind = ACT_PICK_CONFIRM },
      { .kind = ACT_CURSOR_MOVE, .dy = 1 },
    },
  });
}
