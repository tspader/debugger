add_executable(dbg
  main.c
  model.c
  project.c
  gen/state.gen.c
  ui.c
  input.c
  pick.c
  script.c
  render_clay_sdl3.c
  hl.c
  bk.cpp
  viz.c
  wid.c
  series.c
  intern/intern.c
)
add_dependencies(dbg viz_modules)

target_include_directories(dbg PRIVATE
  ${SRC_DIR}
  ${SOURCE_ROOT}/sp
  ${SOURCE_ROOT}/clay
)

target_link_libraries(dbg PRIVATE
  SDL3::SDL3-static
  SDL3_ttf::SDL3_ttf-static
  ${TREE_SITTER_LIB}
  ${TREE_SITTER_C_LIB}
  ${LLDB_LIB}
  ${YYJSON_LIB}
  vmlib
  m
)

add_library(dbgffi SHARED
  ffi.c
  model.c
  project.c
  gen/state.gen.c
  input.c
  pick.c
  script.c
  hl.c
  bk.cpp
  viz.c
  wid.c
  series.c
  intern/intern.c
)

set_target_properties(dbgffi PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_include_directories(dbgffi PRIVATE
  ${SRC_DIR}
  ${SOURCE_ROOT}/sp
)

target_link_libraries(dbgffi PRIVATE
  ${TREE_SITTER_LIB}
  ${TREE_SITTER_C_LIB}
  ${LLDB_LIB}
  ${YYJSON_LIB}
  vmlib
  m
)
