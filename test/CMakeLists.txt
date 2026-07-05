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
