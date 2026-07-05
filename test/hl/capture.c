typedef struct {
  const c8* name;
  hl_token_t expect;
} capture_test_t;

UTEST_EMPTY_FIXTURE(capture)

void run_capture_test(s32* utest_result, capture_test_t t) {
  hl_token_t token = hl_token_from_capture(sp_cstr_as_str(t.name));
  EXPECT_EQ(t.expect, token);
}

UTEST_F(capture, keyword) {
  run_capture_test(&ur, (capture_test_t) { .name = "keyword", .expect = HL_TOKEN_KEYWORD });
}

UTEST_F(capture, type) {
  run_capture_test(&ur, (capture_test_t) { .name = "type", .expect = HL_TOKEN_TYPE });
}

UTEST_F(capture, function) {
  run_capture_test(&ur, (capture_test_t) { .name = "function", .expect = HL_TOKEN_FUNCTION });
}

UTEST_F(capture, string) {
  run_capture_test(&ur, (capture_test_t) { .name = "string", .expect = HL_TOKEN_STRING });
}

UTEST_F(capture, number) {
  run_capture_test(&ur, (capture_test_t) { .name = "number", .expect = HL_TOKEN_NUMBER });
}

UTEST_F(capture, comment) {
  run_capture_test(&ur, (capture_test_t) { .name = "comment", .expect = HL_TOKEN_COMMENT });
}

UTEST_F(capture, preproc) {
  run_capture_test(&ur, (capture_test_t) { .name = "preproc", .expect = HL_TOKEN_PREPROC });
}

UTEST_F(capture, constant) {
  run_capture_test(&ur, (capture_test_t) { .name = "constant", .expect = HL_TOKEN_CONSTANT });
}

UTEST_F(capture, unknown_name_maps_to_none) {
  run_capture_test(&ur, (capture_test_t) { .name = "bogus" });
}

UTEST_F(capture, empty_name_maps_to_none) {
  run_capture_test(&ur, (capture_test_t) { .name = "" });
}

UTEST_F(capture, dotted_name_maps_to_none) {
  run_capture_test(&ur, (capture_test_t) { .name = "keyword.repeat" });
}

UTEST_F(capture, prefix_of_name_maps_to_none) {
  run_capture_test(&ur, (capture_test_t) { .name = "key" });
}

UTEST_F(capture, superstring_of_name_maps_to_none) {
  run_capture_test(&ur, (capture_test_t) { .name = "keywords" });
}

typedef struct {
  hl_token_t token;
  const c8* expect;
} token_str_test_t;

void run_token_str_test(s32* utest_result, token_str_test_t t) {
  sp_mem_arena_marker_t scratch = sp_mem_begin_scratch();
  EXPECT_STREQ(t.expect, sp_str_to_cstr(sp_mem_get_scratch(), hl_token_to_str(t.token)));
  sp_mem_end_scratch(scratch);
}

UTEST_F(capture, token_names_are_distinct) {
  run_token_str_test(&ur, (token_str_test_t) { .token = HL_TOKEN_NONE, .expect = "HL_TOKEN_NONE" });
  run_token_str_test(&ur, (token_str_test_t) { .token = HL_TOKEN_KEYWORD, .expect = "HL_TOKEN_KEYWORD" });
  run_token_str_test(&ur, (token_str_test_t) { .token = HL_TOKEN_TYPE, .expect = "HL_TOKEN_TYPE" });
  run_token_str_test(&ur, (token_str_test_t) { .token = HL_TOKEN_FUNCTION, .expect = "HL_TOKEN_FUNCTION" });
  run_token_str_test(&ur, (token_str_test_t) { .token = HL_TOKEN_STRING, .expect = "HL_TOKEN_STRING" });
  run_token_str_test(&ur, (token_str_test_t) { .token = HL_TOKEN_NUMBER, .expect = "HL_TOKEN_NUMBER" });
  run_token_str_test(&ur, (token_str_test_t) { .token = HL_TOKEN_COMMENT, .expect = "HL_TOKEN_COMMENT" });
  run_token_str_test(&ur, (token_str_test_t) { .token = HL_TOKEN_PREPROC, .expect = "HL_TOKEN_PREPROC" });
  run_token_str_test(&ur, (token_str_test_t) { .token = HL_TOKEN_CONSTANT, .expect = "HL_TOKEN_CONSTANT" });
}
