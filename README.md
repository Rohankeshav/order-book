# order-book

A C++20 limit order book and matching engine that replays message files and reports latency
and throughput, with property tests that check it against a simple reference model.

**Status: M7 of 7.** The engine, replay, property tests, benchmarks, Python bindings, and CI
are in place. The committed sample file is hand-written; it is not an exchange recording.

## Results

Measured on 2026-12-19 with the Release preset: Clang 18.1.3, `-O3 -DNDEBUG`, sanitizers off.
Hardware reported by the benchmark binary: 4 CPUs at 2400 MHz, L1 data 48 KiB, L2 2048 KiB,
L3 327680 KiB. The CPU model string on this machine is `Intel(R) Xeon(R) Processor`, under KVM.
Workload: 100,000 messages from seed 1.

Two consecutive runs of `./build/release/bench/orderbook_bench --benchmark_min_time=0.5s`:

| Run | Engine | Google Benchmark throughput | p50 | p99 | Timed-loop messages/sec |
|---|---|---:|---:|---:|---:|
| 1 | MatchingEngine | 6.45026M/s | 152 ns | 634 ns | 4.39635e+06 |
| 1 | NaiveEngine | 381.089k/s | 2044 ns | 4552 ns | 442269 |
| 2 | MatchingEngine | 6.67248M/s | 154 ns | 664 ns | 4.18565e+06 |
| 2 | NaiveEngine | 454.381k/s | 2033 ns | 5165 ns | 435449 |

Google Benchmark throughput times the whole replay. The p50, p99, and timed-loop messages/sec
come from timing each message with `steady_clock`, so they include the cost of two clock reads
per message.

Memory, same binary, both runs: resident set grew 4448 kB while resting 50,000 bids, which is
91.095 bytes per resting order. That includes allocator, list, map, and index overhead.

`NaiveEngineTest.AgreesWithMatchingEngineOnAGeneratedWorkload` checks that the naive engine and
`MatchingEngine` emit the same trades on 5,000 generated messages.

## Quick start

Requirements: CMake 3.25+ and a C++20 compiler (tested with GCC 13 and Clang 18). GoogleTest is
downloaded automatically at configure time (pinned version and checksum). The Debug build needs
the sanitizer runtimes; on Ubuntu, Clang needs `libclang-rt-18-dev` for them. The debug preset
also builds the Python module, which needs Python 3 development headers (`python3-dev`).

```bash
git clone https://github.com/Rohankeshav/order-book && cd order-book

# Debug: AddressSanitizer + UndefinedBehaviorSanitizer, warnings as errors
cmake --preset debug
cmake --build --preset debug -j
ctest --preset debug

# Release: -O3, no sanitizers (what benchmarks will use)
cmake --preset release
cmake --build --preset release -j
ctest --preset release
./build/release/bench/orderbook_bench --benchmark_min_time=0.5s

# Python bindings, Release build so the module imports without a sanitizer preload
cmake -S . -B build/python -DCMAKE_BUILD_TYPE=Release -DOB_BUILD_PYTHON=ON -DOB_BUILD_TESTS=OFF
cmake --build build/python -j
ORDERBOOK_MODULE_DIR=build/python/python ORDERBOOK_SAMPLE=data/sample_messages.txt \
  python3 python/test_bindings.py
```

To pick a compiler, set `CXX` on the first configure, e.g. `CXX=g++ cmake --preset debug`.
Without presets, `cmake -B build && cmake --build build && ctest --test-dir build` also works and
defaults to a sanitized Debug build.

Checked on Ubuntu 24.04 with Clang 18.1.3 (CMake 3.28.3): no warnings, 89 tests pass in Debug
(the two sanitizer self-checks only exist in Debug).

Replay the sample file:

```bash
./build/debug/orderbook_replay data/sample_messages.txt
```

The sample is hand-written for this repository. It is not an exchange recording. To write a
synthetic file: `./build/debug/orderbook_generate 1 1000 /tmp/messages.txt`.

## What is in the repo

| Path | What it is |
|---|---|
| `include/orderbook/price.hpp`, `src/price.cpp` | `Price` as integer ticks; exact decimal-string parsing and formatting, no floating point anywhere |
| `include/orderbook/types.hpp`, `src/types.cpp` | `OrderId`, `Quantity`, `Side`, `OrderType`, `Order`, `Trade`, and `validate()` |
| `include/orderbook/book.hpp`, `src/book.cpp` | Limit order book: add, cancel, modify, price-time priority, best bid/ask |
| `include/orderbook/matching.hpp`, `src/matching.cpp` | Matching engine: limit and market orders, partial fills, trades in order |
| `include/orderbook/message.hpp`, `src/message.cpp`, `src/replay.cpp` | Message file parser and replay loop |
| `tools/replay_main.cpp`, `tools/generate_main.cpp` | `orderbook_replay` and `orderbook_generate` |
| `data/sample_messages.txt` | Hand-written sample message file |
| `tests/reference_engine.hpp`, `tests/property_test.cpp` | Reference model and randomized comparison |
| `.github/workflows/ci.yml` | Debug build and tests under ASan and UBSan |
| `bench/` | Google Benchmark driver and the naive `std::map` baseline |
| `python/` | pybind11 module and smoke test |
| `docs/INTERVIEW_PREP.md` | Resume bullets that use only the measured runs |
| `tests/` | GoogleTest unit tests, plus `sanitizer_check.cpp`, which proves ASan/UBSan are really compiled in |
| `cmake/` | Strict compiler warnings for our targets; sanitizers for Debug builds |
| `CMakePresets.json` | `debug` and `release` configure/build/test presets |

Design decisions and alternatives are explained file by file in
[docs/WALKTHROUGH_M1.md](docs/WALKTHROUGH_M1.md) and
[docs/WALKTHROUGH_M2.md](docs/WALKTHROUGH_M2.md) and
[docs/WALKTHROUGH_M3.md](docs/WALKTHROUGH_M3.md) and
[docs/WALKTHROUGH_M4.md](docs/WALKTHROUGH_M4.md) and
[docs/WALKTHROUGH_M5.md](docs/WALKTHROUGH_M5.md) and
[docs/WALKTHROUGH_M6.md](docs/WALKTHROUGH_M6.md) and
[docs/WALKTHROUGH_M7.md](docs/WALKTHROUGH_M7.md). Interview notes are in
[docs/INTERVIEW_PREP.md](docs/INTERVIEW_PREP.md).

## Roadmap

- [x] **M1** Repo skeleton (CMake, warnings, sanitizers in Debug), order/trade types, integer-tick
      prices, basic tests
- [x] **M2** Order book: add, cancel and modify limit orders; price-time priority; best bid/ask
- [x] **M3** Matching engine: market and limit orders, partial fills, trades emitted in order
- [x] **M4** Message replay from a message file (hand-written sample; generator for synthetic files)
- [x] **M5** Randomized/property tests against a reference model; sanitizer runs in CI
- [x] **M6** Google Benchmark: messages/sec, p50/p99 per-message latency, memory per resting order,
      compared with a naive `std::map` book
- [x] **M7** pybind11 bindings, GitHub Actions, results README, interview prep

## License

MIT
