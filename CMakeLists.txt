cmake_minimum_required(VERSION 3.24)

if(NOT DEFINED TRIPLE)
  message(FATAL_ERROR "TRIPLE not set — build via the top-level Makefile")
endif()

project(dbg LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(SRC_DIR     ${CMAKE_SOURCE_DIR}/src)
set(SOURCE_ROOT ${CMAKE_SOURCE_DIR}/.build/source)
set(STORE       ${CMAKE_SOURCE_DIR}/.build/store/${TRIPLE})

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${STORE}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${STORE}/lib)

find_library(TREE_SITTER_LIB tree-sitter REQUIRED)
find_library(TREE_SITTER_C_LIB tree-sitter-c REQUIRED)
find_library(LLDB_LIB lldb REQUIRED)
find_library(YYJSON_LIB yyjson REQUIRED)

include(${CMAKE_SOURCE_DIR}/cmake/libs.cmake)
add_subdirectory(cmake/wamr)
add_subdirectory(viz)
add_subdirectory(src)
add_subdirectory(test)
add_subdirectory(tools)
