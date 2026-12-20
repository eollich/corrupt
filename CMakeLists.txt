cmake_minimum_required(VERSION 3.16)

project(
  corrupt
  VERSION 0.1.0
  DESCRIPTION "An experimental data corruption toolkit"
  LANGUAGES CXX
)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(corrupt
  src/main.cc
  src/stb.cc
  src/image.cc
  src/effects.cc
  src/pipeline.cc
  src/cli.cc
)

target_compile_features(corrupt PRIVATE cxx_std_20)

set_target_properties(corrupt PROPERTIES
  CXX_EXTENSIONS OFF
)

target_include_directories(corrupt PRIVATE
  include
)

target_include_directories(corrupt SYSTEM PRIVATE
  external
)
