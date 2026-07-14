cmake_minimum_required(VERSION 3.24)

set(DEPS
  "sp|https://github.com/tspader/sp.git|f681faaf9f4ba636ab7e29ae49c35a3be9c71a86"
  "clay|https://github.com/nicbarker/clay.git|76ec3632d80c145158136fd44db501448e7b17c4"
  "SDL|https://github.com/libsdl-org/SDL.git|1dcc6e21350198e893c75f14babae28a1b028913"
  "SDL_ttf|https://github.com/libsdl-org/SDL_ttf.git|a1ce3670aec736ecbf0936c43f2f0cc53aa61e5b"
  "wamr|https://github.com/bytecodealliance/wasm-micro-runtime.git|e571797fbdf498d9ac4edb495205ea0f01370091"
  "tree-sitter|https://github.com/tree-sitter/tree-sitter.git|da2838c39c15885963094317edb0adb451755979"
  "tree-sitter-c|https://github.com/tree-sitter/tree-sitter-c.git|b780e47fc780ddc8da13afa35a3f4ed5c157823d"
  "yyjson|https://github.com/ibireme/yyjson.git|ac8f6074e1fbc43ec496aa1404b460d08b55d7a5"
)

if(NOT DEFINED SOURCE_DIR)
  set(SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../.build/source")
endif()
file(MAKE_DIRECTORY "${SOURCE_DIR}")

foreach(dep ${DEPS})
  string(REPLACE "|" ";" parts "${dep}")
  list(GET parts 0 name)
  list(GET parts 1 url)
  list(GET parts 2 commit)
  set(dest "${SOURCE_DIR}/${name}")

  if(EXISTS "${dest}/.git")
    execute_process(
      COMMAND git -C "${dest}" rev-parse HEAD
      OUTPUT_VARIABLE have OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(have STREQUAL commit)
      message(STATUS "fetch: ${name} already at ${commit}")
      continue()
    endif()
  endif()

  message(STATUS "fetch: ${name} -> ${commit}")
  file(REMOVE_RECURSE "${dest}")
  file(MAKE_DIRECTORY "${dest}")
  execute_process(COMMAND git -C "${dest}" init -q                              RESULT_VARIABLE rc)
  if(rc EQUAL 0)
    execute_process(COMMAND git -C "${dest}" remote add origin "${url}"          RESULT_VARIABLE rc)
  endif()
  if(rc EQUAL 0)
    execute_process(COMMAND git -C "${dest}" fetch --depth 1 --quiet origin "${commit}" RESULT_VARIABLE rc)
  endif()
  if(rc EQUAL 0)
    execute_process(COMMAND git -C "${dest}" checkout -q FETCH_HEAD             RESULT_VARIABLE rc)
  endif()
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "fetch: failed to clone ${name} (${url} @ ${commit})")
  endif()
endforeach()

message(STATUS "fetch: all dependencies present in ${SOURCE_DIR}")
