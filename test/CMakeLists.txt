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

add_executable(test_dbg
  ${SRC_DIR}/model.c
  ${SRC_DIR}/input.c
  ${SRC_DIR}/pick.c
  ${SRC_DIR}/script.c
  ${SRC_DIR}/hl.c
  ${SRC_DIR}/intern/intern.c
  dbg.c
)

target_include_directories(test_dbg PRIVATE
  ${SRC_DIR}
  ${SOURCE_ROOT}/sp
  ${SOURCE_ROOT}/sp/test/tools
)

target_link_libraries(test_dbg PRIVATE
  ${TREE_SITTER_LIB}
  ${TREE_SITTER_C_LIB}
  m
)
