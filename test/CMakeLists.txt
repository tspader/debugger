add_executable(test_hl
  ${SRC_DIR}/hl.c
  ${SRC_DIR}/intern/intern.c
  hl/main.c
)

target_include_directories(test_hl PRIVATE
  ${SRC_DIR}
  ${SOURCE_ROOT}/sp
  ${SOURCE_ROOT}/sp/test/tools
)

target_link_libraries(test_hl PRIVATE
  ${TREE_SITTER_LIB}
  ${TREE_SITTER_C_LIB}
  m
)

add_executable(test_input
  ${SRC_DIR}/input.c
  ${SRC_DIR}/script.c
  input/main.c
)

target_include_directories(test_input PRIVATE
  ${SRC_DIR}
  ${SOURCE_ROOT}/sp
  ${SOURCE_ROOT}/sp/test/tools
)

target_link_libraries(test_input PRIVATE m)

add_executable(test_pick
  ${SRC_DIR}/pick.c
  pick/main.c
)

target_include_directories(test_pick PRIVATE
  ${SRC_DIR}
  ${SOURCE_ROOT}/sp
  ${SOURCE_ROOT}/sp/test/tools
)

target_link_libraries(test_pick PRIVATE m)

add_executable(test_state
  ${SRC_DIR}/gen/state.gen.c
  state/main.c
)

target_include_directories(test_state PRIVATE
  ${SRC_DIR}
  ${SOURCE_ROOT}/sp
  ${SOURCE_ROOT}/sp/test/tools
)

target_link_libraries(test_state PRIVATE
  ${YYJSON_LIB}
  m
)

add_executable(dbg_fixture fixture/fixture.c)
target_compile_options(dbg_fixture PRIVATE -g -O0)

add_executable(test_dbg
  ${SRC_DIR}/model.c
  ${SRC_DIR}/project.c
  ${SRC_DIR}/gen/state.gen.c
  ${SRC_DIR}/input.c
  ${SRC_DIR}/pick.c
  ${SRC_DIR}/script.c
  ${SRC_DIR}/hl.c
  ${SRC_DIR}/bk.cpp
  ${SRC_DIR}/viz.c
  ${SRC_DIR}/wid.c
  ${SRC_DIR}/series.c
  ${SRC_DIR}/intern/intern.c
  dbg.c
)

target_compile_definitions(test_dbg PRIVATE
  DBG_TEST_FIXTURE_BIN="$<TARGET_FILE:dbg_fixture>"
  DBG_TEST_FIXTURE_SRC="${CMAKE_CURRENT_SOURCE_DIR}/fixture/fixture.c"
  DBG_TEST_VIZ_DIR="${STORE}/viz"
)
add_dependencies(test_dbg dbg_fixture viz_modules)

target_include_directories(test_dbg PRIVATE
  ${SRC_DIR}
  ${SOURCE_ROOT}/sp
  ${SOURCE_ROOT}/sp/test/tools
)

target_link_libraries(test_dbg PRIVATE
  ${TREE_SITTER_LIB}
  ${TREE_SITTER_C_LIB}
  ${LLDB_LIB}
  ${YYJSON_LIB}
  vmlib
  m
)

add_executable(test_project
  ${SRC_DIR}/model.c
  ${SRC_DIR}/project.c
  ${SRC_DIR}/gen/state.gen.c
  ${SRC_DIR}/input.c
  ${SRC_DIR}/pick.c
  ${SRC_DIR}/script.c
  ${SRC_DIR}/hl.c
  ${SRC_DIR}/bk.cpp
  ${SRC_DIR}/viz.c
  ${SRC_DIR}/wid.c
  ${SRC_DIR}/series.c
  ${SRC_DIR}/intern/intern.c
  project/main.c
)

target_include_directories(test_project PRIVATE
  ${SRC_DIR}
  ${SOURCE_ROOT}/sp
  ${SOURCE_ROOT}/sp/test/tools
)

target_link_libraries(test_project PRIVATE
  ${TREE_SITTER_LIB}
  ${TREE_SITTER_C_LIB}
  ${LLDB_LIB}
  ${YYJSON_LIB}
  vmlib
  m
)
