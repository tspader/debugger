typedef struct {
  hl_viewport_t viewport;
  hl_range_t expect;
} visible_test_t;

UTEST_EMPTY_FIXTURE(visible)

void run_visible_test(s32* utest_result, visible_test_t t) {
  hl_range_t range = hl_visible(t.viewport);
  EXPECT_EQ(t.expect.first, range.first);
  EXPECT_EQ(t.expect.count, range.count);
}

UTEST_F(visible, empty_file) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .height = 200, .line_height = 20 },
  });
}

UTEST_F(visible, zero_height) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .line_height = 20, .num_lines = 100 },
  });
}

UTEST_F(visible, zero_line_height) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .height = 200, .num_lines = 100 },
  });
}

UTEST_F(visible, top_of_file) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .height = 200, .line_height = 20, .num_lines = 100 },
    .expect = { .first = 0, .count = 10 },
  });
}

UTEST_F(visible, scroll_on_exact_line_boundary) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .scroll = 40, .height = 200, .line_height = 20, .num_lines = 100 },
    .expect = { .first = 2, .count = 10 },
  });
}

UTEST_F(visible, fractional_scroll_includes_partial_lines) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .scroll = 50, .height = 200, .line_height = 20, .num_lines = 100 },
    .expect = { .first = 2, .count = 11 },
  });
}

UTEST_F(visible, overscan_extends_both_ends) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .scroll = 40, .height = 200, .line_height = 20, .num_lines = 100, .overscan = 2 },
    .expect = { .first = 0, .count = 14 },
  });
}

UTEST_F(visible, overscan_clamped_at_top) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .height = 200, .line_height = 20, .num_lines = 100, .overscan = 3 },
    .expect = { .first = 0, .count = 13 },
  });
}

UTEST_F(visible, bottom_of_file) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .scroll = 1900, .height = 200, .line_height = 20, .num_lines = 100 },
    .expect = { .first = 95, .count = 5 },
  });
}

UTEST_F(visible, overscan_clamped_at_bottom) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .scroll = 1900, .height = 200, .line_height = 20, .num_lines = 100, .overscan = 5 },
    .expect = { .first = 90, .count = 10 },
  });
}

UTEST_F(visible, scroll_past_end) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .scroll = 5000, .height = 200, .line_height = 20, .num_lines = 100 },
  });
}

UTEST_F(visible, viewport_taller_than_content) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .height = 1000, .line_height = 20, .num_lines = 5 },
    .expect = { .first = 0, .count = 5 },
  });
}

UTEST_F(visible, padding_shifts_lines_down) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .padding = 6, .height = 200, .line_height = 20, .num_lines = 100 },
    .expect = { .first = 0, .count = 10 },
  });
}

UTEST_F(visible, padding_with_scroll) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .scroll = 26, .padding = 6, .height = 200, .line_height = 20, .num_lines = 100 },
    .expect = { .first = 1, .count = 10 },
  });
}

UTEST_F(visible, fractional_line_height) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .height = 200, .line_height = 22.5f, .num_lines = 100 },
    .expect = { .first = 0, .count = 9 },
  });
}

UTEST_F(visible, overscan_larger_than_file) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .height = 200, .line_height = 20, .num_lines = 5, .overscan = 100 },
    .expect = { .first = 0, .count = 5 },
  });
}

UTEST_F(visible, padding_larger_than_height) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .padding = 300, .height = 200, .line_height = 20, .num_lines = 100 },
  });
}

UTEST_F(visible, empty_file_with_overscan) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .height = 200, .line_height = 20, .overscan = 4 },
  });
}

UTEST_F(visible, scroll_at_exact_content_end) {
  run_visible_test(&ur, (visible_test_t) {
    .viewport = { .scroll = 2000, .height = 200, .line_height = 20, .num_lines = 100 },
  });
}
