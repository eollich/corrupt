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
  src/encoded_image.cc
  src/effects/decoded/basic.cc
  src/effects/decoded/scanlines.cc
  src/effects/decoded/pixel_sort.cc
  src/effects/decoded/dither.cc
  src/effects/encoded/encoded_effects.cc
  src/pipeline.cc
  src/encoded_pipeline.cc
  src/unified_pipeline.cc
  src/jpeg.cc
  src/effects/jpeg/jpeg_effects.cc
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

if(EMSCRIPTEN)
  target_compile_options(corrupt_core PUBLIC
    -fexceptions
  )

  add_executable(corrupt_wasm
    wasm/bindings.cc
  )

  target_link_libraries(corrupt_wasm PRIVATE corrupt_core)

  set_target_properties(corrupt_wasm PROPERTIES
    CXX_EXTENSIONS OFF
    OUTPUT_NAME corrupt
    SUFFIX ".mjs"
  )

  target_link_options(corrupt_wasm PRIVATE
    --bind
    --no-entry
    -fexceptions
    -sMODULARIZE=1
    -sEXPORT_ES6=1
    -sEXPORT_NAME=createCorruptModule
    -sALLOW_MEMORY_GROWTH=1
    -sENVIRONMENT=web,worker,node
    -sFORCE_FILESYSTEM=1
    -sEXPORTED_RUNTIME_METHODS=FS
    -sINCOMING_MODULE_JS_API=locateFile,wasmBinary
  )

  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/typescript/corrupt.d.mts"
    "${CMAKE_CURRENT_BINARY_DIR}/corrupt.d.mts"
    COPYONLY
  )

else()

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
  
  include(CTest)
  
  if(BUILD_TESTING)
    include(FetchContent)
  
    FetchContent_Declare(
      Catch2
      GIT_REPOSITORY https://github.com/catchorg/Catch2.git
      GIT_TAG v3.16.1
      GIT_SHALLOW TRUE
    )
  
    FetchContent_MakeAvailable(Catch2)
  
    add_executable(corrupt_tests
      tests/image_test.cc
      tests/encoded_image_test.cc
      tests/encoding_test.cc
      tests/effects_common_test.cc
      tests/effects_test.cc
      tests/dither_test.cc
      tests/encoded_effects_test.cc
      tests/pipeline_test.cc
      tests/encoded_pipeline_test.cc
      tests/unified_pipeline_test.cc
      tests/jpeg_test.cc
      tests/jpeg_effects_test.cc
      tests/cli_test.cc
      tests/cli_integration.cc
      tests/native_api.cc
      src/cli.cc
    )
  
    set_target_properties(corrupt_tests PROPERTIES
      CXX_EXTENSIONS OFF
    )
  
    target_link_libraries(corrupt_tests PRIVATE
      corrupt_core
      Catch2::Catch2WithMain
    )
  
    list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
  
    include(Catch)

    catch_discover_tests(corrupt_tests)
  endif()
endif()
