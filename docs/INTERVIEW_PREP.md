# Interview prep

Notes for explaining this project. Every number below is copied from the two Release runs
recorded in the README. Nothing here is rounded up or estimated.

## What the project is

A C++20 limit order book and matching engine. It rests limit orders with price-time priority,
matches incoming limit and market orders, replays a message file, and checks itself against a
slow reference model. Python can drive the same engine through pybind11.

## Resume bullets

Use these only with the measurement context attached: Clang 18.1.3, `-O3 -DNDEBUG`, sanitizers
off, 4 CPUs at 2400 MHz, workload of 100,000 messages from seed 1. Two consecutive runs are
reported because the two runs differed.

- Built a C++20 matching engine whose Google Benchmark replay throughput was 6.45026M messages/sec
  on one run and 6.67248M messages/sec on the next, against 381.089k/s and 454.381k/s for a naive
  `std::map` baseline on the same workload.
- Measured per-message latency with `steady_clock`: p50 152 ns and 154 ns, p99 634 ns and 664 ns.
  Those samples include the cost of two clock reads per message.
- Measured resident memory after resting 50,000 orders: 4448 kB, or 91.095 bytes per resting
  order, including allocator and container overhead.
- Checked the engine against a scan-based reference model over 5 seeds of 2,000 random
  operations each, with AddressSanitizer and UndefinedBehaviorSanitizer enabled in the Debug
  test run.

## Questions worth being able to answer

**Why integer ticks?** Binary floating point cannot represent most decimal prices exactly. Ticks
compare exactly and match what exchange feeds send.

**How is price-time priority stored?** Bids in a map ordered high to low, asks low to high. Each
price holds a `std::list` in arrival order. An id hash map points at the list node so cancel
does not scan the book.

**What price does a trade use?** The resting order's price. The incoming order is the aggressor.

**What happens to an unfilled market order?** The unfilled size is reported and the order is not
rested.

**How do you know the fast book matches the rules?** Hand-written tests, a worked sample replay,
and randomized comparison with `ReferenceEngine`, which finds each fill by scanning a vector.

**Where did the benchmark numbers come from?** `orderbook_bench` in the Release build. The README
table is the printed output of two runs, not a target.

**What is not in the project?** There is no exchange recording. The sample message file is
hand-written, and `orderbook_generate` writes synthetic files. There is no kernel-bypass feed
handler and no multi-threaded matching.

## How to demo it

```bash
cmake --preset debug && cmake --build --preset debug -j && ctest --preset debug
./build/debug/orderbook_replay data/sample_messages.txt

cmake --preset release && cmake --build --preset release -j
./build/release/bench/orderbook_bench --benchmark_min_time=0.5s
```
