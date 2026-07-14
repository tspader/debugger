set(SDL_SHARED OFF)
set(SDL_STATIC ON)
set(SDL_TEST_LIBRARY OFF)
set(SDL_TESTS OFF)
set(SDL_EXAMPLES OFF)
set(SDL_INSTALL OFF)
add_subdirectory(${SOURCE_ROOT}/SDL ${CMAKE_BINARY_DIR}/deps/SDL EXCLUDE_FROM_ALL)

set(BUILD_SHARED_LIBS OFF)
set(SDLTTF_VENDORED OFF)
set(SDLTTF_HARFBUZZ OFF)
set(SDLTTF_PLUTOSVG OFF)
set(SDLTTF_SAMPLES OFF)
set(SDLTTF_INSTALL OFF)
add_subdirectory(${SOURCE_ROOT}/SDL_ttf ${CMAKE_BINARY_DIR}/deps/SDL_ttf EXCLUDE_FROM_ALL)

add_subdirectory(${SOURCE_ROOT}/tree-sitter ${CMAKE_BINARY_DIR}/deps/tree-sitter EXCLUDE_FROM_ALL)

add_library(tree-sitter-c STATIC ${SOURCE_ROOT}/tree-sitter-c/src/parser.c)
target_include_directories(tree-sitter-c
  PRIVATE ${SOURCE_ROOT}/tree-sitter-c/src
  PUBLIC  ${SOURCE_ROOT}/tree-sitter-c/bindings/c
)

add_library(yyjson STATIC ${SOURCE_ROOT}/yyjson/src/yyjson.c)
target_include_directories(yyjson PUBLIC ${SOURCE_ROOT}/yyjson/src)
