include(FetchContent)

# Pinned to a release tarball and its SHA-256, so every build compiles exactly
# the same GoogleTest and a tampered or changed download fails the configure.
FetchContent_Declare(googletest
    URL https://github.com/google/googletest/releases/download/v1.15.2/googletest-1.15.2.tar.gz
    URL_HASH SHA256=7b42b4d6ed48810c5362c265a17faebe90dc2373c885e5216439d37927f02926
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

include(GoogleTest)

add_executable(orderbook_tests
    price_test.cpp
    types_test.cpp
    book_test.cpp
    matching_test.cpp
    replay_test.cpp
    property_test.cpp
    naive_agree_test.cpp)
target_include_directories(orderbook_tests PRIVATE "${CMAKE_SOURCE_DIR}/bench")
target_compile_definitions(orderbook_tests PRIVATE
    OB_SAMPLE_PATH="${CMAKE_SOURCE_DIR}/data/sample_messages.txt")
target_link_libraries(orderbook_tests PRIVATE orderbook::core GTest::gtest_main)
ob_set_warnings(orderbook_tests)
gtest_discover_tests(orderbook_tests)

# A deliberately buggy program. Each test passes only if the sanitizer's own
# report appears in the output, so it proves the sanitizers are really compiled
# in. Matching the report text is stricter than "exited non-zero", which any
# unrelated crash would also satisfy.
if(OB_ENABLE_SANITIZERS AND NOT MSVC AND CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_executable(sanitizer_check sanitizer_check.cpp)
    ob_set_warnings(sanitizer_check)

    add_test(NAME sanitizer_catches_heap_overflow COMMAND sanitizer_check heap-overflow)
    set_tests_properties(sanitizer_catches_heap_overflow PROPERTIES
        PASS_REGULAR_EXPRESSION "AddressSanitizer: heap-buffer-overflow")

    add_test(NAME sanitizer_catches_signed_overflow COMMAND sanitizer_check signed-overflow)
    set_tests_properties(sanitizer_catches_signed_overflow PROPERTIES
        PASS_REGULAR_EXPRESSION "runtime error: signed integer overflow")
endif()
