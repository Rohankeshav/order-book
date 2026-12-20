cmake_minimum_required(VERSION 3.25)

project(orderbook
    VERSION 0.1.0
    DESCRIPTION "C++20 limit order book and matching engine"
    LANGUAGES CXX)

# Single-config generators (Makefiles, Ninja) build with no optimisation and no
# debug info when CMAKE_BUILD_TYPE is empty. Default to Debug so a plain
# `cmake -B build` gives sanitizers and debug symbols.
get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT is_multi_config AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(OB_BUILD_TESTS "Build the unit tests" ON)
option(OB_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(OB_ENABLE_SANITIZERS "Build Debug configurations with ASan and UBSan" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerWarnings)
include(Sanitizers)

# Sanitizer flags are global (not per target) so that every object file,
# including GoogleTest, is instrumented the same way.
ob_enable_sanitizers()

add_library(orderbook_core
    src/price.cpp
    src/types.cpp
    src/book.cpp
    src/matching.cpp
    src/message.cpp
    src/replay.cpp)
add_library(orderbook::core ALIAS orderbook_core)
# The Python module is a shared library, so the core objects must be PIC.
set_target_properties(orderbook_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(orderbook_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(orderbook_core PUBLIC cxx_std_20)
ob_set_warnings(orderbook_core)

option(OB_BUILD_PYTHON "Build the pybind11 module" OFF)
option(OB_BUILD_BENCHMARKS "Build the Google Benchmark targets" OFF)
option(OB_BUILD_TOOLS "Build the replay and message-generation tools" ON)
if(OB_BUILD_TOOLS)
    add_executable(orderbook_replay tools/replay_main.cpp)
    target_link_libraries(orderbook_replay PRIVATE orderbook::core)
    ob_set_warnings(orderbook_replay)

    add_executable(orderbook_generate tools/generate_main.cpp)
    ob_set_warnings(orderbook_generate)
endif()

if(OB_BUILD_BENCHMARKS)
    add_subdirectory(bench)
endif()

if(OB_BUILD_PYTHON)
    add_subdirectory(python)
endif()

if(OB_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
