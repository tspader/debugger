#define SP_IMPLEMENTATION
#include "sp.h"

#define UTEST_IMPLEMENTATION
#include "utest.h"

#include "gen/state.gen.h"

#define ur (*utest_result)

UTEST_STATE();

static sp_mem_t tmem;

s32 main(s32 argc, const c8** argv) {
  sp_mem_heap_t* heap = sp_mem_heap_new();
  tmem = sp_mem_heap_as_allocator(heap);
  return utest_main(argc, argv);
}

typedef struct {
  bool err;
  const c8* json;
} state_expect_t;

typedef struct {
  const c8* json;
  state_expect_t expect;
} state_test_t;

UTEST_EMPTY_FIXTURE(state)

void run_state_test(s32* utest_result, state_test_t t) {
  state_t state = sp_zero;
  bool ok = state_read(tmem, sp_cstr_as_str(t.json), &state);

  EXPECT_EQ(!t.expect.err, ok);
  if (!ok) return;

  sp_str_t json = state_write(tmem, &state);
  EXPECT_STREQ(t.expect.json ? t.expect.json : t.json, sp_str_to_cstr(tmem, json));
}

UTEST_F(state, empty_object) {
  run_state_test(&ur, (state_test_t) {
    .json = "{}",
    .expect = { .json = "{\"projects\":[]}" },
  });
}

UTEST_F(state, empty_projects_round_trip) {
  run_state_test(&ur, (state_test_t) {
    .json = "{\"projects\":[]}",
  });
}

UTEST_F(state, kitchen_sink_round_trip) {
  run_state_test(&ur, (state_test_t) {
    .json =
      "{\"projects\":["
        "{\"binary\":\"/bin/a\",\"args\":\"-x 1\","
        "\"files\":["
          "{\"path\":\"/src/a.c\",\"line\":3,\"col\":1,\"scroll\":2,\"active\":true},"
          "{\"path\":\"/src/b.c\",\"line\":0,\"col\":0,\"scroll\":0,\"active\":false}],"
        "\"breakpoints\":["
          "{\"path\":\"/src/a.c\",\"line\":9,\"enabled\":true,\"condition\":\"x > 2\"},"
          "{\"path\":\"/src/b.c\",\"line\":4,\"enabled\":false,\"condition\":\"\"}],"
        "\"watches\":[\"x\",\"x + y\"],"
        "\"views\":[{\"name\":\"lines\",\"viz\":\"sp_da\"}]},"
        "{\"binary\":\"/bin/b\",\"args\":\"\",\"files\":[],\"breakpoints\":[],\"watches\":[],\"views\":[]}"
      "]}",
  });
}

UTEST_F(state, missing_optionals_default) {
  run_state_test(&ur, (state_test_t) {
    .json = "{\"projects\":[{\"binary\":\"/bin/a\"}]}",
    .expect = {
      .json = "{\"projects\":[{\"binary\":\"/bin/a\",\"args\":\"\",\"files\":[],\"breakpoints\":[],\"watches\":[],\"views\":[]}]}",
    },
  });
}

UTEST_F(state, unknown_keys_dropped) {
  run_state_test(&ur, (state_test_t) {
    .json = "{\"junk\":7,\"projects\":[{\"binary\":\"/bin/a\",\"nope\":[1,2]}]}",
    .expect = {
      .json = "{\"projects\":[{\"binary\":\"/bin/a\",\"args\":\"\",\"files\":[],\"breakpoints\":[],\"watches\":[],\"views\":[]}]}",
    },
  });
}

UTEST_F(state, wrong_types_zeroed) {
  run_state_test(&ur, (state_test_t) {
    .json = "{\"projects\":[{\"binary\":42,\"args\":[],\"files\":[{\"path\":\"/a.c\",\"line\":\"nan\",\"active\":\"yes\"}]}]}",
    .expect = {
      .json = "{\"projects\":[{\"binary\":\"\",\"args\":\"\","
        "\"files\":[{\"path\":\"/a.c\",\"line\":0,\"col\":0,\"scroll\":0,\"active\":false}],"
        "\"breakpoints\":[],\"watches\":[],\"views\":[]}]}",
    },
  });
}

UTEST_F(state, non_object_elements_skipped) {
  run_state_test(&ur, (state_test_t) {
    .json = "{\"projects\":[7,\"x\",{\"binary\":\"/bin/a\"},null]}",
    .expect = {
      .json = "{\"projects\":[{\"binary\":\"/bin/a\",\"args\":\"\",\"files\":[],\"breakpoints\":[],\"watches\":[],\"views\":[]}]}",
    },
  });
}

UTEST_F(state, escapes_round_trip) {
  run_state_test(&ur, (state_test_t) {
    .json = "{\"projects\":[{\"binary\":\"/bin/\\\"a\\\\b\\u0001\",\"args\":\"\",\"files\":[],\"breakpoints\":[],\"watches\":[\"a\\u000ab\"],\"views\":[]}]}",
  });
}

UTEST_F(state, malformed_json_fails) {
  run_state_test(&ur, (state_test_t) {
    .json = "{\"projects\":[",
    .expect = { .err = true },
  });
}

UTEST_F(state, empty_input_fails) {
  run_state_test(&ur, (state_test_t) {
    .json = "",
    .expect = { .err = true },
  });
}

UTEST_F(state, non_object_root_is_empty) {
  run_state_test(&ur, (state_test_t) {
    .json = "[1,2,3]",
    .expect = { .json = "{\"projects\":[]}" },
  });
}
