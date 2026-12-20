cmake_minimum_required(VERSION 3.16)

project(
  corrupt
  VERSION 0.1.0
  DESCRIPTION "An experimental data corruption toolkit"
  LANGUAGES CXX
)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(corrupt_core STATIC
  src/stb.cc
  src/image.cc
  src/effects.cc
  src/pipeline.cc
)

target_compile_features(corrupt_core PUBLIC cxx_std_20)

set_target_properties(corrupt_core PROPERTIES
  CXX_EXTENSIONS OFF
)

target_include_directories(corrupt_core PUBLIC
  include
)

target_include_directories(corrupt_core SYSTEM PRIVATE
  external
)

add_executable(corrupt
  src/main.cc
  src/cli.cc
)

set_target_properties(corrupt PROPERTIES
  CXX_EXTENSIONS OFF
)

target_link_libraries(corrupt PRIVATE
  corrupt_core
)
