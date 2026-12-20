include(FetchContent)

# Pinned release tarball. Benchmarks are off by default so a normal configure
# does not download Google Benchmark.
FetchContent_Declare(googlebenchmark
    URL https://github.com/google/benchmark/archive/refs/tags/v1.9.1.tar.gz
    URL_HASH SHA256=32131c08ee31eeff2c8968d7e874f3cb648034377dfc32a4c377fa8796d84981
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googlebenchmark)

add_executable(orderbook_bench bench_main.cpp)
target_link_libraries(orderbook_bench PRIVATE orderbook::core benchmark::benchmark)
target_include_directories(orderbook_bench PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
ob_set_warnings(orderbook_bench)
