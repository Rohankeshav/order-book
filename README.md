# order-book

A C++20 limit order book and matching engine that replays recorded market-data messages and
reports latency and throughput, with property tests that check it against a simple reference
model.

**Status: M5 of 7 (property tests).** Randomized tests compare the engine with a simple
reference model, and CI runs the Debug build under sanitizers. There are no benchmark numbers
yet. The results table below will be filled in from real measurements in M6.

## Results

Not measured yet. Benchmarks arrive in M6, reported with the compiler, flags and hardware used.

## Quick start

Requirements: CMake 3.25+ and a C++20 compiler (tested with GCC 13 and Clang 18). GoogleTest is
downloaded automatically at configure time (pinned version and checksum). The Debug build needs
the sanitizer runtimes; on Ubuntu, Clang needs `libclang-rt-18-dev` for them.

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
```

To pick a compiler, set `CXX` on the first configure, e.g. `CXX=g++ cmake --preset debug`.
Without presets, `cmake -B build && cmake --build build && ctest --test-dir build` also works and
defaults to a sanitized Debug build.

Checked on Ubuntu 24.04 with Clang 18.1.3 and GCC 13.3.0 (CMake 3.28.3): no warnings, 88 tests
pass in Debug (the two sanitizer self-checks only exist in Debug).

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
| `tests/` | GoogleTest unit tests, plus `sanitizer_check.cpp`, which proves ASan/UBSan are really compiled in |
| `cmake/` | Strict compiler warnings for our targets; sanitizers for Debug builds |
| `CMakePresets.json` | `debug` and `release` configure/build/test presets |

Design decisions and alternatives are explained file by file in
[docs/WALKTHROUGH_M1.md](docs/WALKTHROUGH_M1.md) and
[docs/WALKTHROUGH_M2.md](docs/WALKTHROUGH_M2.md) and
[docs/WALKTHROUGH_M3.md](docs/WALKTHROUGH_M3.md) and
[docs/WALKTHROUGH_M4.md](docs/WALKTHROUGH_M4.md) and
[docs/WALKTHROUGH_M5.md](docs/WALKTHROUGH_M5.md).

## Roadmap

- [x] **M1** Repo skeleton (CMake, warnings, sanitizers in Debug), order/trade types, integer-tick
      prices, basic tests
- [x] **M2** Order book: add, cancel and modify limit orders; price-time priority; best bid/ask
- [x] **M3** Matching engine: market and limit orders, partial fills, trades emitted in order
- [x] **M4** Message replay from a message file (hand-written sample; generator for synthetic files)
- [x] **M5** Randomized/property tests against a reference model; sanitizer runs in CI
- [ ] **M6** Google Benchmark: messages/sec, p50/p99 per-message latency, memory per resting order,
      compared with a naive `std::map` book
- [ ] **M7** pybind11 bindings, GitHub Actions, results README, interview prep

## License

MIT
