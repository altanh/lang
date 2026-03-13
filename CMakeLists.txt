cmake_minimum_required(VERSION 3.18)
project(lang CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 20)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(langcc src/main.cc src/lex.cc src/parse.cc src/ast.cc src/interpret.cc src/util.cc src/error.cc src/typecheck.cc)
target_include_directories(langcc PRIVATE include)
