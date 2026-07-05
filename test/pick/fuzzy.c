typedef struct {
  const c8* query;
  const c8* label;
  bool match;
} fuzzy_match_test_t;

typedef struct {
  const c8* query;
  const c8* better;
  const c8* worse;
} fuzzy_rank_test_t;

UTEST_EMPTY_FIXTURE(fuzzy)

void run_fuzzy_match_test(s32* utest_result, fuzzy_match_test_t t) {
  s32 score = 0;
  EXPECT_EQ_MSG(t.match, pick_fuzzy(sp_cstr_as_str(t.query), sp_cstr_as_str(t.label), &score), t.label);
}

void run_fuzzy_rank_test(s32* utest_result, fuzzy_rank_test_t t) {
  s32 better = 0;
  s32 worse = 0;
  ASSERT_TRUE_MSG(pick_fuzzy(sp_cstr_as_str(t.query), sp_cstr_as_str(t.better), &better), t.better);
  ASSERT_TRUE_MSG(pick_fuzzy(sp_cstr_as_str(t.query), sp_cstr_as_str(t.worse), &worse), t.worse);
  EXPECT_GT_MSG(better, worse, t.query);
}

UTEST_F(fuzzy, empty_query_matches) {
  run_fuzzy_match_test(&ur, (fuzzy_match_test_t) {
    .query = "",
    .label = "main.c",
    .match = true,
  });
}

UTEST_F(fuzzy, exact_match) {
  run_fuzzy_match_test(&ur, (fuzzy_match_test_t) {
    .query = "main.c",
    .label = "main.c",
    .match = true,
  });
}

UTEST_F(fuzzy, subsequence_matches) {
  run_fuzzy_match_test(&ur, (fuzzy_match_test_t) {
    .query = "poc",
    .label = "proto.c",
    .match = true,
  });
}

UTEST_F(fuzzy, missing_char_fails) {
  run_fuzzy_match_test(&ur, (fuzzy_match_test_t) {
    .query = "x",
    .label = "proto.c",
  });
}

UTEST_F(fuzzy, order_matters) {
  run_fuzzy_match_test(&ur, (fuzzy_match_test_t) {
    .query = "cm",
    .label = "main.c",
  });
}

UTEST_F(fuzzy, case_insensitive) {
  run_fuzzy_match_test(&ur, (fuzzy_match_test_t) {
    .query = "MAIN",
    .label = "main.c",
    .match = true,
  });
}

UTEST_F(fuzzy, query_longer_than_label_fails) {
  run_fuzzy_match_test(&ur, (fuzzy_match_test_t) {
    .query = "main.c.old",
    .label = "main.c",
  });
}

UTEST_F(fuzzy, space_is_a_query_char) {
  run_fuzzy_match_test(&ur, (fuzzy_match_test_t) {
    .query = "t f",
    .label = "test file.c",
    .match = true,
  });
}

UTEST_F(fuzzy, space_must_be_present) {
  run_fuzzy_match_test(&ur, (fuzzy_match_test_t) {
    .query = "a b",
    .label = "ab.c",
  });
}

UTEST_F(fuzzy, consecutive_beats_scattered) {
  run_fuzzy_rank_test(&ur, (fuzzy_rank_test_t) {
    .query = "soc",
    .better = "socket.c",
    .worse = "s_o_c.c",
  });
}

UTEST_F(fuzzy, prefix_beats_infix) {
  run_fuzzy_rank_test(&ur, (fuzzy_rank_test_t) {
    .query = "pro",
    .better = "proto.c",
    .worse = "improto.c",
  });
}

UTEST_F(fuzzy, shorter_label_beats_longer) {
  run_fuzzy_rank_test(&ur, (fuzzy_rank_test_t) {
    .query = "main",
    .better = "main.c",
    .worse = "main_helpers_extra.c",
  });
}
