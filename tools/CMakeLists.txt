add_executable(codegen
  codegen.c
  jtd.c
)

target_include_directories(codegen PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${SOURCE_ROOT}/sp
)

target_link_libraries(codegen PRIVATE
  ${YYJSON_LIB}
  m
)
