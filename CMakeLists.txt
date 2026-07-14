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

find_library(LLDB_LIB lldb REQUIRED HINTS /opt/homebrew/opt/llvm/lib /usr/local/opt/llvm/lib)
find_path(LLDB_INCLUDE_DIR lldb/API/LLDB.h HINTS /opt/homebrew/opt/llvm/include /usr/local/opt/llvm/include)
if(LLDB_INCLUDE_DIR AND NOT LLDB_INCLUDE_DIR STREQUAL "/usr/include")
  include_directories(${LLDB_INCLUDE_DIR})
endif()

include(${CMAKE_SOURCE_DIR}/cmake/libs.cmake)
add_subdirectory(cmake/wamr)
add_subdirectory(viz)
add_subdirectory(src)
add_subdirectory(test)
add_subdirectory(tools)
